#!/usr/bin/env python3
"""Offline, hash-pinned Sony A7C release adapter. Never opens a camera.

Required Notice: Copyright (c) 2026 Sony a7C (ILCE-7C) Open Plugin Project Contributors
(https://github.com/waisiwei17/sony-a7c-open-plugin).
Adaptations of upstream artifacts remain subject to their original licenses.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import sys
import tempfile
import zipfile

from smod import PayloadError, repair_checksums, validate_payload

HERE = Path(__file__).resolve().parent
DEFAULT_PROFILE = HERE / "profiles" / "v0.4.0-fw203.json"


class AdaptError(ValueError):
    pass


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def safe_rel(raw: str) -> Path:
    p = PurePosixPath(raw)
    if not raw or "\\" in raw or p.is_absolute() or any(x in ("", ".", "..") for x in raw.split("/")) or ":" in raw:
        raise AdaptError(f"Unsafe relative path: {raw!r}")
    return Path(*p.parts)


def extract_zip(path: Path, root: Path) -> None:
    """Bounded extraction without symlinks, duplicate names or path traversal."""
    with zipfile.ZipFile(path) as z:
        infos = z.infolist()
        if len(infos) > 5000 or sum(i.file_size for i in infos) > 100 * 1024 * 1024:
            raise AdaptError("Release archive exceeds the 5000-file / 100 MiB limit")
        seen = set()
        for i in infos:
            safe_rel(i.orig_filename.rstrip("/"))
            rel = safe_rel(i.filename.rstrip("/"))
            key = str(rel).casefold()
            if key in seen:
                raise AdaptError(f"Duplicate archive path: {rel}")
            seen.add(key)
            if (i.external_attr >> 16) & 0o170000 == 0o120000:
                raise AdaptError(f"Archive symlink is not supported: {rel}")
            dest = root / rel
            if i.is_dir():
                dest.mkdir(parents=True, exist_ok=True)
            else:
                dest.parent.mkdir(parents=True, exist_ok=True)
                with z.open(i) as src, dest.open("xb") as out:
                    shutil.copyfileobj(src, out)


def find_release(source: Path) -> Path:
    choices = [source, source / "release" / "v0.3-sd-boot"]
    if source.is_dir():
        choices.extend(p.parent for p in source.glob("*/deploy_a7c_sd_boot.py"))
        choices.extend(p.parent for p in source.glob("*/release/v0.3-sd-boot/deploy_a7c_sd_boot.py"))
    found = {p.resolve() for p in choices if (p / "payloads/boot_shell/core.bin").is_file() and (p / "sd_card_files/mods").is_dir()}
    if len(found) != 1:
        raise AdaptError(f"Expected one full SD-boot release, found {len(found)}. The new-mods-only ZIP is insufficient.")
    return found.pop()


def load_profile(path: Path) -> dict:
    obj = json.loads(path.read_text(encoding="utf-8-sig"))
    if obj.get("schema") != 1 or obj.get("target_firmware") != "39119_08.2026013101":
        raise AdaptError("Unsupported profile schema or firmware")
    paths = []
    for spec in obj["files"]:
        paths.append(str(safe_rel(spec["path"])).casefold())
        for key in ("sha256_before", "sha256_after"):
            if len(spec[key]) != 64 or any(c not in "0123456789abcdef" for c in spec[key]):
                raise AdaptError(f"Invalid profile hash: {spec['path']}")
    if len(paths) != len(set(paths)) or len(paths) < 11:
        raise AdaptError("Profile must list all release runtime artifacts without duplicates")
    return obj


def apply_bytes(data: bytes, spec: dict) -> bytes:
    if digest(data) != spec["sha256_before"]:
        raise AdaptError(f"Unknown input hash: {spec['path']}")
    validate_payload(spec["path"], data)
    if spec.get("replacement_file"):
        result = (HERE / safe_rel(spec["replacement_file"])).read_bytes()
        validate_payload(spec["path"], result)
        if digest(result) != spec["sha256_after"]:
            raise AdaptError(f"Replacement hash differs: {spec['path']}")
        return result
    out = bytearray(data)
    touched = set()
    for edit in spec.get("edits", []):
        off = edit["offset"]
        before, after = bytes.fromhex(edit["before"]), bytes.fromhex(edit["after"])
        if not isinstance(off, int) or off < 0 or not before or len(before) != len(after) or off + len(before) > len(out):
            raise AdaptError(f"Invalid edit bounds: {spec['path']}")
        cells = set(range(off, off + len(before)))
        if cells & touched:
            raise AdaptError(f"Overlapping profile edits: {spec['path']}")
        touched |= cells
        if data[off:off + len(before)] != before:
            raise AdaptError(f"Original bytes differ at {spec['path']}+0x{off:x}")
        out[off:off + len(before)] = after
    result = repair_checksums(spec["path"], bytes(out))
    validate_payload(spec["path"], result)
    if digest(result) != spec["sha256_after"]:
        raise AdaptError(f"Patched hash differs from reviewed profile: {spec['path']}")
    return result


def audit(release: Path, profile: dict) -> dict:
    rows = []
    for spec in profile["files"]:
        p = release / safe_rel(spec["path"])
        status = "missing"
        info = {}
        if p.is_file():
            if p.is_symlink():
                raise AdaptError(f"Symlink input is not supported: {p}")
            b = p.read_bytes()
            h = digest(b)
            status = "known-source" if h == spec["sha256_before"] else "already-target" if h == spec["sha256_after"] else "unknown-update"
            try:
                info = validate_payload(spec["path"], b)
            except PayloadError as e:
                status, info = "invalid", {"error": str(e), "sha256": h}
        rows.append({"path": spec["path"], "status": status, **info})
    extra = sorted(p.name for p in (release / "sd_card_files/mods").glob("*.mod") if "sd_card_files/mods/" + p.name not in {s["path"] for s in profile["files"]})
    ready = (all(r["status"] in ("known-source", "already-target") for r in rows)
             and not extra and not profile.get("unresolved") and not profile.get("hardware_hold"))
    return {"source": str(release), "target_firmware": profile["target_firmware"], "offline_patch_ready": ready,
            "camera_verified": False, "files": rows, "unknown_mods": extra, "unresolved": profile.get("unresolved", []),
            "hardware_hold": profile.get("hardware_hold"), "limitations": profile.get("limitations", [])}


def build(release: Path, output: Path, profile: dict, *, allow_research: bool = False) -> dict:
    report = audit(release, profile)
    if not report["offline_patch_ready"] and not (allow_research and all(r["status"] == "known-source" for r in report["files"]) and not report["unknown_mods"]):
        raise AdaptError("Input is unknown/incomplete or profile has unresolved items. Run audit and read the report; no files were changed.")
    output = output.resolve()
    if output.exists():
        raise AdaptError(f"Output already exists; choose a new directory: {output}")
    if release == output or release in output.parents or output in release.parents:
        raise AdaptError("Output and source must be separate directories")
    # Compute everything before publication; the original package is the rollback copy.
    files = {}
    for spec, row in zip(profile["files"], report["files"]):
        data = (release / safe_rel(spec["path"])).read_bytes()
        files[spec["path"]] = data if row["status"] == "already-target" else apply_bytes(data, spec)
    for name in ("core.bin", "mlv2.req", "mlv2_guard", "zvc_fl4.ko"):
        files["sd_card_files/a7c_boot/" + name] = files["payloads/boot_shell/" + name]
    output.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix=".a7c-adapt-", dir=output.parent))
    try:
        for rel, data in files.items():
            p = stage / safe_rel(rel)
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
            if p.read_bytes() != data:
                raise AdaptError(f"Readback mismatch: {rel}")
        # Preserve the original notices and manifests alongside the new manifest.
        for name in ("LICENSE", "NOTICE", "THIRD_PARTY_NOTICES.md", "MANIFEST.sha256", "a7c_pack_lut_bundle.py", "a7c_sound_studio.html", "LUT_IMPORT_GUIDE.md"):
            p = release / name
            if p.is_file():
                dest = stage / ("UPSTREAM_MANIFEST.sha256" if name == "MANIFEST.sha256" else name)
                shutil.copyfile(p, dest)
        is_v050 = profile.get("source_release", "").endswith("v0.5.0")
        validation = ("this-build-offline; corrected ScreenCal bytes passed a short test on one previously installed FW2.03 camera; fresh full install untested" if is_v050 else
                      "this-build-offline; matching ShutterSound bytes tested on one previously installed camera")
        report.update(profile_id=profile["profile_id"], validation=validation,
                      automatic_installation=False,
                      status="hardware-failure-research-only" if profile.get("hardware_hold") else "research-candidate" if profile.get("unresolved") else "experimental-offline-build")
        report["output_hashes"] = {rel: digest(data) for rel, data in files.items()}
        (stage / "ADAPTATION_REPORT.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        (stage / "MANIFEST.sha256").write_text("".join(f"{digest(data)}  {rel}\n" for rel, data in sorted(files.items())), encoding="ascii")
        hardware_note = ("The original SC-001 ScreenCal port failed on first open. This corrected ScreenCal passed a short test on one previously installed FW2.03 camera; this full build has not had a fresh-install test.\n" if is_v050 else
                         "The matching ShutterSound.mod passed a short test on one previously installed FW2.03 camera; this complete build has not had a fresh-install test.\n")
        (stage / "READ_ME_FIRST.txt").write_text(
            "Sony A7C FW 2.03 local experimental plugin build.\n"
            + hardware_note +
            "Do not run the original FW 2.00 installer. Use the separate explicit FW2.03 installer.\n"
            "Read ADAPTATION_REPORT.json, including unresolved items, before using these artifacts.\n"
            "Original source: https://github.com/waisiwei17/sony-a7c-open-plugin\n"
            "Reference: https://github.com/tinthien7918/sony-a7c-lut-and-menu\n", encoding="utf-8")
        os.rename(stage, output)
    finally:
        if stage.exists():
            shutil.rmtree(stage)
    return report


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("command", choices=("audit", "adapt"), nargs="?", default="audit")
    ap.add_argument("--source", type=Path, default=HERE / "upstream")
    ap.add_argument("--profile", type=Path, default=DEFAULT_PROFILE)
    ap.add_argument("--output", type=Path, default=HERE / "output" / "v0.4.0-fw203-final")
    ap.add_argument("--report", type=Path)
    ap.add_argument("--research-candidate", action="store_true", help="Emit a clearly labeled offline research candidate even when profile items remain unresolved; never installs")
    args = ap.parse_args(argv)
    try:
        profile = load_profile(args.profile)
        with tempfile.TemporaryDirectory(prefix="a7c-source-") as td:
            source = args.source.resolve()
            if source.is_file():
                extract_zip(source, Path(td))
                source = Path(td)
            release = find_release(source)
            report = audit(release, profile) if args.command == "audit" else build(release, args.output, profile, allow_research=args.research_candidate)
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        for r in report["files"]:
            print(f"{r['status']:16} {r['path']}")
        for issue in report.get("unresolved", []):
            print("UNRESOLVED:", issue)
        if report.get("hardware_hold"):
            print("HARDWARE HOLD:", report["hardware_hold"])
        print("This adapter run: offline only; no USB or camera writes. The selected release still needs its own hardware validation.")
        if args.command == "adapt":
            print("Output:", args.output.resolve())
        return 0 if report["offline_patch_ready"] else 2
    except (AdaptError, PayloadError, OSError, ValueError, zipfile.BadZipFile) as e:
        print(f"[STOP] {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
