#!/usr/bin/env python3
"""Run the source checks, synthetic ABI tests and optional NDS32 link. No firmware required."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent / "tools"))
from common import PBX, PINS, ROOT, check, require, stock_file
from fonts import masks
from link import link
import stage


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--nds", type=Path, help="optional NDS32 toolchain prefix")
    args = parser.parse_args()
    require(__debug__, "do not use python -O")
    stage.source_check()
    print("Verified upstream package, 649 SDK files and PBx inputs.", flush=True)
    for name, data in masks().items():
        check(data, PINS["typography"][name]["sha256"], name)
    with tempfile.TemporaryDirectory(prefix="pbx-host-") as tmp:
        root = Path(tmp).resolve()
        require(not root.is_relative_to(ROOT), "use a temporary folder outside the source tree")
        tree = root / "project"
        tree.mkdir()
        sdk = stage.sources(tree)
        comp = sdk / stage.COMPONENTS
        scene = tree / "pbx/features/pbx_scenes"
        exe = root / "test"
        flags = ["-Wall", "-Wextra", "-Werror", "-std=c11", "-Os", "-DW_HOST",
                 "-ffunction-sections", "-fdata-sections",
                 "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"]
        sources = [PBX / "tests/behavior.c", PBX / "native/control.c", scene / "pbx_scenes_main.c",
                   scene / "pbx_scenes_format.c", scene / "pbx_scenes_midi.c"]
        subprocess.run([args.cc, *flags, "-I", comp, "-I", comp / "platform", "-I", scene,
                        *sources, "-o", exe], check=True)
        subprocess.run([exe], check=True)
        bad = root / "wrong.bin"
        bad.write_bytes(bytes(1425393))
        try:
            stock_file(bad)
        except ValueError as err:
            require("SHA-256 mismatch" in str(err), "wrong validation gate")
        else:
            raise AssertionError("bad input accepted")
        print("PASS stock negative control and PBx glyph checks", flush=True)
        if args.nds:
            link(root, tree, args.nds.resolve(strict=True))
            print("PASS six NDS32 sections and 68 static frame sizes")


if __name__ == "__main__":
    main()
