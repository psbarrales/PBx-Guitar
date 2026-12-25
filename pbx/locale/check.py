#!/usr/bin/env python3
"""Check the trilingual PBx UI overlay. Never produce a firmware file."""
import argparse
import copy
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parent / "tools")]
from common import PBX, PINS, ROOT, check, require, sha
import fonts
import link
import pack
import stage


def apply_locale(tree):
    for folder in ("native", "platform"):
        shutil.copytree(PBX / folder, tree / "pbx" / folder)
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull,
               GIT_CEILING_DIRECTORIES=str(tree.parent))
    subprocess.run(["git", "apply", "--whitespace=error-all", HERE / "native.patch"],
                   cwd=tree, env=env, check=True)
    modified = {str(f.relative_to(tree / "pbx")) for folder in ("native", "platform")
                for f in (tree / "pbx" / folder).rglob("*") if f.is_file()
                and f.read_bytes() != (PBX / f.relative_to(tree / "pbx")).read_bytes()}
    require(modified == {"native/clock.ld", "native/control.c", "native/lcd.c",
                         "native/screen.c", "platform/panel.h"}, "overlay scope")
    platform = tree / "sdk" / stage.COMPONENTS / "platform"
    shutil.copyfile(tree / "pbx/platform/panel.h", platform / "panel.h")
    return tree / "pbx/native"


def includes(tree, src, build):
    comp = tree / "sdk" / stage.COMPONENTS
    return ["-I", comp, "-I", tree / "pbx/features/pbx_scenes", "-I", comp / "platform",
            "-I", src, "-I", HERE, "-I", build]


def dictionary(build):
    source = json.loads((HERE / "strings.json").read_bytes())
    for k, val in [("REPLACE", "x"*27), ("SAVE_TO", "x"*11), ("ACTIVE", "x"*8),
                   ("K2_HOME", "A\nB"), ("SCENE", ""), ("EDIT", "café"), ("PT", "a\u0301")]:
        bad = copy.deepcopy(source)
        bad[k][1] = val
        try:
            pack.compile_labels(build, fonts, bad)
        except ValueError:
            pass
        else:
            raise ValueError("unsafe translation accepted " + k)
    report = pack.compile_labels(build, fonts)
    require(report["labels"] == 54 and report["choices"] == 162, "incomplete translations")
    return report


def png(pixels):
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    rgb = bytes(c for (v,) in struct.iter_unpack(">H", pixels)
                for c in ((v >> 11)*255//31, ((v >> 5) & 63)*255//63, (v & 31)*255//31))
    rows = b"".join(b"\0" + rgb[i:i+480] for i in range(0, len(rgb), 480))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 160, 128, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def visual(data, count):
    rows = {}
    for _ in range(count):
        name = data.readline()
        key = name.rstrip(b"\n").decode("ascii")
        require(name.endswith(b"\n") and re.fullmatch("[a-z]+-[0-9]{2}", key)
                and key not in rows, "invalid clip stream")
        rows[key] = data.read(40960)
        require(len(rows[key]) == 40960, "short frame")
    return rows, data


def host(build, tree, cc, screens, sanitize):
    src = tree / "pbx/native"
    scene = tree / "pbx/features/pbx_scenes"
    flags = ["-Wall", "-Wextra", "-Werror", "-std=c11", "-Os", "-DW_HOST",
             "-ffunction-sections", "-fdata-sections", "-I", PBX / "tests",
             "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"]
    if sanitize:
        flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]

    def test(name, native, *args, binary=False):
        exe = build / name
        subprocess.run([cc, *flags, *includes(tree, native, build), *args, "-o", exe],
                       cwd=build, check=True, timeout=120)
        return subprocess.run([exe], cwd=build, check=True, timeout=120,
                              stdout=subprocess.PIPE if binary else None).stdout

    logic = [src / "control.c", scene / "pbx_scenes_main.c", scene / "pbx_scenes_format.c",
             scene / "pbx_scenes_midi.c"]
    test("behavior", src, PBX / "tests/behavior.c", *logic)
    test("navigation", src, HERE / "navigation.c", src / "route.c", src / "command.c", *logic)
    fonts.host_data(build / "masks.c")

    def draw(native, extra):
        return test("compare" if native == src else "reference", native, HERE / "visual.c",
                    native / "lcd.c", native / "screen.c", native / "display.c", build / "masks.c",
                    extra, binary=True)

    base, tail = visual(io.BytesIO(draw(PBX / "native", "-DBASELINE")), 119)
    require(not tail.read(), "unexpected B views")
    data = io.BytesIO(draw(src, HERE / "language.c"))
    frames = {}
    for lang in (*pack.LANGUAGES, "bad"):
        frames[lang], data = visual(data, 125)
    en = frames["en"]
    require(not data.read() and frames.pop("bad") == en, "invalid locale must fall back to English")
    require(all(v.keys() == en.keys() for v in frames.values()), "missing screens")
    require({k for k in base if en[k] != base[k]} ==
            {"settings-00", "settings-01", "settings-02"}, "unexpected English change")
    require(set(en) - set(base) == {"language-00", "language-01", "language-02",
                                   "settings-03", "settings-04", "settings-05"}, "page list")
    for key in ("home-00", "home-01"):
        require(all(f[key] == base[key] for f in frames.values()), "technical Home changed")
    if screens:
        screens.mkdir(mode=0o700, parents=True, exist_ok=False)
        for lang, views in frames.items():
            (screens / lang).mkdir()
            for key, pixels in views.items():
                (screens / lang / (key + ".png")).write_bytes(png(pixels))
    print("PASS 125 views x 3 languages + invalid fallback, 2 clip grids, 116/119 B screens identical")
    return {lang: sha(b"".join(v[k] for k in sorted(v))) for lang, v in frames.items()}


def target(root, build, tree, nds, baseline):
    src = tree / "pbx/native"

    def tool(program, *args):
        return subprocess.check_output([nds / "bin" / ("nds32le-elf-" + program), *args],
                                       cwd=build, text=True, timeout=100)

    modules = ("midi", "command", "store", "dialog", "screen", "route", "lcd", "control",
               "migration", "language")
    for m in modules:
        source = (HERE if m == "language" else src) / (m + ".c")
        tool("gcc", *PINS["flags"], *includes(tree, src, build), "-c", source, "-o", m + ".o")
    tool("ld", "--no-relax", "-T", src / "clock.ld", "-Map=home.map",
         *(m + ".o" for m in modules), "-o", "home.elf")
    require(not tool("nm", "-u", "home.elf").strip(), "unresolved import")
    header = tool("objdump", "-h", "home.elf")
    require(header.count("ALLOC") == header.count("READONLY, CODE") == 6, "extra section or RAM")
    nm = tool("nm", "-S", "-n", "home.elf")
    old = tool("nm", "-S", "-n", root / "link/home.elf")
    pattern = r"^([0-9a-f]+) [0-9a-f]+ T (\S+)$"

    def globals_in(symbols):
        return {name: int(addr, 16) for addr, name in re.findall(pattern, symbols, re.M)}

    before, after = globals_in(old), globals_in(nm)
    require({name for name, a in before.items() if after.get(name) != a} ==
            {"w_transfer", "clock_commit"}, "unexpected callback movement")
    require(after.keys() - before.keys() == {"pbx_text", "language_glyphs"}, "new export")
    absolute = r"^([0-9a-f]+) A (\S+)$"
    require(set(re.findall(absolute, old, re.M)) == set(re.findall(absolute, nm, re.M)),
            "changed addresses or bindings")

    # One static frame per function. Compare every common entry with B.
    usage = {}
    for path in build.glob("*.su"):
        for line in path.read_text().splitlines():
            loc, size, kind = line.split("\t")
            name = loc.split(":")[-1]
            require(kind == "static" and name not in usage, "unbounded or duplicated frame")
            usage[name] = int(size)
    frames = dict(PINS["frames"])
    del frames["clock_draw"]
    frames.update(pbx_text=0, len=0, problem=16, pf_icons=72, pf_notice=16)
    require(usage == frames, "frame signature changed")

    report = {}
    sections = {}
    specs = PINS["clock_sections"]
    for region in (*specs, "locale"):
        name = "." + region
        match = re.search(r"^\s*\d+\s+" + re.escape(name) + r"\s+([0-9a-f]+)\s+([0-9a-f]+)",
                          header, re.M)
        require(match, "missing " + name)
        size, start = (int(x, 16) for x in match.groups())
        bound = specs["saving" if region == "locale" else region]
        limit = int(bound["ceiling"], 16)
        if region != "locale":
            require(start == int(bound["start"], 16), "base address " + name)
        if region == "routes":
            limit = min(limit, 0x19e24e)  # the tighter B linker assertion
        if region == "display":
            limit = int(PINS["typography"]["soft_lower"]["start"], 16)
        require(start+size <= limit, "overflow " + name)
        tool("objcopy", "-O", "binary", "-j", name, "home.elf", region + ".text")
        section = (build / (region + ".text")).read_bytes()
        require(len(section) == size, "size " + name)
        if region in ("midi", "routes"):
            require(section == baseline[region], "unexpected transport or routing change")
        sections[region] = section
        report[region] = dict(start=hex(start), end=hex(start+size), bytes=size,
                              sha256=sha(section))
        if region != "saving":
            report[region]["room"] = limit - start - size
    require(report["saving"]["end"] == report["locale"]["start"], "unexpected alignment gap")
    # The linker merges a few existing identifiers with read-only strings.
    # Check the original command names, title/status tags and record keys.
    for area, old, new, size in [("saving", 0x172a90, 0x172ae4, 36),
                                 ("control", 0x1a9114, 0x1a7f88, 36),
                                 ("control", 0x1a9138, 0x1a7fac, 36)]:
        base = int(report[area]["start"], 16)
        original = baseline[area][old-base:old-base+size]
        require(len(original) == size and sections[area][new-base:new-base+size] == original,
                "relocated identifiers in " + area)
    report["display"]["after_mask"] = (int(specs["display"]["ceiling"], 16)
                                       - int(PINS["typography"]["soft_lower"]["stop"], 16))
    for name, data in fonts.masks().items():
        spec = PINS["typography"][name]
        check(data, spec["sha256"], name)
        start, stop = int(spec["start"], 16), int(spec["stop"], 16)
        require(stop - start == len(data), "mask size")
        for part, raw in sections.items():
            base = int(report[part]["start"], 16)
            if base >= stop or start >= base+len(raw):
                continue
            require(base <= start and stop <= base+len(raw) and not any(raw[start-base:stop-base]),
                    "non-empty glyph reservation " + name)
    # The display adapter is a separate, fixed-size link using the new header.
    tool("gcc", *PINS["flags"][:-2], *includes(tree, src, build), "-c", src / "display.c",
         "-o", "display.o")
    tool("ld", "-T", src / "layout.ld", "-o", "display.elf", "display.o")
    tool("objcopy", "-O", "binary", "-j", ".text", "display.elf", "wire.text")
    require((build / "wire.text").read_bytes() == baseline["wire"], "wire adapter changed")
    report["wire"] = dict(bytes=252, sha256=sha(baseline["wire"]))
    report["frames"] = len(frames)
    report["allocated_extra_ram"] = 0
    for key in ("saving", "locale", "display", "control", "routes", "midi"):
        spec = report[key]
        room = str(spec["room"]) + " free" if "room" in spec else "shared with locale"
        print(key, spec["start"], spec["end"], spec["bytes"], "bytes,", room)
    print("PASS B pins, trilingual NDS32 link, callback addresses, mask holes and static frames")
    return report


def run(cc, nds, screens, sanitize):
    require(__debug__, "do not use python -O")
    stage.source_check()
    if screens:
        require(not screens.exists() and not screens.is_relative_to(ROOT),
                "use a new output directory outside the checkout")
    with tempfile.TemporaryDirectory(prefix="pbx-locales-") as td:
        root = Path(td).resolve()
        require(not root.is_relative_to(ROOT), "use a temporary folder outside the checkout")
        tree, build = root / "tree", root / "build"
        build.mkdir()
        stage.sources(tree)
        if nds:
            baseline, _ = link.link(root, tree, nds)
        apply_locale(tree)
        result = {"dictionary": dictionary(build), "pixels": host(build, tree, cc, screens, sanitize)}
        if nds:
            result["target"] = target(root, build, tree, nds, baseline)
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--nds", type=Path, help="optional prefix containing bin/nds32le-elf-*")
    parser.add_argument("--screens", type=Path, help="new directory outside the source tree")
    parser.add_argument("--sanitize", action="store_true", help="host compiler supports ASan and UBSan")
    args = parser.parse_args()
    result = run(args.cc, args.nds.resolve(strict=True) if args.nds else None,
                 args.screens.resolve() if args.screens else None, args.sanitize)
    expected = json.loads((HERE / "measurements.json").read_bytes())
    for k, v in result.items():
        require(expected[k] == v, "reviewed measurements changed for " + k)
    print("PASS reviewed measurements. Offline UI tests only.")


if __name__ == "__main__":
    main()
