"""Candidate ILCE-7C 2.03 Jiritsu transport. Importing never contacts USB.

Based on dino2048/zv-e10-toolkit (MIT), commit
7f1acbe6a8b5c7f074583d90663729ca30f4cdd4.
This adapter has offline tests only. No A7C hardware validation is claimed.
The temporary loader uses /tmp/jiritsu (persistent storage on this camera);
normal close removes its three files, and a battery pull ends the RAM child.
"""
from __future__ import annotations

import hashlib
import importlib
import json
from pathlib import Path, PurePosixPath
import re
import sys
import tempfile
from typing import Callable, TypeVar
import uuid

EXPECTED_VERSION = b"39119_08.2026013101"
TOOLKIT_COMMIT = "7f1acbe6a8b5c7f074583d90663729ca30f4cdd4"
MAX_WRITE_BYTES = 256 * 1024
T = TypeVar("T")

TOOLKIT_HASHES = {
    "host/zve10_common.py": "a1514b058585459f20cf3b266e4ae49ffb07fadd6e6800fc867cfaf78d91cd61",
    "host/zve10_jiritsu.py": "92a332741a77dd115d0a1b82ffe21e12787600293244707d3ef8b048055eb0fc",
    "host/zve10_read_file_jiritsu.py": "57f9f0461baaac5190ab39d68fd20f40bd82746af2078da68da6923b198adc03",
    "host/zve10_emmc_layout.py": "8bd8860f47621dfd22de26771ac3735f56f8d3edc1d30a9e007c0258670a19c9",
    "host/zve10_senser.py": "1c6c9b350da1f953a32446bde5d5d5ee2c9668a7c2d6b8a4b359964f5a59fcac",
    "helpers/jiritsu-shell/launch.so": "c22deba2d43a6643c628a0dd5e7f524fa7b50dcc766fcee0eb37d667895c4b24",
}


class TransportError(RuntimeError):
    pass


def _quote(value: str) -> str:
    return "'" + value.replace("'", "'\\''") + "'"


def _ordinary_path(path: str) -> str:
    if (not isinstance(path, str) or not path.isascii() or len(path) > 240
            or not re.fullmatch(r"/[A-Za-z0-9_./-]+", path)
            or ".." in PurePosixPath(path).parts
            or str(PurePosixPath(path)) != path):
        raise ValueError("An absolute normalized ASCII camera path is required")
    if path in ("/", "/dev", "/proc", "/sys") or path.startswith(("/dev/", "/proc/", "/sys/")):
        raise ValueError("Only ordinary files are accepted; read proc/sys through shell cat")
    return path


def _ram_path(path: str) -> str:
    path = _ordinary_path(path)
    directories = ("/tmp_bt/a7c_fw203/", "/tmp_bt/mlv2/", "/tmp_bt/mods/",
                   "/tmp_bt/sd_stage/", "/tmp_bt/a7c_boot/")
    files = {"/tmp_bt/mlv2_guard", "/tmp_bt/mlv2.req", "/tmp_bt/core.bin",
             "/tmp_bt/zvc_fl4.ko", "/tmp_bt/zvc_ctl"}
    if path not in files and not path.startswith(directories):
        raise ValueError("RAM writes are limited to the A7C plugin staging paths")
    return path


def _load_toolkit(toolkit_path: str | Path, pmca_path: str | Path | None = None):
    root = Path(toolkit_path).resolve()
    linux = root if (root / "host").is_dir() else root / "linux"
    for relative, expected in TOOLKIT_HASHES.items():
        path = linux / relative
        if path.is_symlink() or not path.is_file():
            raise TransportError(f"Missing regular toolkit file: {path}")
        if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise TransportError(f"Toolkit changed; review {relative} before use")
    host = (linux / "host").resolve()
    for name in ("zve10_common", "zve10_jiritsu", "zve10_read_file_jiritsu",
                 "zve10_emmc_layout", "zve10_senser"):
        loaded = sys.modules.get(name)
        if loaded is not None and Path(loaded.__file__).resolve().parent != host:
            raise TransportError(f"Different {name} already loaded; use a fresh process")
    if pmca_path is not None:
        vendor = Path(pmca_path).resolve()
        if not (vendor / "pmca").is_dir():
            raise TransportError("pmca_path must contain the pmca package")
        sys.path.insert(0, str(vendor))
    sys.path.insert(0, str(host))
    common = importlib.import_module("zve10_common")
    jiritsu = importlib.import_module("zve10_jiritsu")
    return common, jiritsu


class FW203Transport:
    """One already-started A7C session; constructed inside run_with_camera.

    sh()/run_sh() execute in the existing root child. write_file() is RAM-only.
    Persistent installation remains the responsibility of the caller's audited
    installer. This layer never invokes the old terminal or FileControl.
    """

    def __init__(self, backend, jiritsu_module):
        self.backend = backend
        self._jiritsu = jiritsu_module
        self.closed = False
        self.audit: list[dict] = []

    @property
    def status(self) -> dict:
        return dict(self.backend.status, validation="candidate-offline-tested",
                    camera_model="ILCE-7C", target_version=EXPECTED_VERSION.decode(),
                    staging_events=list(self.audit))

    def _active(self):
        if self.closed or not self.backend.started:
            raise TransportError("Transport is closed or the root-ready check did not pass")

    def run_sh(self, command: str, timeout: float = 60) -> tuple[int, str]:
        self._active()
        result = self.backend.command("a7c", command, timeout)
        if not isinstance(result.get("exit_code"), int) or not isinstance(result.get("output"), str):
            raise TransportError("Malformed Jiritsu command result")
        return result["exit_code"], result["output"]

    sh = run_sh

    def _checked(self, command: str, timeout: float = 60) -> str:
        code, output = self.run_sh(command, timeout)
        if code:
            raise TransportError(f"Camera staging command failed ({code}): {output}")
        return output

    def read_file(self, path: str, max_bytes: int = 32 * 1024 * 1024) -> bytes:
        self._active()
        _ordinary_path(path)
        if type(max_bytes) is not int or not 1 <= max_bytes <= 32 * 1024 * 1024:
            raise ValueError("Invalid regular-file read bound")
        return self._jiritsu.read_file(self.backend.camera, path, max_bytes)

    def write_ram_file(self, path: str, data: bytes) -> None:
        self._active()
        path = _ram_path(path)
        if not isinstance(data, bytes) or not 1 <= len(data) <= MAX_WRITE_BYTES:
            raise ValueError("RAM payload must be bytes, 1..262144 bytes")
        token = uuid.uuid4().hex
        partial = path + ".part-" + token
        stage = self.backend.ram + "/payload-" + token
        event = {"path": path, "partial": partial, "stage": stage,
                 "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
                 "state": "staging"}
        self.audit.append(event)
        # Fail before staging if a target ancestor is a symlink. All path
        # components are validated above; no user text is evaluated as code.
        parent = str(PurePosixPath(path).parent)
        ancestors = [parent]
        current = PurePosixPath(parent)
        while str(current.parent) not in ("/", "."):
            current = current.parent
            ancestors.append(str(current))
        checks = " && ".join("[ ! -L %s ]" % _quote(x) for x in ancestors + [path])
        self._checked(checks + " && busybox mkdir -p " + _quote(parent))
        for index in range(0, len(data), 65536):
            chunk = data[index:index + 65536]
            self._jiritsu.upload_verified(self.backend.camera, stage, chunk)
            redirect = ">" if index == 0 else ">>"
            self._checked("busybox cat %s %s %s" % (_quote(stage), redirect, _quote(partial)))
        if self.read_file(partial, len(data)) != data:
            event["state"] = "readback-failed"
            raise TransportError("RAM staging readback mismatch; destination was not replaced")
        self._checked("busybox mv -f %s %s" % (_quote(partial), _quote(path)))
        if self.read_file(path, len(data)) != data:
            event["state"] = "destination-readback-failed"
            raise TransportError("RAM destination readback mismatch; no automatic retry")
        self._checked("busybox rm -f " + _quote(stage))
        event["state"] = "verified"

    write_file = write_ram_file

    def close(self) -> None:
        if not self.closed:
            self.backend.close()
            self.closed = True


def run_with_camera(callback: Callable[[FW203Transport], T],
                    toolkit_path: str | Path,
                    expected_version: str | bytes = EXPECTED_VERSION,
                    *, session_dir: str | Path | None = None,
                    pmca_path: str | Path | None = None,
                    driver: str = "libusb") -> T:
    """Explicitly connect once, run callback, remove loader files, close USB.

    This function is the only USB entry point in this module. It must only be
    called for the owner's requested camera operation. No automatic retry is
    performed. Physical cold power removal remains necessary after close.
    Toolkit sources and the 440-byte loader are hash-pinned; PMCA dependencies
    must already be installed. No install or driver mutation happens here.
    """
    if isinstance(expected_version, str):
        expected_version = expected_version.encode("ascii")
    if expected_version != EXPECTED_VERSION:
        raise ValueError("This adapter supports only ILCE-7C 39119_08.2026013101")
    if not callable(callback):
        raise TypeError("callback must be callable")
    common, jiritsu = _load_toolkit(toolkit_path, pmca_path)
    session = (Path(tempfile.mkdtemp(prefix="a7c-fw203-")) if session_dir is None
               else Path(session_dir))
    if (session.is_symlink() or (session.exists() and not session.is_dir())
            or (session.exists() and any(session.iterdir()))):
        raise ValueError("Use a new or empty local session directory")
    session = session.resolve()
    session.mkdir(parents=True, exist_ok=True, mode=0o700)
    result = {}

    class A7CBackend(jiritsu.JiritsuBackend):
        def __init__(self, camera):
            super().__init__(camera, session, "2.03")
            # Instance-specific guard; preserve the upstream ZV-E10 table.
            self.expected = EXPECTED_VERSION

    def connected(camera):
        camera.readHasp()
        backend = A7CBackend(camera)
        transport = None
        failure = None
        try:
            # Upstream start() reads /version.txt twice BEFORE MOUNT/upload;
            # accepts only four zero UID values in the root-ready marker.
            backend.start()
            transport = FW203Transport(backend, jiritsu)
            result["value"] = callback(transport)
        except BaseException as exc:
            failure = repr(exc)
            raise
        finally:
            try:
                if transport is not None:
                    transport.close()
            finally:
                status = (transport.status if transport else
                          dict(backend.status, validation="candidate-unconfirmed"))
                status.update(error=failure, session_dir=str(session),
                              requires_physical_power_removal=bool(backend.status.get("requires_power_cycle")))
                (session / "a7c-transport-status.json").write_text(
                    json.dumps(status, ensure_ascii=False, indent=2), encoding="utf-8")

    common.connect(connected, driver)
    if "value" not in result:
        raise TransportError("Service connection ended without completing the callback")
    return result["value"]
