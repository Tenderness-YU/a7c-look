"""Strict, dependency-free readers for the A7C release's payload containers.

This validates published SMOD v2 / MLCR / ML2Q container structure and FNV
checksums. It does not validate ARM instructions, firmware compatibility, hook
original bytes against Sony libraries, or execution on a camera. ELF/KO files
are deliberately identity-only. Display strings may be UTF-8 (the official
ShutterSound title is Chinese); relocation library names must be ASCII leaves.

Format references: reference/fw202_src/mlv2/{mlv2.h,package.py,pack_smod.py,
mlv2_guard.c}. No source code from those components is imported or executed.
"""

from __future__ import annotations

import hashlib
import re
import struct
import zlib
from typing import Any


SMOD_MAGIC = 0x444F4D53
CORE_MAGIC = 0x52434C4D
REQUEST_MAGIC = 0x5132484D  # Actual bytes are MH2Q, despite the ML2Q name.
RELOC_MAGIC = 0x31434C52
SUBMENU_MAGIC = 0x554E4D53
FLAG_RELOC = 4
FLAG_AUTO_ON = 8
FLAG_ACTION = 16
FLAG_SUBMENU = 32
SMOD_HEADER_SIZE = 68
SMOD_HOOK_SIZE = 40
CORE_HEADER_SIZE = 20
REQUEST_HEADER_SIZE = 36


class PayloadError(ValueError):
    """A payload's declared format, structure, or checksum is invalid."""


def fnv1a_32(data: bytes) -> int:
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def _need(condition: bool, message: str) -> None:
    if not condition:
        raise PayloadError(message)


def _span(data: bytes, start: int, size: int, what: str) -> bytes:
    _need(0 <= start <= len(data) and 0 <= size <= len(data) - start,
          f"{what}: truncated or out-of-bounds range")
    return data[start:start + size]


def _u32(data: bytes, offset: int, what: str) -> int:
    return struct.unpack("<I", _span(data, offset, 4, what))[0]


def _text(raw: bytes, what: str, *, ascii_only: bool = False,
          allow_empty: bool = False) -> str:
    _need(b"\0" in raw, f"{what}: missing NUL terminator")
    text, padding = raw.split(b"\0", 1)
    _need(not any(padding), f"{what}: nonzero bytes after NUL")
    try:
        value = text.decode("ascii" if ascii_only else "utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise PayloadError(f"{what}: invalid {'ASCII' if ascii_only else 'UTF-8'}") from exc
    _need(bool(value) or allow_empty, f"{what}: empty name")
    _need(all(ch.isprintable() for ch in value), f"{what}: control character")
    return value


def _entry(offset: int, code_size: int, what: str) -> None:
    _need(offset == 0 or (offset & 1 == 1 and offset < code_size),
          f"{what}: entry must be zero or a Thumb offset inside code")


def _fnv(data: bytes, offset: int, start: int, size: int, what: str,
         check_hashes: bool) -> dict[str, Any]:
    expected = _u32(data, offset, what)
    calculated = fnv1a_32(_span(data, start, size, what))
    if check_hashes:
        _need(expected == calculated, f"{what}: FNV-1a checksum mismatch")
    return {"algorithm": "fnv1a-32", "offset": offset,
            "data_offset": start, "data_size": size,
            "stored": expected, "calculated": calculated}


def _smod(data: bytes, check_hashes: bool) -> dict[str, Any]:
    header = struct.unpack("<III32s6I", _span(data, 0, SMOD_HEADER_SIZE, "SMOD header"))
    magic, version, flags, raw_name, size, _, bss, on, off, hook_count = header
    _need(magic == SMOD_MAGIC and version == 2, "SMOD: only version 2 is supported")
    _need(flags & ~(FLAG_RELOC | FLAG_AUTO_ON | FLAG_ACTION | FLAG_SUBMENU) == 0,
          "SMOD: unknown flags")
    _need(not (flags & FLAG_ACTION and flags & FLAG_SUBMENU),
          "SMOD: action and submenu flags cannot be combined")
    name = _text(raw_name, "SMOD display name")
    _need(0 < size <= 1024 * 1024 and size % 4 == 0 and size + bss <= 1024 * 1024,
          "SMOD: invalid code/BSS size")
    _entry(on, size, "SMOD on entry")
    _entry(off, size, "SMOD off entry")
    _need(hook_count <= 8, "SMOD: more than 8 hooks")
    code_offset = SMOD_HEADER_SIZE + hook_count * SMOD_HOOK_SIZE
    _span(data, code_offset, size, "SMOD code")
    checksums = [_fnv(data, 48, code_offset, size, "SMOD code", check_hashes)]
    hooks: list[dict[str, Any]] = []
    for index in range(hook_count):
        pos = SMOD_HEADER_SIZE + index * SMOD_HOOK_SIZE
        target, patch_size, fixup, padding, original, template = struct.unpack(
            "<IBB2s16s16s", _span(data, pos, SMOD_HOOK_SIZE, f"SMOD hook {index}"))
        _need(padding == b"\0\0", f"SMOD hook {index}: nonzero reserved bytes")
        _need(0x100000 <= target < 0x100000000 and target % 2 == 0,
              f"SMOD hook {index}: invalid Thumb target")
        _need(2 <= patch_size <= 16 and patch_size % 2 == 0 and target + patch_size <= 0x100000000,
              f"SMOD hook {index}: invalid patch size")
        _need(not any(original[patch_size:]) and not any(template[patch_size:]),
              f"SMOD hook {index}: nonzero hook padding")
        _need(fixup == 0xFF or (fixup % 2 == 0 and fixup + 4 <= patch_size),
              f"SMOD hook {index}: invalid fixup offset")
        if fixup != 0xFF:
            entry = struct.unpack_from("<I", template, fixup)[0]
            _need(entry & 1 == 1 and entry < size,
                  f"SMOD hook {index}: fixup entry is outside code or not Thumb")
        _need(not any(target < previous["target"] + previous["patch_size"]
                      and previous["target"] < target + patch_size for previous in hooks),
              f"SMOD hook {index}: duplicate or overlapping hook target")
        hooks.append({"offset": pos, "target": target, "patch_size": patch_size,
                      "fixup_offset": fixup, "original": original.hex(),
                      "template": template.hex()})

    pos = code_offset + size
    relocation: dict[str, Any] | None = None
    if flags & FLAG_RELOC:
        start = pos
        rmagic, nlib, nrel = struct.unpack("<IHH", _span(data, pos, 8, "RLC1 header"))
        _need(rmagic == RELOC_MAGIC, "RLC1: wrong magic")
        _need(1 <= nlib <= 8 and nrel <= 1024, "RLC1: invalid library/relocation count")
        pos += 8
        _span(data, pos, 32 * nlib + 4 * nrel + 4, "RLC1 table")
        libraries: list[dict[str, Any]] = []
        for index in range(nlib):
            lo, hi, raw = struct.unpack("<II24s", data[pos:pos + 32])
            libname = _text(raw, f"RLC1 library {index}", ascii_only=True)
            _need(re.fullmatch(r"[A-Za-z0-9_+.-]+", libname) is not None
                  and libname not in (".", ".."), f"RLC1 library {index}: name must be a file leaf")
            _need(0x100000 <= lo < hi, f"RLC1 library {index}: invalid address range")
            _need(all(libname != other["name"] for other in libraries),
                  f"RLC1 library {index}: duplicate library name")
            _need(all(hi <= other["ref_lo"] or lo >= other["ref_hi"] for other in libraries),
                  f"RLC1 library {index}: overlapping reference ranges")
            libraries.append({"offset": pos, "name": libname, "ref_lo": lo, "ref_hi": hi})
            pos += 32
        relocations = []
        seen: set[int] = set()
        for index in range(nrel):
            word = _u32(data, pos, f"RLC1 relocation {index}")
            offset, lib = word & 0xFFFFFF, word >> 24
            _need(lib < nlib and offset % 4 == 0 and offset + 4 <= size,
                  f"RLC1 relocation {index}: invalid library index or code offset")
            _need(offset not in seen, f"RLC1 relocation {index}: duplicate code offset")
            seen.add(offset)
            value = _u32(data, code_offset + offset, f"RLC1 literal {index}")
            _need(libraries[lib]["ref_lo"] <= value < libraries[lib]["ref_hi"],
                  f"RLC1 relocation {index}: literal outside declared library range")
            relocations.append({"table_offset": pos, "offset": offset,
                                "library_index": lib, "value": value})
            pos += 4
        checksums.append(_fnv(data, pos, start, pos - start, "RLC1 table", check_hashes))
        relocation = {"offset": start, "size": pos + 4 - start,
                      "libraries": libraries, "relocations": relocations,
                      "checksum_offset": pos}
        pos += 4
        for index, hook in enumerate(hooks):
            _need(any(lib["ref_lo"] <= hook["target"]
                      and hook["target"] + hook["patch_size"] <= lib["ref_hi"]
                      for lib in libraries), f"SMOD hook {index}: target outside RLC1 ranges")

    submenu: dict[str, Any] | None = None
    if flags & FLAG_SUBMENU:
        start = pos
        smagic, nitems, bss_offset, reserved, callback = struct.unpack(
            "<IBBHI", _span(data, pos, 12, "SMNU header"))
        _need(smagic == SUBMENU_MAGIC and reserved == 0, "SMNU: invalid magic or reserved field")
        _need(1 <= nitems <= 8 and bss_offset + nitems <= bss,
              "SMNU: invalid item count or BSS offset")
        _entry(callback, size, "SMNU callback")
        pos += 12
        _span(data, pos, 136 * nitems + 4, "SMNU items")
        items = []
        for index in range(nitems):
            record = data[pos:pos + 136]
            count, default, padding = struct.unpack_from("<BB2s", record)
            _need(padding == b"\0\0" and 2 <= count <= 6 and default < count,
                  f"SMNU item {index}: invalid option count/default/reserved field")
            label = _text(record[4:28], f"SMNU item {index} label")
            options = []
            for opt in range(6):
                raw = record[28 + opt * 18:28 + (opt + 1) * 18]
                if opt < count:
                    options.append(_text(raw, f"SMNU item {index} option {opt}"))
                else:
                    _need(not any(raw), f"SMNU item {index}: nonzero unused option")
            items.append({"label": label, "default": default, "options": options})
            pos += 136
        checksums.append(_fnv(data, pos, start, pos - start, "SMNU table", check_hashes))
        submenu = {"offset": start, "size": pos + 4 - start, "bss_offset": bss_offset,
                   "callback": callback, "items": items, "checksum_offset": pos}
        pos += 4
    _need(pos == len(data), "SMOD: unexpected trailing bytes")
    return {"format": "SMOD-v2", "validation": "structure-and-checksums",
            "version": version, "flags": flags, "name": name, "bss_size": bss,
            "on_offset": on, "off_offset": off, "code_offset": code_offset,
            "code_size": size, "hooks": hooks, "rlc": relocation,
            "submenu": submenu, "checksums": checksums}


def _core(data: bytes, check_hashes: bool) -> dict[str, Any]:
    magic, version, size, _, entry = struct.unpack("<5I", _span(data, 0, 20, "MLCR header"))
    _need(magic == CORE_MAGIC and version == 2, "MLCR: only version 2 is supported")
    _need(0 < size <= 65536 and size % 4 == 0, "MLCR: invalid code size")
    _need(entry == 1, "MLCR: core_init must be Thumb offset 1")
    _need(len(data) == 20 + size, "MLCR: size mismatch or unexpected trailing bytes")
    checksum = _fnv(data, 12, 20, size, "MLCR code", check_hashes)
    return {"format": "MLCR-v2", "validation": "structure-and-checksums",
            "version": version, "code_offset": 20, "code_size": size,
            "entry_offset": entry, "checksums": [checksum]}


def _request(data: bytes, check_hashes: bool) -> dict[str, Any]:
    magic, version, address, size, e0, e1, e2, _, count = struct.unpack(
        "<9I", _span(data, 0, 36, "ML2Q header"))
    _need(magic == REQUEST_MAGIC and version in (1, 2), "ML2Q: unsupported magic/version")
    _need(0x100000 <= address and address % 4 == 0 and address + size <= 0x100000000,
          "ML2Q: invalid shim address")
    _need(4 < size <= 2048 and size % 4 == 0, "ML2Q: invalid shim size")
    _need(1 <= count <= 4, "ML2Q: invalid v1 build count")
    pos = 36
    _span(data, pos, count * 12 + size, "ML2Q builds and shim")
    builds = []
    for index in range(count):
        build = struct.unpack_from("<3I", data, pos)
        _need(build == (0, 0, 0) or all(value >= 0x100000 and value & 1 for value in build),
              f"ML2Q build {index}: invalid v1 entry triple")
        _need(build not in builds, f"ML2Q build {index}: duplicate v1 entry triple")
        builds.append(build)
        pos += 12
    shim_offset = pos
    _need(data[pos:pos + 4] == b"\0\0\0\0", "ML2Q: shim slot word is not zero")
    for entry in (e0, e1, e2):
        _need(entry & 1 == 1 and address + 4 <= entry < address + size,
              "ML2Q: entry outside shim or not Thumb")
    checksums = [_fnv(data, 28, shim_offset, size, "ML2Q shim", check_hashes)]
    pos += size
    relocations = []
    if version == 2:
        nrel = _u32(data, pos, "ML2Q relocation count")
        _need(nrel <= 256, "ML2Q: too many shim relocations")
        pos += 4
        _span(data, pos, 4 * nrel, "ML2Q relocation table")
        seen: set[int] = set()
        for index in range(nrel):
            word = _u32(data, pos, f"ML2Q relocation {index}")
            offset, kind = word & 0x3FFFFFFF, word >> 30
            _need(kind <= 1 and offset >= 4 and offset % 4 == 0 and offset + 4 <= size,
                  f"ML2Q relocation {index}: invalid kind or offset")
            _need(offset not in seen, f"ML2Q relocation {index}: duplicate shim offset")
            seen.add(offset)
            relocations.append({"table_offset": pos, "offset": offset, "kind": kind})
            pos += 4
    _need(pos == len(data), "ML2Q: unexpected trailing bytes")
    return {"format": f"ML2Q-v{version}", "validation": "structure-and-checksums",
            "version": version, "shim_address": address,
            "code_offset": shim_offset, "code_size": size, "shim_offset": shim_offset,
            "shim_size": size, "entries": [e0, e1, e2], "v1_builds": builds,
            "relocations": relocations, "checksums": checksums}


def _lut(data: bytes, check_hashes: bool) -> dict[str, Any]:
    """Check bundle framing/CRCs only; hardware recipe ranges remain unverified."""
    magic, version, count, size = struct.unpack("<8sIII", _span(data, 0, 20, "ZVLOOK01 header"))
    _need(magic == b"ZVLOOK01" and version == 1 and 1 <= count <= 18 and size == 2156,
          "ZVLOOK01: invalid magic/version/count/record size")
    _need(len(data) == 20 + count * size + 4, "ZVLOOK01: size mismatch")
    checksums = []
    for start, length, what in [(20 + index * size, size - 4, f"ZVLOOK01 record {index}")
                                for index in range(count)] + [(0, len(data) - 4, "ZVLOOK01 file")]:
        offset = start + length
        calculated = zlib.crc32(data[start:offset]) & 0xFFFFFFFF
        stored = _u32(data, offset, what)
        if check_hashes:
            _need(stored == calculated, f"{what}: CRC32 checksum mismatch")
        checksums.append({"algorithm": "crc32", "offset": offset,
                          "data_offset": start, "data_size": length,
                          "stored": stored, "calculated": calculated})
    return {"format": "ZVLOOK01-v1", "validation": "framing-and-crc-only",
            "version": version, "record_count": count, "checksums": checksums,
            "limitations": ["LUT hardware parameter ranges and record identity are not validated."]}


def _parse(path: str, data: bytes, check_hashes: bool) -> dict[str, Any]:
    _need(isinstance(data, bytes), "payload must be bytes")
    leaf = str(path).replace("\\", "/").rsplit("/", 1)[-1].lower()
    magic = struct.unpack_from("<I", data)[0] if len(data) >= 4 else None
    if leaf.endswith(".mod") or magic == SMOD_MAGIC:
        result = _smod(data, check_hashes)
    elif leaf == "core.bin" or magic == CORE_MAGIC:
        result = _core(data, check_hashes)
    elif leaf == "mlv2.req" or magic == REQUEST_MAGIC:
        result = _request(data, check_hashes)
    elif (data.startswith(b"ZVLOOK01") or leaf == "a7c_extra_11.bin"
          or "/zvc/" in "/" + str(path).replace("\\", "/").lower()):
        result = _lut(data, check_hashes)
    else:
        result = {"format": "ELF-opaque" if data.startswith(b"\x7fELF") else "opaque",
                  "validation": "identity-only", "checksums": [],
                  "limitations": ["Only size and SHA-256 are reported; no container, ABI, or code validation."]}
    result.update(size=len(data), sha256=hashlib.sha256(data).hexdigest(),
                  execution_validated=False)
    return result


def validate_payload(path: str, data: bytes) -> dict[str, Any]:
    """Validate a recognized container; otherwise return explicit identity-only metadata.

    The caller must bind all files, including opaque ELF/KO, to an approved
    manifest. A successfully parsed container is not proof of compatibility.
    Raises PayloadError for malformed recognized formats.
    """
    return _parse(path, data, True)


def repair_checksums(path: str, data: bytes) -> bytes:
    """Recompute only the declared FNV fields of a structurally valid container.

    Existing bad checksums are expected after an intentional patch; invalid
    structure is still rejected. This never repairs LUT/ELF/opaque bytes, never
    resizes a file and never changes code, hook records, relocation entries,
    names, or trailer contents other than their explicit checksum word.
    """
    info = _parse(path, data, False)
    if not info["format"].startswith(("SMOD-", "MLCR-", "ML2Q-")):
        validate_payload(path, data)
        return data
    result = bytearray(data)
    for checksum in info["checksums"]:
        _need(checksum["algorithm"] == "fnv1a-32", "unexpected checksum algorithm")
        struct.pack_into("<I", result, checksum["offset"], checksum["calculated"])
    repaired = bytes(result)
    validate_payload(path, repaired)
    return repaired
