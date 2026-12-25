"""Compile the application-task extensions. No relocatable or linked objects are checked in."""
import re
import subprocess

from common import PBX, PINS, check, require
from stage import COMPONENTS


def link(work, tree, nds):
    build = work / "link"
    build.mkdir()
    src = PBX / "native"
    comp = tree / "sdk" / COMPONENTS
    scenes = tree / "pbx/features/pbx_scenes"
    flags = PINS["flags"]
    include = ["-I", comp, "-I", scenes, "-I", comp / "platform", "-I", src]

    def tool(name, *arguments):
        return subprocess.check_output([nds / "bin" / ("nds32le-elf-" + name), *arguments],
                                       cwd=build, text=True, timeout=90)

    def verify_elf(elf, count):
        require(not tool("nm", "-u", elf).strip(), "undefined symbol in " + elf)
        table = tool("objdump", "-h", elf)
        require(table.count("ALLOC") == table.count("READONLY, CODE") == count, "unexpected section")

    objects = []
    for name in ("midi", "command", "store", "dialog", "screen", "route", "lcd", "control", "migration"):
        objects.append(name + ".o")
        tool("gcc", *flags, *include, "-c", src / (name + ".c"), "-o", objects[-1])
    tool("ld", "--no-relax", "-T", src / "clock.ld", "-Map=home.map", *objects, "-o", "home.elf")
    verify_elf("home.elf", 5)
    nm = tool("nm", "-n", "-S", "home.elf")
    symbols = {name: int(addr, 16) for addr, name in
               re.findall(r"^([a-f0-9]+) (?:[a-f0-9]+ )?[Tt] (\S+)$", nm, re.M)}
    frames = {}
    for report in build.glob("*.su"):
        for line in report.read_text().splitlines():
            loc, size, kind = line.split("\t")
            name = loc.split(":")[-1]
            require(kind == "static" and name not in frames, "unbounded or ambiguous frame")
            frames[name] = int(size)
    require(frames == PINS["frames"], "NDS32 frame report changed")
    sections = {}
    for name, spec in PINS["clock_sections"].items():
        tool("objcopy", "-O", "binary", "-j", "." + name, "home.elf", name + ".text")
        data = (build / (name + ".text")).read_bytes()
        require(len(data) == spec["bytes"] and int(spec["start"], 16) + len(data) <= int(spec["ceiling"], 16)
                and symbols["__" + name + "_code"] == int(spec["code_end"], 16), "layout " + name)
        sections[name] = check(data, spec["sha256"], name)
    tool("gcc", *flags[:-2], *include, "-c", src / "display.c", "-o", "display.o")
    tool("ld", "-T", src / "layout.ld", "-o", "display.elf", "display.o")
    verify_elf("display.elf", 1)
    tool("objcopy", "-O", "binary", "-j", ".text", "display.elf", "wire.text")
    sections["wire"] = check((build / "wire.text").read_bytes(),
                             "e0ff34b35709d1ab43af677fc57d844d5c08ee1077637631146db54762a51f18",
                             "display adapter")
    require(len(sections["wire"]) == 252, "display adapter placement")
    return sections, symbols
