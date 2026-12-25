#!/usr/bin/env python3
"""Rebuild one private GP-50 variant from verified GP-50 1.1.0 and an exact local B."""
import argparse
import os
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parent / "tools")]
import check as tests
import compose_fixed
from common import ROOT, TARGET, TARGET_SIZE, check, require, stock_file


def publish_local(path, result, digest):
    parent = path.parent.resolve(strict=True)
    require(path.suffix.lower() == ".bin" and not parent.is_relative_to(ROOT),
            "use a new .bin outside the checkout")
    with tempfile.NamedTemporaryFile(dir=parent, prefix=".pbx-") as f:
        f.write(result)
        f.flush()
        os.fsync(f.fileno())
        f.seek(0)
        check(f.read(), digest, "output readback")
        os.link(f.name, parent / path.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    tests.options(parser, firmware=True)
    parser.add_argument("stock", type=Path, help="local official GP-50 1.1.0 BIN or ZIP")
    parser.add_argument("--base-b", type=Path, required=True, help="private, exact Z1.1.0B BIN")
    parser.add_argument("--lzo", type=Path, required=True, help="trusted local liblzo2")
    parser.add_argument("--output", type=Path, help="optional new private .bin outside checkout")
    args = parser.parse_args()
    require(__debug__, "do not use python -O")
    stock_file(args.stock)
    require(args.base_b.is_file() and args.base_b.stat().st_size == TARGET_SIZE, "wrong B length")
    with args.base_b.open("rb") as f:
        original = check(f.read(TARGET_SIZE+1), TARGET, "private B")
    base, sections, expected = tests.verified(args)
    result, report = compose_fixed.compose(args.stock, original, base, sections,
                                           args.language, args.lzo)
    require(report == expected, "reviewed image or region identities changed")
    print(report["version"], len(result), "bytes", report["sha256"])
    print("PASS HTFW header and five region CRCs, allowed spans, exact B reconstruction")
    if args.output:
        publish_local(args.output, result, report["sha256"])
        print("Saved a verified local BIN. No device access.")
    else:
        print("Verified in memory. No firmware file written.")


if __name__ == "__main__":
    main()
