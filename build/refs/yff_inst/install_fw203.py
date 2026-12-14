#!/usr/bin/env python3
"""Candidate A7C FW 2.03 installer. Default mode verifies local files only.

Based on sony-a7c-open-plugin (https://github.com/waisiwei17/sony-a7c-open-plugin)
and the FW2.03 research in tinthien7918/sony-a7c-lut-and-menu.
No physical-camera validation is claimed. Jiritsu startup temporarily writes
/tmp/jiritsu even when the requested business operation is check-only/status.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import sys
import uuid
import zlib

from adapter import load_profile, safe_rel
from smod import validate_payload

HERE = Path(__file__).resolve().parent
VERSION = b"39119_08.2026013101"
BOOT_ROOT = "/setting/a7c_boot"
PRELOAD_PATH = "/etc/ld.so.preload"
PRELOAD_LINE = b"/setting/a7c_boot/a7c_preload.so"
BOOT_NAMES = ("a7c_preload.so", "a7c_bootd.elf", "core.bin", "mlv2.req", "mlv2_guard", "zvc_fl4.ko")
BOOT_MODES = {name: ("755" if name in ("a7c_preload.so", "a7c_bootd.elf", "mlv2_guard") else "644") for name in BOOT_NAMES}
SD_NAMES_V040 = ("mods/MenuTouchFull.mod", "mods/LookPicker.mod", "mods/AspectCrop.mod",
                 "mods/ShutterSound.mod", "ZVC/a7c_extra_11.bin")
SD_NAMES_BY_RELEASE = {
    "waisiwei17/sony-a7c-open-plugin v0.4.0": SD_NAMES_V040,
    "waisiwei17/sony-a7c-open-plugin v0.5.0": SD_NAMES_V040 + ("mods/ScreenCal.mod",),
}
RUNTIME_NAMES = ("core.bin", "mlv2.req", "mlv2_guard", "zvc_fl4.ko")
# Keep the v0.4.0 constants for existing tooling; verification chooses the
# exact release layout from the hash-pinned profile.
SD_NAMES = SD_NAMES_V040
EXPECTED_PATHS = {"payloads/boot_shell/" + name for name in BOOT_NAMES} | {"sd_card_files/" + name for name in SD_NAMES_V040}
DEST_ALLOWLIST = {BOOT_ROOT + "/" + name for name in BOOT_NAMES} | {PRELOAD_PATH}


class InstallError(RuntimeError):
    """A bounded check or a reported camera command failed; no implicit retry."""


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def quote(value: str) -> str:
    return "'" + value.replace("'", "'\\''") + "'"


def stamp() -> str:
    return datetime.now(timezone(timedelta(hours=8))).strftime("%Y%m%d_%H%M%S")


def _write_json(path: Path, value: dict) -> None:
    raw = (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    path.write_bytes(raw)
    if path.read_bytes() != raw:
        raise InstallError("Local journal readback failed")


def _check_elf(name: str, data: bytes) -> None:
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        raise InstallError(f"Not ARM32 little-endian ELF: {name}")
    header = struct.unpack_from("<16sHHIIIIIHHHHHH", data)
    expected_type = 3 if name.endswith(".so") else 1 if name.endswith(".ko") else 2
    if header[1] != expected_type or header[2] != 40 or header[8] != 52:
        raise InstallError(f"Wrong ARM ELF header/type: {name}")
    phoff, shoff, phentsize, phnum, shentsize, shnum = header[5], header[6], header[9], header[10], header[11], header[12]
    for offset, size, count, required in ((phoff, phentsize, phnum, 32), (shoff, shentsize, shnum, 40)):
        if count and (size != required or offset > len(data) or count * size > len(data) - offset):
            raise InstallError(f"ELF table outside file: {name}")
    for index in range(phnum):
        typ, offset, _, _, filesz, memsz, flags, _ = struct.unpack_from("<8I", data, phoff + index * phentsize)
        if offset > len(data) or filesz > len(data) - offset or filesz > memsz:
            raise InstallError(f"ELF segment outside file: {name}")
        if typ == 1 and flags & 7 == 7:
            raise InstallError(f"Unexpected writable/executable ELF load segment: {name}")


@dataclass
class VerifiedPackage:
    root: Path
    profile: dict
    files: dict[str, bytes]
    validation: list[dict]
    sd_names: tuple[str, ...]

    @property
    def boot(self) -> dict[str, bytes]:
        return {BOOT_ROOT + "/" + name: self.files["payloads/boot_shell/" + name] for name in BOOT_NAMES}

    @property
    def sd(self) -> dict[str, bytes]:
        # Provide a complete card layout alongside the persistent runtime files.
        result = {name: self.files["sd_card_files/" + name] for name in self.sd_names}
        result.update({"a7c_boot/" + name: self.files["payloads/boot_shell/" + name] for name in RUNTIME_NAMES})
        if len(result) != len(self.sd_names) + len(RUNTIME_NAMES):
            raise InstallError("The SD package has an incomplete runtime layout")
        return result


def verify_local(package: Path, profile_path: Path) -> VerifiedPackage:
    profile = load_profile(profile_path)
    if profile.get("hardware_hold"):
        raise InstallError("Hardware hold: " + str(profile["hardware_hold"]))
    if profile.get("unresolved"):
        raise InstallError("The adaptation profile has unresolved items; package use is disabled")
    sd_names = SD_NAMES_BY_RELEASE.get(profile.get("source_release"))
    if sd_names is None:
        raise InstallError("Unrecognized source release in profile")
    expected_paths = {"payloads/boot_shell/" + name for name in BOOT_NAMES} | {"sd_card_files/" + name for name in sd_names}
    specs = {spec["path"]: spec for spec in profile["files"]}
    if set(specs) != expected_paths or len(profile["files"]) != len(expected_paths):
        raise InstallError("The target profile does not contain the exact runtime files for this release")
    root = package.resolve()
    if not root.is_dir():
        raise InstallError(f"Package directory is missing: {package}")
    files, rows = {}, []
    for relative in sorted(expected_paths):
        path = root / safe_rel(relative)
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root):
            raise InstallError(f"Missing or unsafe package file: {relative}")
        data = path.read_bytes()
        if sha(data) != specs[relative]["sha256_after"]:
            raise InstallError(f"Target SHA-256 mismatch: {relative}")
        info = validate_payload(relative, data)
        if data.startswith(b"\x7fELF"):
            _check_elf(path.name, data)
        if path.name in ("a7c_preload.so", "a7c_bootd.elf") and VERSION not in data:
            raise InstallError(f"FW2.03 boot version string is missing: {relative}")
        files[relative] = data
        rows.append({"path": relative, "bytes": len(data), "sha256": sha(data),
                     "format": info["format"], "execution_validated": False})
    extra = {path.name for path in (root / "sd_card_files/mods").glob("*.mod")} - {name.split("/")[-1] for name in sd_names if name.endswith(".mod")}
    if extra:
        raise InstallError("Unknown extra plugins: " + ", ".join(sorted(extra)))
    for name in RUNTIME_NAMES:
        alias = root / "sd_card_files/a7c_boot" / name
        expected = files["payloads/boot_shell/" + name]
        if (alias.is_symlink() or not alias.is_file() or not alias.resolve().is_relative_to(root)
                or alias.read_bytes() != expected):
            raise InstallError("Missing or mismatched SD boot runtime alias: a7c_boot/" + name)
    result = VerifiedPackage(root, profile, files, rows, sd_names)
    result.sd  # Check the complete version-specific card layout.
    return result


def _new_backup(root: Path, prefix: str) -> Path:
    if root.is_symlink():
        raise InstallError("Backup root must not be a symlink")
    root.mkdir(parents=True, exist_ok=True)
    target = root / (prefix + "_" + stamp() + "_" + uuid.uuid4().hex[:8])
    target.mkdir(mode=0o700)
    return target


def verify_sd_card(package: VerifiedPackage, sd_dir: Path) -> dict:
    if sd_dir.is_symlink() or not sd_dir.is_dir():
        raise InstallError("An explicit existing SD card directory is required")
    root = sd_dir.resolve()
    for relative, expected in package.sd.items():
        path = root / safe_rel(relative)
        if (path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root)
                or path.read_bytes() != expected):
            label = "nine" if len(package.sd) == 9 else str(len(package.sd))
            raise InstallError(f"SD card is missing or differs from the required {label}-file layout: " + relative)
    return {"sd_root": str(root), "verified_files": len(package.sd),
            "A7C_OFF_present": (root / "A7C_OFF").exists()}


def prepare_sd(package: VerifiedPackage, sd_dir: Path, backup_root: Path) -> dict:
    if sd_dir.is_symlink() or not sd_dir.is_dir():
        raise InstallError("--sd-dir must explicitly identify an existing SD card directory")
    root = sd_dir.resolve()
    if root == package.root or root.is_relative_to(package.root) or package.root.is_relative_to(root):
        raise InstallError("SD target and package tree must be separate")
    targets = {}
    for relative, data in package.sd.items():
        target = root / safe_rel(relative)
        if target.is_symlink() or not target.resolve().is_relative_to(root):
            raise InstallError(f"Unsafe SD destination: {relative}")
        if target.exists() and not target.is_file():
            raise InstallError(f"SD destination is not a regular file: {relative}")
        targets[relative] = (target, data)
    backup = _new_backup(backup_root, "sd")
    record = {"mode": "prepare-sd", "sd_root": str(root), "backup_dir": str(backup),
              "status": "backing-up", "files": [], "written": [], "camera_contact": False}
    # Snapshot every file before creating or replacing any card destination.
    for relative, (target, _) in targets.items():
        entry = {"path": relative, "present": target.is_file()}
        if entry["present"]:
            old = target.read_bytes()
            saved = backup / "files" / safe_rel(relative)
            saved.parent.mkdir(parents=True, exist_ok=True)
            saved.write_bytes(old)
            if saved.read_bytes() != old:
                raise InstallError("SD backup readback failed")
            entry.update(bytes=len(old), sha256=sha(old), mode=stat.S_IMODE(target.stat().st_mode))
        record["files"].append(entry)
    _write_json(backup / "manifest.json", record)
    try:
        for relative, (target, data) in targets.items():
            target.parent.mkdir(parents=True, exist_ok=True)
            partial = target.with_name(target.name + ".part-" + uuid.uuid4().hex)
            partial.write_bytes(data)
            if partial.read_bytes() != data:
                raise InstallError(f"SD staging readback failed: {relative}")
            os.replace(partial, target)
            if target.read_bytes() != data:
                raise InstallError(f"SD destination readback failed: {relative}")
            record["written"].append({"path": relative, "sha256": sha(data)})
            _write_json(backup / "manifest.json", record)
        record.update(status="complete", verification=verify_sd_card(package, root))
    except BaseException as exc:
        record.update(status="failed", error=repr(exc))
        raise
    finally:
        _write_json(backup / "manifest.json", record)
    return record


def _permissions(text: str) -> str:
    token = text.split()[0] if text.split() else ""
    if not re.fullmatch(r"-[rwxstST-]{9}", token):
        raise InstallError("Cannot determine original regular-file permissions")
    value = 0
    for index, char in enumerate(token[1:]):
        if char in "rwxst":
            value |= 1 << (8 - index)
    if token[3] in "sS":
        value |= 0o4000
    if token[6] in "sS":
        value |= 0o2000
    if token[9] in "tT":
        value |= 0o1000
    return format(value, "o")


class Installer:
    def __init__(self, transport, package: VerifiedPackage, backup_root: Path):
        self.transport, self.package, self.backup_root = transport, package, backup_root
        self.record = {"candidate": True, "camera_execution_validated": False,
                       "version": VERSION.decode(), "events": [], "modified": [],
                       "preload_activation_attempted": False}
        self.backup_dir: Path | None = None
        self.snapshots: dict[str, dict] = {}
        self._stage_root = "/tmp_bt/a7c_fw203/stage-" + uuid.uuid4().hex

    def _save(self):
        if self.backup_dir is not None:
            _write_json(self.backup_dir / "journal.json", self.record)

    def _sh(self, command: str) -> str:
        code, output = self.transport.run_sh(command)
        if code != 0:
            raise InstallError(f"Camera command reported rc={code}: {command}: {output}")
        return output

    def _kind(self, path: str) -> str:
        cmd = ("if [ -L {0} ]; then printf A7C_LINK; elif [ -f {0} ]; then printf A7C_FILE; "
               "elif [ -e {0} ]; then printf A7C_OTHER; else printf A7C_ABSENT; fi").format(quote(path))
        result = self._sh(cmd).strip()
        if result not in ("A7C_LINK", "A7C_FILE", "A7C_OTHER", "A7C_ABSENT"):
            raise InstallError(f"Ambiguous file state: {path}: {result!r}")
        return result

    def _optional(self, path: str) -> bytes | None:
        kind = self._kind(path)
        if kind == "A7C_ABSENT":
            return None
        if kind != "A7C_FILE":
            raise InstallError(f"Refusing non-regular camera path: {path}")
        return self.transport.read_file(path, 512 * 1024)

    def preflight(self, *, strict: bool = True) -> dict:
        # These are business-level reads, in addition to the transport's two
        # pre-loader checks. No business write occurs for a mismatched camera.
        versions = [self.transport.read_file("/version.txt", 64) for _ in range(2)]
        if versions != [VERSION, VERSION]:
            raise InstallError("Two exact A7C FW2.03 version reads are required")
        applets = set(self._sh("busybox --list").split())
        required = {"cat", "ls", "mkdir", "cp", "mv", "chmod", "sync", "rm"}
        if not required <= applets:
            raise InstallError("Required busybox applets missing: " + ", ".join(sorted(required - applets)))
        kernel = self._sh("busybox cat /proc/version")
        mounts = self._sh("busybox cat /proc/mounts")
        modules = self._sh("busybox cat /proc/modules")
        if "3.0.27_nl-rt106" not in kernel:
            raise InstallError("Unexpected camera kernel")
        rows = [line.split() for line in mounts.splitlines()]
        ram_ok = any(len(row) >= 4 and row[1] == "/tmp_bt" and row[2] == "tmpfs" and "rw" in row[3].split(",") for row in rows)
        if not ram_ok:
            raise InstallError("/tmp_bt is not rw tmpfs; enable Bluetooth and disable Airplane Mode")
        for path in ("/setting", BOOT_ROOT, "/etc"):
            if self._kind(path) == "A7C_LINK":
                raise InstallError(f"Symlink camera parent is unsupported: {path}")
        preload = self._optional(PRELOAD_PATH)
        unknown = [line.strip() for line in (preload or b"").splitlines() if line.strip() and line.strip() != PRELOAD_LINE]
        zvc_exists = self._kind("/setting/zvc") != "A7C_ABSENT"
        active = bool(re.search(r"(?m)^zvc_fl4\s", modules))
        ram_core_present = self._kind("/tmp_bt/mlv2/core.bin") != "A7C_ABSENT"
        local_sd_present = self._kind(BOOT_ROOT + "/sd") != "A7C_ABSENT"
        guard_kind = self._kind(BOOT_ROOT + "/boot.guard")
        boot_guard = self._optional(BOOT_ROOT + "/boot.guard") if guard_kind == "A7C_FILE" else None
        guard_issue = None
        if guard_kind not in ("A7C_FILE", "A7C_ABSENT"):
            guard_issue = "non-regular boot.guard was preserved"
        elif boot_guard is not None:
            if (len(boot_guard) != 16 or boot_guard[:4] != b"A7CG"
                    or struct.unpack_from("<I", boot_guard, 12)[0] != (zlib.crc32(boot_guard[:12]) & 0xFFFFFFFF)):
                guard_issue = "unknown boot.guard; preserve and review the previous installation"
            elif struct.unpack_from("<I", boot_guard, 4)[0] >= 2:
                guard_issue = "boot.guard is tripped; preserve the failure evidence before reinstalling"
        conflicts = []
        if unknown:
            conflicts.append("unknown /etc/ld.so.preload entries")
        if zvc_exists:
            conflicts.append("existing /setting/zvc workspace")
        if active:
            conflicts.append("zvc_fl4 is currently loaded; cold boot with plugins disabled before changing boot files")
        if ram_core_present:
            conflicts.append("plugin RAM core is present; cold boot with plugins disabled before changing boot files")
        if local_sd_present:
            conflicts.append("existing /setting/a7c_boot/sd takes priority over the new SD card; preserve and remove it through the previous installation's workflow")
        if guard_issue:
            conflicts.append(guard_issue)
        result = {"kernel": kernel, "tmp_bt_rw_tmpfs": True, "modules": modules,
                  "preload_present": preload is not None, "preload_has_own_line": PRELOAD_LINE in [x.strip() for x in (preload or b"").splitlines()],
                  "conflicts": conflicts, "ready_for_install": not conflicts,
                  "transport_startup_temporarily_writes_tmp_jiritsu": True,
                  "local_sd_fallback_present": local_sd_present,
                  "ram_core_present": ram_core_present,
                  "boot_guard_sha256": sha(boot_guard) if boot_guard is not None else None,
                  "sd_required_files": sorted(self.package.sd)}
        self.record["preflight"] = result
        if strict and conflicts:
            raise InstallError("; ".join(conflicts))
        return result

    def _snapshot(self, mode: str) -> None:
        self.backup_dir = _new_backup(self.backup_root, mode)
        self.record.update(mode=mode, backup_dir=str(self.backup_dir), status="backing-up")
        for path in sorted(DEST_ALLOWLIST):
            raw = self._optional(path)
            entry = {"path": path, "present": raw is not None}
            if raw is not None:
                entry["mode"] = _permissions(self._sh("busybox ls -ldn " + quote(path)))
                entry.update(bytes=len(raw), sha256=sha(raw), local="files/" + path.lstrip("/"))
                saved = self.backup_dir / safe_rel(entry["local"])
                saved.parent.mkdir(parents=True, exist_ok=True)
                saved.write_bytes(raw)
                if saved.read_bytes() != raw:
                    raise InstallError(f"Local camera backup readback failed: {path}")
            self.snapshots[path] = entry
        manifest = {"version": VERSION.decode(), "mode": mode, "files": list(self.snapshots.values())}
        _write_json(self.backup_dir / "manifest.json", manifest)
        # Read all saved bytes once more before any camera mutation.
        for entry in manifest["files"]:
            if entry["present"] and sha((self.backup_dir / safe_rel(entry["local"])).read_bytes()) != entry["sha256"]:
                raise InstallError("Camera backup SHA-256 recheck failed")
        self.record["status"] = "backup-complete"
        self._save()

    def _stage(self, name: str, data: bytes) -> str:
        if not re.fullmatch(r"[A-Za-z0-9_.-]+", name):
            raise InstallError("Unsafe stage name")
        path = self._stage_root + "/" + name
        if data:
            self.transport.write_ram_file(path, data)
        else:
            # Empty pre-existing preload files can be restored exactly.
            self._sh("busybox mkdir -p %s && : > %s" % (quote(self._stage_root), quote(path)))
        if self.transport.read_file(path, max(1, len(data))) != data:
            raise InstallError("Installer RAM stage readback mismatch: " + name)
        self.record["events"].append({"stage": path, "sha256": sha(data), "verified": True})
        self._save()
        return path

    def _copy(self, stage: str, destination: str, data: bytes, mode: str) -> None:
        if destination not in DEST_ALLOWLIST or not stage.startswith(self._stage_root + "/") or not re.fullmatch(r"[0-7]{3,4}", mode):
            raise InstallError("Persistent destination is outside the exact seven-file allowlist")
        if destination not in self.record["modified"]:
            self.record["modified"].append(destination)
        self._save()  # Record an attempted write before it may partially succeed.
        self._sh("[ ! -L {dst} ] && busybox cp {src} {dst} && busybox chmod {mode} {dst} && busybox sync".format(
            dst=quote(destination), src=quote(stage), mode=mode))
        if self.transport.read_file(destination, max(1, len(data))) != data:
            raise InstallError("Persistent write readback mismatch: " + destination)
        self.record["events"].append({"written": destination, "sha256": sha(data), "verified": True})
        self._save()

    def _remove(self, destination: str) -> None:
        if destination not in DEST_ALLOWLIST:
            raise InstallError("Persistent removal is outside the exact allowlist")
        if destination not in self.record["modified"]:
            self.record["modified"].append(destination)
        self._save()
        self._sh("[ ! -L {dst} ] && busybox rm -f {dst} && busybox sync".format(dst=quote(destination)))
        if self._kind(destination) != "A7C_ABSENT":
            raise InstallError("Removal was not verified: " + destination)

    def install(self, *, rollback_on_failure: bool = False) -> dict:
        if self.package.profile.get("unresolved"):
            raise InstallError("The adaptation profile has unresolved items; installation is disabled")
        self.preflight(strict=True)
        self._snapshot("install")
        try:
            # Preserve unknown pre-existing boot files even with a complete
            # backup. An absent or known source/target file is acceptable.
            for path, data in self.package.boot.items():
                entry = self.snapshots[path]
                spec = next(s for s in self.package.profile["files"] if s["path"].endswith("/" + path.rsplit("/", 1)[1]))
                if entry["present"] and entry["sha256"] not in (spec["sha256_before"], spec["sha256_after"]):
                    raise InstallError("Unknown pre-existing boot file was preserved: " + path)
            staged = {path: self._stage(path.rsplit("/", 1)[1], data) for path, data in self.package.boot.items()}
            preload = PRELOAD_LINE + b"\n"
            preload_stage = self._stage("ld.so.preload", preload)
            # If upgrading a known installation, disarm the old preload before
            # any component replacement. Activation still occurs only last.
            if self.snapshots[PRELOAD_PATH]["present"]:
                self._remove(PRELOAD_PATH)
            self._sh("[ ! -L {0} ] && busybox mkdir -p {0}".format(quote(BOOT_ROOT)))
            self.record["status"] = "writing-components-preload-inactive"
            self._save()
            for path, data in self.package.boot.items():
                self._copy(staged[path], path, data, BOOT_MODES[path.rsplit("/", 1)[1]])
            # Re-read every completed component immediately before activation.
            for path, data in self.package.boot.items():
                if self.transport.read_file(path, len(data)) != data:
                    raise InstallError("Final component readback failed before activation: " + path)
            self.record["preload_activation_attempted"] = True
            self._save()
            self._copy(preload_stage, PRELOAD_PATH, preload, "644")
            self.record.update(status="installed-readback-verified", preload_active_verified=True,
                               sd_card_must_contain_prepared_files=len(self.package.sd),
                               physical_camera_function_test="not-performed")
            self._save()
            return self.record
        except BaseException as exc:
            self.record.update(status="activation-uncertain" if self.record["preload_activation_attempted"] else "failed-before-activation", error=repr(exc))
            self._save()
            # Opt-in rollback is bounded to this transaction's attempted paths
            # and a reported command/check failure. USB/timeout failures are
            # not retried or interpreted as known write outcomes.
            if rollback_on_failure and isinstance(exc, InstallError):
                try:
                    self._rollback()
                except BaseException as rollback_error:
                    self.record["rollback_error"] = repr(rollback_error)
                    self._save()
            raise

    def _rollback(self) -> None:
        modified = list(self.record["modified"])
        self.record["rollback"] = {"requested": True, "restored": []}
        if PRELOAD_PATH in modified:
            self._remove(PRELOAD_PATH)
        for path in [p for p in modified if p != PRELOAD_PATH] + ([PRELOAD_PATH] if PRELOAD_PATH in modified else []):
            old = self.snapshots[path]
            if old["present"]:
                data = (self.backup_dir / safe_rel(old["local"])).read_bytes()
                if sha(data) != old["sha256"]:
                    raise InstallError("Rollback backup hash mismatch")
                staged = self._stage("rollback-" + path.rsplit("/", 1)[1], data)
                self._copy(staged, path, data, old["mode"])
            else:
                self._remove(path)
            self.record["rollback"]["restored"].append(path)
            self._save()
        self.record["rollback"]["status"] = "verified"
        self._save()

    def uninstall(self) -> dict:
        self.preflight(strict=False)
        self._snapshot("uninstall")
        try:
            old_preload = self._optional(PRELOAD_PATH)
            if old_preload is not None:
                cleaned = b"".join(line for line in old_preload.splitlines(keepends=True) if line.strip() != PRELOAD_LINE)
                if cleaned != old_preload:
                    if cleaned:
                        staged = self._stage("cleaned-ld.so.preload", cleaned)
                        self._copy(staged, PRELOAD_PATH, cleaned, self.snapshots[PRELOAD_PATH]["mode"])
                    else:
                        self._remove(PRELOAD_PATH)
            self.record["retained_unknown"] = []
            self.record["removed"] = []
            for path in self.package.boot:
                raw = self._optional(path)
                if raw is None:
                    continue
                spec = next(s for s in self.package.profile["files"] if s["path"].endswith("/" + path.rsplit("/", 1)[1]))
                if sha(raw) in (spec["sha256_before"], spec["sha256_after"]):
                    self._remove(path)
                    self.record["removed"].append(path)
                else:
                    self.record["retained_unknown"].append({"path": path, "sha256": sha(raw)})
            self.record.update(status="uninstalled-owned-files-only", recursive_delete=False,
                               sd_card_files_retained=True)
            self._save()
            return self.record
        except BaseException as exc:
            self.record.update(status="uninstall-incomplete", error=repr(exc))
            self._save()
            raise

    def status(self) -> dict:
        result = self.preflight(strict=False)
        result["files"] = []
        for path in sorted(DEST_ALLOWLIST):
            raw = self._optional(path)
            result["files"].append({"path": path, "present": raw is not None,
                                     "sha256": sha(raw) if raw is not None else None})
        return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, default=HERE / "output/v0.4.0-fw203-final")
    parser.add_argument("--profile", type=Path, default=HERE / "profiles/v0.4.0-fw203.json")
    parser.add_argument("--mode", choices=("verify-local", "prepare-sd", "check-only", "install", "status", "uninstall"), default="verify-local")
    parser.add_argument("--sd-dir", type=Path)
    parser.add_argument("--backup-root", type=Path, default=HERE / "backups")
    parser.add_argument("--toolkit", type=Path, default=HERE / "transport-toolkit")
    vendor_default = HERE / "vendor_usb"
    if not (vendor_default / "pmca").is_dir():
        vendor_default = HERE / "upstream/release/v0.3-sd-boot/vendor_usb"
    parser.add_argument("--pmca", type=Path, default=vendor_default)
    parser.add_argument("--session-dir", type=Path)
    parser.add_argument("--confirm-install", action="store_true")
    parser.add_argument("--confirm-uninstall", action="store_true")
    parser.add_argument("--rollback-on-failure", action="store_true", help="Attempt bounded backup restoration only after a reported install check/command failure, never a USB timeout")
    args = parser.parse_args(argv)
    try:
        package = verify_local(args.package, args.profile)
        print(f"[PASS] {len(package.validation)} target hashes and payload containers. Physical test scope is release-specific.")
        if args.mode == "verify-local":
            print(f"[OFFLINE] No USB, no camera contact. Complete {len(package.sd)}-file SD layout verified.")
            if package.profile.get("unresolved"):
                print("[STOP] Profile has unresolved items; installation remains disabled.")
                return 2
            return 0
        if args.mode == "prepare-sd":
            if args.sd_dir is None:
                raise InstallError("--sd-dir is required; no card or drive is guessed")
            result = prepare_sd(package, args.sd_dir, args.backup_root)
        else:
            if args.sd_dir is not None:
                verify_sd_card(package, args.sd_dir)
            if args.mode == "install" and not args.confirm_install:
                raise InstallError("--confirm-install is required for six boot files and final preload activation")
            if args.mode == "uninstall" and not args.confirm_uninstall:
                raise InstallError("--confirm-uninstall is required to remove only known owned files and the own preload line")
            if args.mode == "install" and package.profile.get("unresolved"):
                raise InstallError("Profile has unresolved items; no connection was attempted")
            print("[CAMERA] Jiritsu startup temporarily writes /tmp/jiritsu; this is not a zero-write check. Read the version-specific hardware report before proceeding.")
            from fw203_transport import run_with_camera
            def connected(transport):
                installer = Installer(transport, package, args.backup_root)
                if args.mode == "install":
                    return installer.install(rollback_on_failure=args.rollback_on_failure)
                if args.mode == "uninstall":
                    return installer.uninstall()
                if args.mode == "status":
                    return installer.status()
                return installer.preflight(strict=True)
            result = run_with_camera(connected, args.toolkit, session_dir=args.session_dir, pmca_path=args.pmca)
            print("[ACTION] After service cleanup/close, power off, disconnect USB and remove the battery to end the RAM child.")
        print(json.dumps(result, ensure_ascii=False, indent=2))
        return 0
    except (OSError, ValueError, RuntimeError, TimeoutError) as exc:
        print("[STOP] " + str(exc), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
