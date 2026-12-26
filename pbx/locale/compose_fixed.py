"""Compose only the reviewed application spans over a byte-exact private B."""
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from common import PINS, ROOT, TARGET, TARGET_SIZE, check, regions_match, require, sha, stock_file
import fonts

VERSIONS = {"en": "P1.1.0E", "es": "P1.1.0S", "pt": "P1.1.0P"}
VERSION_OFFSET = 0x140f34 - 0x10000
LAYOUT = [("c", 0x200000), ("g", 0x240000), ("f", 0x280000), ("b", 0), ("e", 0x190000)]


def checked_layout(sections):
    """Fill the reserved PBx masks only after validating each linker hole."""
    result = {}
    for k in ("saving", "control", "display"):
        spec = PINS["clock_sections"][k]
        start = int(spec["start"], 16)
        table = bytearray(sections[k])
        require(table and start+len(table) <= int(spec["ceiling"], 16), k + " range")
        for name, mask in fonts.masks().items():
            cell = PINS["typography"][name]
            offset = int(cell["start"], 16) - start
            check(mask, cell["sha256"], name)
            if 0 <= offset < len(table):
                require(offset+len(mask) <= len(table) and not any(table[offset:offset+len(mask)]),
                        "overlap " + name)
                table[offset:offset+len(mask)] = mask
        result[k] = bytes(table)
    return result


def compose(stock_path, b_image, baseline, sections, language, lzo):
    sys.path.insert(0, str(ROOT / "sdk/scripts"))
    import firmware_verify as verify
    import htfw_pack as pack
    verify.LZO = pack.LIBRARY = str(lzo.resolve(strict=True))
    official = stock_file(stock_path)
    header, layout = pack.parse_template(official)
    require(layout == LAYOUT, "stock map")
    require(len(b_image) == TARGET_SIZE, "B size")
    check(b_image, TARGET, "retained B")
    version = VERSIONS[language]
    require(re.fullmatch(r"[A-Za-z0-9]1\.1\.0[A-Za-z0-9]", version) and len(version) == 7,
            "version slot")

    def decode(data):
        rows, report = verify.decode(data)
        require(report["file_size_ok"] and report["header_crc_ok"]
                and report["all_region_crcs_ok"] and report["compressed"],
                "invalid HTFW checksums or compression")
        require([(k, a) for k, a, _ in rows] == layout, "destinations")
        return {k: v for k, _, v in rows}

    def encode(parts):
        return pack.build(header, [(k, a, parts[k]) for k, a in layout])

    require(encode(decode(official)) == official, "stock round trip")
    original = decode(b_image)
    regions_match(original, PINS["regions"])
    require(encode(original) == b_image, "B round trip")
    for k in ("midi", "routes", "wire"):
        require(baseline[k] == sections[k], k)
    old, new = checked_layout(baseline), checked_layout(sections)
    for k, spec in PINS["clock_sections"].items():
        check(baseline[k], spec["sha256"], "B " + k)
    start = int(PINS["clock_sections"]["saving"]["start"], 16) - 0x10000
    require(original["b"][start:] == old["saving"], "B tail identity")
    require(original["b"][VERSION_OFFSET:VERSION_OFFSET+8] == b"Z1.1.0B\0", "B label")
    require(len(new["display"]) + 0x1a4c44 <= 0x1a6fe0, "lower mask")
    for name, m in PINS["typography"].items():
        a = int(m["start"], 16)
        k, i = ("b", a-0x10000) if a < 0x190000 else ("e", a-0x190000)
        check(original[k][i:i+m["size"]], m["sha256"], name)

    old["dispatch"] = {40:0x1b153a,44:0x1b1464,48:0x1b1246,56:0x1b1324}
    new["dispatch"] = sections["dispatch"]
    require(new["dispatch"].keys()==old["dispatch"].keys() and
            all(0x1718dc <= a < 0x1718dc+len(new["saving"]) and not a%2
                for a in new["dispatch"].values()), "scene callbacks")

    old["nav"], new["nav"] = 0x19e5d2, sections["nav"]
    require(0x1718dc <= new["nav"] < 0x1718dc+len(new["saving"]) and
            not new["nav"]%2, "Home callback")

    def change(inputs, left, right, before, after):
        b, e = bytearray(inputs["b"]), bytearray(inputs["e"])
        require(bytes(b[start:]) == left["saving"] and b[VERSION_OFFSET:VERSION_OFFSET+8] == before,
                "unexpected tail or version")
        b[start:] = right["saving"]
        b[VERSION_OFFSET:VERSION_OFFSET+8] = after
        for k in ("display", "control"):
            i = int(PINS["clock_sections"][k]["start"], 16)-0x190000
            n = max(len(left[k]), len(right[k]))
            require(bytes(e[i:i+n]) == left[k].ljust(n, b"\xff"), "occupied " + k)
            e[i:i+n] = right[k].ljust(n, b"\xff")
        # pfw_take identifies the feature by its event function address.
        # Keep the original register, instructions, lookup and owner gate.
        def identity(address):
            return ((0x46300000 | (address >> 12)).to_bytes(4, "big") +
                    (0x58318000 | (address & 4095)).to_bytes(4, "big"))
        i = 0x19e040 - 0x190000
        require(e[i:i+8]==identity(left["dispatch"][48]), "scene identity")
        e[i:i+8] = identity(right["dispatch"][48])
        from compose import branch
        for addr in (0x1b60e8,0x1b6296,0x1b634a,0x1b636e,0x1b60c4):
            i = addr - 0x190000
            require(e[i:i+4]==branch(addr,left["nav"],link=True), "Home shim")
            e[i:i+4]=branch(addr,right["nav"],link=True)
        for off, target in left["dispatch"].items():
            i = 0x1b5464 + off - 0x190000
            require(e[i:i+4]==target.to_bytes(4, "little"), "unexpected PBx feature pointer")
            e[i:i+4] = right["dispatch"][off].to_bytes(4, "little")
        return dict(inputs, b=bytes(b), e=bytes(e))

    next_label = version.encode("ascii") + b"\0"
    require([i for i, (a, b) in enumerate(zip(b"Z1.1.0B\0", next_label)) if a != b] == [0, 6],
            "only the prefix and language suffix may change")
    candidate = change(original, old, new, b"Z1.1.0B\0", next_label)
    result = encode(candidate)
    read = decode(result)
    require(read == candidate and encode(read) == result, "candidate round trip")
    require(all(read[k] == original[k] for k in "cgf"), "DSP delta")
    require(read["b"][VERSION_OFFSET:VERSION_OFFSET+8] == next_label, "version readback")
    reverse = change(read, new, old, next_label, b"Z1.1.0B\0")
    require(reverse == original and encode(reverse) == b_image, "reverse composition")
    regions = {k: [len(v), sha(v)] for k, v in read.items()}
    delta = {k: sum(x != y for x, y in zip(original[k], v)) + abs(len(v) - len(original[k]))
             for k, v in read.items()}
    require(delta["b"] > 2 and delta["e"] > 0, "missing live UI sections")
    report = dict(bytes=len(result), sha256=sha(result), version=version, regions=regions,
                  differences=delta, reverse=sha(b_image))
    return result, report
