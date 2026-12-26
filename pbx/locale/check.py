#!/usr/bin/env python3
"""Check one monolingual PBx build without producing a firmware file."""
import argparse
import copy
import io
import json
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


def compile_text(tree, language):
    src = tree / "pbx/native"
    shutil.copytree(PBX / "native", src)
    source = pack.read_labels()
    for k, val in [("REPLACE", "X"*27), ("SAVE_TO", "X"*11), ("ACTIVE", "X"*8),
                   ("K2_HOME", "A\nB"), ("SCENE", ""), ("EDIT", "CAFÉ"), ("NEW", "A\u0301")]:
        bad = copy.deepcopy(source)
        bad[k][1] = val
        try:
            pack.read_labels(bad)
        except ValueError:
            pass
        else:
            raise ValueError("unsafe translation accepted " + k)
    subprocess.run(["git", "apply", "--whitespace=error-all", HERE / "live.patch"],
                   cwd=src, check=True)
    subprocess.run(["git", "apply", "--whitespace=error-all", HERE / "dly/engine.patch"],
                   cwd=src, check=True)
    for name in ("delay.c", "delay.h"):
        shutil.copy(HERE / "dly" / name, src / name)
    report = pack.localize(src, language, fonts)
    modified = {f.relative_to(src).as_posix() for f in src.rglob("*") if f.is_file()
                and (not (PBX / "native" / f.relative_to(src)).exists()
                     or f.read_bytes() != (PBX / "native" / f.relative_to(src)).read_bytes())}
    allowed = {"clock.ld", "control.c", "route.c", "lcd.c", "command.c", "migration.c", "store.c", "delay.c", "delay.h", "flow.h", "screen.c", "dialog.c"}
    if language != "en":
        allowed.update(["lcd.c", "screen.c", "accents.h"])
    require(modified == allowed, "unexpected source difference")
    return report


def includes(tree, src, build):
    comp = tree / "sdk" / stage.COMPONENTS
    return ["-I", comp, "-I", tree / "pbx/features/pbx_scenes", "-I", comp / "platform",
            "-I", src, "-I", HERE, "-I", ROOT / "sdk/sdk/footswitch_ab", "-I", build]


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
    return rows


def host(build, tree, cc, screens, sanitize, language):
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
    # Retain B's direct preview tests on B, then exercise the new dispatcher end to end.
    print("B baseline regression", flush=True)
    test("behavior", PBX / "native", PBX / "tests/behavior.c", PBX / "native/control.c", *logic[1:])
    print("Live K1 candidate", flush=True)
    from dly.lab import exercise
    exercise(build, tree, src, test, HERE)
    fonts.host_data(build / "masks.c")

    def draw(native):
        raw = test("compare" if native == src else "reference", native, HERE / "visual.c",
                   native / "lcd.c", native / "screen.c", native / "display.c", build / "masks.c",
                   binary=True)
        data = io.BytesIO(raw)
        tones = [visual(data, 136 if native == src else 132) for _ in range(4)]
        require(not data.read(), "unexpected view")
        return raw, tones

    reference, base = draw(PBX / "native")
    data, frames = draw(src)
    if language == "en":
        for a,b in zip(base,frames):
            changed = {k for k in a if a[k]!=b[k] and not k.startswith(("badge-","nav-"))}
            require(changed == {"notice-15","locked-02","refused-02","uncertain-02"},
                    "unexpected English change " + repr(changed))
    for tone, (a, b) in enumerate(zip(base, frames)):
        require(set(b)-set(a)=={f"filter-{i:02d}" for i in range(4)} and a.keys()<=b.keys() and not any(k.startswith("language-") for k in b), "view list")
        require(all(a[k] == b[k] for k in ("home-00", "home-01")), "technical Home changed")
        if language != "en":
            require(all(a[k] != b[k] for k in ("menu-00", "settings-03", "clock-06", "replace-02")),
                    "missing translation")
        for active in range(3):
            key = f"nav-{active:02d}"
            oracle = bytearray(a[key])
            for i in range(3):
                rgb = 0xffd56b if active == i else 0x89a4bd
                wire = (rgb>>8)&0xf800 | (rgb>>5)&0x7e0 | (rgb>>3)&31
                for y in range(7):
                    margin = int(y in (0,6))
                    for x in range(margin,6-margin):
                        struct.pack_into(">H",oracle,2*((4+y)*160+44+i*8+x),wire)
            require(oracle==b[key], "Scene Nav icon or adjacent pixels")
        # Physical coordinates are independent of clipping. Only pixels in
        # expected corner rectangles can change, including the bottom row.
        for idx, marks in enumerate([[(0,2)], [(0,2),(8,1)], [(0,3),(8,1)],
                                     [(i,3) for i in range(10)]]):
            oracle = bytearray(b["home-00"])
            for tile, flags in marks:
                x = [4,37,69,102,134][tile if tile<5 else 9-tile] + 14
                y = 38 if tile<5 else 68
                for switch, rows in [(1, [2,6,2,2,7]), (2, [7,1,7,4,7])]:
                    if not flags & switch:
                        continue
                    left = x - (9 if flags==3 and switch==1 else 0)
                    for j in range(9):
                        for i in range(9):
                            mark = 2<=j<=6 and 3<=i<=5 and (rows[j-2] & (1<<(5-i)))
                            ink = i in (0,8) or j in (0,8) or mark
                            colour = 0x07090b if ink else (0x55e2ff if switch==1 else 0xffd56b)
                            v = (colour>>8)&0xf800 | (colour>>5)&0x7e0 | (colour>>3)&31
                            struct.pack_into(">H",oracle,2*((y+j)*160+left+i),v)
            require(oracle==b[f"badge-{idx:02d}"], "incorrect Stomp badge or adjacent pixel")
        if screens:
            folder = screens / str(tone)
            folder.mkdir(mode=0o700, parents=True, exist_ok=False)
            for key, pixels in b.items():
                (folder / (key + ".png")).write_bytes(png(pixels))
    print("PASS 136 views x 4 palettes, two clip grids, Home preserved")
    return dict(views=544, rgb565_stream=sha(data), reference=sha(reference))


def target(root, build, tree, nds, baseline, language):
    src = tree / "pbx/native"

    def tool(program, *args):
        return subprocess.check_output([nds / "bin" / ("nds32le-elf-" + program), *args],
                                       cwd=build, text=True, timeout=100)

    modules = ("midi", "command", "store", "dialog", "screen", "route", "lcd", "control",
               "migration", "delay")
    for m in modules:
        source = src / (m + ".c")
        tool("gcc", *PINS["flags"], *includes(tree, src, build), "-c", source, "-o", m + ".o")
    tool("ld", "--no-relax", "-T", src / "clock.ld", "-Map=home.map",
         *(m + ".o" for m in modules), "-o", "home.elf")
    require(not tool("nm", "-u", "home.elf").strip(), "unresolved import")
    header = tool("objdump", "-h", "home.elf")
    require(header.count("ALLOC") == header.count("READONLY, CODE") == 5, "extra section or RAM")
    nm = tool("nm", "-S", "-n", "home.elf")
    old = tool("nm", "-S", "-n", root / "link/home.elf")
    pattern = r"^([0-9a-f]+) [0-9a-f]+ T (\S+)$"

    def globals_in(symbols):
        return {name: int(addr, 16) for addr, name in re.findall(pattern, symbols, re.M)}

    before, after = globals_in(old), globals_in(nm)
    private = {'w_apply': 1514786, 'z_cache': 0x172e3a, 'z_abort': 1740634, 'z_commit': 1740682, 'z_matches': 0x1a8fb6}
    require(all(after.get(k) == private.get(k, v) for k, v in before.items()), "unexpected callback movement")
    expected = set() if language == "en" else {"pbx_accents"}
    require(after.keys() - before.keys() == expected | set(['nav_home','dl_incompatible','dl_action', 'dl_change', 'dl_decode', 'dl_encode', 'dl_event', 'dl_get', 'dl_parameter', 'dl_post', 'dl_recall', 'dl_save', 'dl_seed', 'dl_set', 'dl_stage', 'dl_verify']), "unexpected export")
    absolute = r"^([0-9a-f]+) A (\S+)$"
    require(set(re.findall(absolute, old, re.M)) | set([('001b1c16','gp50_param_range'), ('001b1bee','gp50_param_get'), ('0004722a','dl_reload_slot'), ('000170de', 'nav_snapshot'), ('00027ea2', 'nav_previous'), ('00027e76', 'nav_next'), ('00047452', 'nav_stomp'), ('000474ae', 'nav_set'), ('00021d2e', 'nav_tiles'), ('00021680', 'nav_labels'), ('00047526', 'nav_leds'), ('000484f6', 'nav_lamp')]) | set([('001b1246', 'pbx_scenes_event'), ('001b1464', 'pbx_scenes_set'), ('001b153a', 'pbx_scenes_get'), ('001b1a98', 'gp50_block_set_enabled'), ('001b1afe', 'gp50_block_select'), ('001b1c5e', 'gp50_param_set')]) == set(re.findall(absolute, nm, re.M)),
            "changed addresses or bindings")

    # One static frame per function. Compare every common entry with B.
    usage = {}
    for path in build.glob("*.su"):
        for line in path.read_text().splitlines():
            loc, size, kind = line.split("\t")
            name = loc.split(":")[-1]
            require(kind == "static" and name not in usage, "unbounded or duplicated frame")
            usage[name] = int(size)
    frames = dict(PINS["frames"], stomp_badges=72, stomp_yellow=24, nav_mode=0, nav_cycle=24, nav_input=48, nav_home=24, stomp_snapshot=64)
    frames.pop("w_request")  # zero-frame assembly dispatcher
    frames.update({'typed': 0, 'same': 0, 'valid': 0, 'automatic': 32, 'slot_three': 24, 'trail_range': 32, 'division': 32, 'different': 32, 'remember': 32, 'dl_incompatible': 24, 'w_transfer': 112, 'guard_reason': 32, 'decline.isra': 0, 'set_ok': 40, 'identity': 32, 'id_ok': 0, 'observe': 40, 'stable': 24, 'preview': 32, 'prepare': 48, 'swap': 64, 'conclude': 48, 'change_to': 32, 'fetch': 16, 'dl_encode': 64, 'dl_decode': 72, 'dl_post': 32, 'dl_seed': 32, 'dl_verify': 32, 'dl_event': 32, 'dl_save': 32, 'dl_set': 24, 'dl_get': 24, 'dl_change': 96, 'core_ok': 32, 'shared': 56, 'dl_stage': 40, 'dl_recall': 32, 'dl_action': 32})
    dis = tool("objdump","-d","home.elf")
    for func, ops in {"w_request": ["beqz","beqc","lbi","bnec","j","j","j"],
                      "dl_parameter": ["fmtsr","fui2s","j"]}.items():
        asm = dis.split("<"+func+">:\n")[1].split("\n\n")[0]
        require([l.split("\t")[2] for l in asm.splitlines()]==ops, func)
    require(usage == frames, "frame signature changed")

    report = {}
    sections = {}
    specs = PINS["clock_sections"]
    for region in specs:
        name = "." + region
        match = re.search(r"^\s*\d+\s+" + re.escape(name) + r"\s+([0-9a-f]+)\s+([0-9a-f]+)",
                          header, re.M)
        require(match, "missing " + name)
        size, start = (int(x, 16) for x in match.groups())
        bound = specs[region]
        limit = int(bound["ceiling"], 16)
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
            require(section == baseline[region], "unexpected section difference in " + region)
        sections[region] = section
        report[region] = dict(start=hex(start), end=hex(start+size), bytes=size,
                              sha256=sha(section))
        report[region]["room"] = limit - start - size
    payload = b"".join(sections.values())
    for token in (b"LANGUAGE", b"IDIOMA", b"SESSION ONLY", b"SOLO SESION", b"APENAS SESS"):
        require(token not in payload, "unexpected language UI")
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
    # The display adapter is a separate, fixed-size link using B's original ABI.
    tool("gcc", *PINS["flags"][:-2], *includes(tree, src, build), "-c", src / "display.c",
         "-o", "display.o")
    tool("ld", "-T", src / "layout.ld", "-o", "display.elf", "display.o")
    tool("objcopy", "-O", "binary", "-j", ".text", "display.elf", "wire.text")
    require((build / "wire.text").read_bytes() == baseline["wire"], "wire adapter changed")
    report["wire"] = dict(bytes=252, sha256=sha(baseline["wire"]))
    report["frames"] = len(frames)
    report["allocated_extra_ram"] = 0
    sections["wire"] = baseline["wire"]
    for key in specs:
        spec = report[key]
        print(key, spec["start"], spec["end"], spec["bytes"], "bytes,", spec["room"], "free")
    print("PASS B pins, monolingual NDS32 link, callback addresses, mask holes and static frames")
    sections["dispatch"] = {i:after["dl_"+name] for i,name in
                            [(40,"get"), (44,"set"), (48,"event"), (56,"save")]}
    report["dispatch"] = {str(k):v for k,v in sections["dispatch"].items()}
    sections["nav"] = report["nav"] = after["nav_home"]
    return report, sections


def run(language, cc, nds, screens, sanitize):
    require(language in pack.LANGUAGES and __debug__, "invalid language or python -O")
    stage.source_check()
    if screens:
        require(not screens.exists() and not screens.is_relative_to(ROOT),
                "use a new output directory outside the checkout")
    with tempfile.TemporaryDirectory(prefix="pbx-fixed-") as td:
        root = Path(td).resolve()
        require(not root.is_relative_to(ROOT), "use a temporary folder outside the checkout")
        tree, build = root / "tree", root / "build"
        build.mkdir()
        stage.sources(tree)
        baseline, sections = None, None
        if nds:
            baseline, _ = link.link(root, tree, nds)
        result = {"dictionary": compile_text(tree, language),
                  "pixels": host(build, tree, cc, screens, sanitize, language)}
        if nds:
            result["target"], sections = target(root, build, tree, nds, baseline, language)
        return result, baseline, sections


def options(parser, firmware=False):
    parser.add_argument("--language", type=str.lower, choices=pack.LANGUAGES, required=True)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--nds", type=Path, required=firmware, help="prefix with bin/nds32le-elf-*")
    parser.add_argument("--screens", type=Path, help="new directory outside the source tree")
    parser.add_argument("--sanitize", action="store_true", help="enable host ASan and UBSan")


def verified(args):
    result, base, sections = run(args.language, args.cc, args.nds.resolve(strict=True) if args.nds else None,
                                 args.screens.resolve() if args.screens else None, args.sanitize)
    expected = json.loads((HERE / "measurements.json").read_bytes())[args.language]
    for k, v in result.items():
        require(expected[k] == v, "reviewed measurements changed for " + k)
    print("PASS reviewed measurements")
    return base, sections, expected["image"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    options(parser)
    verified(parser.parse_args())
