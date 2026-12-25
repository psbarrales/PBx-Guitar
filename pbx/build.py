#!/usr/bin/env python3
"""Build only PBx Guitar Z1.1.0B from an authorized GP-50 1.1.0 BIN. No device access."""
import argparse
import os
from pathlib import Path
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent / "tools"))
from common import (PINS, ROOT, TARGET, check, output, regions_match,
                    require, stock_file)
from compose import compose
from link import link
import stage


def generate(args):
    require(__debug__, "Python optimizations disable the glyph layout checks")
    original = stock_file(args.stock)
    print("Official GP-50 1.1.0 input verified.", flush=True)
    stage.source_check()
    sys.path.insert(0, str(ROOT / "sdk/scripts"))
    import firmware_verify as verify
    import htfw_pack as pack
    verify.LZO = pack.LIBRARY = str(args.lzo)

    def decode(data):
        rows, report = verify.decode(data)
        require(report["header_crc_ok"] and report["all_region_crcs_ok"] and report["compressed"],
                "HTFW integrity check")
        return {k: buf for k, _, buf in rows}

    stock = decode(original)
    header, layout = pack.parse_template(original)

    def repack(parts):
        return pack.build(header, [(k, dest, parts[k]) for k, dest in layout])

    require(repack(stock) == original, "stock repack not byte-exact")
    with tempfile.TemporaryDirectory(prefix="pbx-") as temp:
        work = Path(temp).resolve()
        require(not work.is_relative_to(ROOT), "set TMPDIR outside the source checkout")
        tree = work / "project"
        tree.mkdir()
        stage.stage(tree, stock)
        art = stage.artwork(work, args.logo)
        print("Checked SDK and PBx artwork. Running firmware/build_custom.sh.", flush=True)
        image, runtime = stage.build_base(tree, work, args, original, art[0])
        base = decode(image)
        regions_match(base, PINS["base_regions"])
        print("Intermediate link and callback budget verified. Linking NDS32 application.", flush=True)
        sections, symbols = link(work, tree, args.nds)
        final = compose(stock, base, sections, symbols, art[1])
        regions_match(final, PINS["regions"])
        result = check(repack(final), TARGET, "release")
        require(decode(result) == final, "output CRC or region readback mismatch")
        output(args.output, result)


def parse():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock", type=Path)
    parser.add_argument("--nds", type=Path, required=True, help="prefix containing bin/nds32le-elf-*")
    parser.add_argument("--arm", type=Path, required=True, help="directory containing arm-none-eabi-* tools")
    parser.add_argument("--clang", type=Path, required=True, help="Apple Clang executable for the ARM source")
    parser.add_argument("--lzo", type=Path, required=True, help="liblzo2 shared library")
    parser.add_argument("--logo", type=Path, required=True, help="original approved PBx PNG on macOS")
    parser.add_argument("--output", type=Path, help="optional private BIN outside this checkout")
    args = parser.parse_args()
    for key in ("nds", "arm", "clang", "lzo", "stock", "logo"):
        if getattr(args, key):
            setattr(args, key, getattr(args, key).resolve(strict=True))
    if args.output and (args.output.exists() or args.output.is_symlink()):
        parser.error("output already exists")
    return args


if __name__ == "__main__":
    os.umask(0o077)
    generate(parse())
