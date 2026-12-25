"""Shared, fail-closed checks for the GP-50 1.1.0 / PBx B build."""
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import zipfile

PBX = Path(__file__).resolve().parents[1]
ROOT = PBX.parent
PINS = json.loads((PBX / "tools/pins.json").read_bytes())
STOCK = "0e14f2b0293be233db3da8dc3573bf9135dddc575992055570842433dadae836"
STOCK_SIZE = 1425393
TARGET = "a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323"
TARGET_SIZE = 1515642
BASE = "50691de533a8f04576bb8ed5b0cdc24ed89a15cc4a658d155c713468b72496ee"
BADGE = "5ae95310ef5c6a5469216b9d6a3479bec19bc1a9b6acb635273f71fe0ff21869"
CARD = "8d81b83ff32483c61dfa5f49a0125c051a3f2065930c0915dcd9f7ff48500d80"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def check(data, digest, name):
    require(sha(data) == digest, f"{name} SHA-256 mismatch")
    return data


def stock_file(path):
    """Accept a raw BIN or a bounded ZIP containing one matching-size BIN. Never extract a path."""
    require(path.is_file() and path.stat().st_size <= 16 << 20, "expected a local BIN or ZIP")
    with path.open("rb") as f:
        data = f.read((16 << 20) + 1)
    require(len(data) <= 16 << 20, "input too large")
    if data.startswith(b"PK"):
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            entries = [i for i in archive.infolist() if not i.is_dir()
                       and i.filename.lower().endswith(".bin") and i.file_size == STOCK_SIZE]
            require(len(entries) == 1, "expected one GP-50 1.1.0 BIN in the ZIP")
            with archive.open(entries[0]) as f:
                data = f.read(STOCK_SIZE + 1)
    require(len(data) == STOCK_SIZE, "wrong GP-50 1.1.0 BIN length")
    return check(data, STOCK, "official GP-50 1.1.0")


def regions_match(regions, pins):
    actual = {k: [len(v), sha(v)] for k, v in regions.items()}
    require(actual == pins, "region identity mismatch: " + ", ".join(
        k for k in actual.keys() | pins.keys() if actual.get(k) != pins.get(k)))


def output(path, result):
    """Publish a fully verified BIN atomically. Never overwrite, never write in this checkout."""
    require(len(result) == TARGET_SIZE, "unexpected output length")
    check(result, TARGET, "Z1.1.0B")
    print(f"Z1.1.0B  {len(result)} bytes  SHA-256 {TARGET}")
    if path is None:
        print("Verified in memory. No firmware file written.")
        return
    parent = path.parent.resolve(strict=True)
    require(path.suffix.lower() == ".bin" and not parent.is_relative_to(ROOT),
            "select a new .bin path outside the repository")
    with tempfile.NamedTemporaryFile(dir=parent, prefix=".pbx-") as f:
        f.write(result)
        f.flush()
        os.fsync(f.fileno())
        f.seek(0)
        check(f.read(), TARGET, "readback")
        os.link(f.name, parent / path.name)
    print("Saved a verified local BIN. No device access.")
