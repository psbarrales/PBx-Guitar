"""Reconstruct B from a checked Peppercorn link, original tables and generated bitmap masks."""
import struct

import fonts
import stocktype
from common import CARD, PINS, check, regions_match, require


def branch(site, target, *, link=False):
    # NDS32 instructions are big endian. The branch displacement counts halfwords.
    delta = (target - site) // 2
    require(not (target | site) & 1 and -(1 << 23) <= delta < (1 << 23), "invalid NDS32 branch")
    return (((0x49 if link else 0x48) << 24) | (delta & 0xffffff)).to_bytes(4, "big")


def mov_a0(register):
    require(0 <= register < 32, "bad register")
    return ((1 << 15) | register).to_bytes(2, "big")


def le(value):
    return struct.pack("<I", value)


def cc_table(stock):
    table = list(struct.iter_unpack("<II", stock["b"][0x11da30:0x11dc30]))
    require(len({k for k, _ in table}) == 64, "global dispatch table")
    require({k for k, v in table if v == 0x16920} == {(cc << 16) | 0xb010 for cc in range(48, 58)},
            "unexpected CC family")
    return table


def compose(stock, base, sections, symbols, card):
    regions_match(base, PINS["base_regions"])
    check(card, CARD, "PBx card")
    require(len(card) == 140 * 84 * 2, "card geometry")
    b, e = bytearray(base["b"]), bytearray(base["e"])
    require(len(b) + 0x10000 == 0x1717e0, "unexpected application tail")
    b += sections["wire"]
    require(len(b) + 0x10000 == 0x1718dc, "wire size")
    b += sections["saving"]

    def locate(address, count):
        buf, pos = (e, address - 0x190000) if address >= 0x190000 else (b, address - 0x10000)
        require(0 <= pos <= len(buf) - count, "write outside region")
        return buf, pos

    def put(address, data):
        buf, pos = locate(address, len(data))
        buf[pos:pos + len(data)] = data

    def word(address):
        buf, pos = locate(address, 4)
        return struct.unpack_from("<I", buf, pos)[0]

    def call(address, fn):
        return branch(address, symbols[fn] if isinstance(fn, str) else fn, link=True)

    for key, spec in PINS["clock_sections"].items():
        data = check(sections[key], spec["sha256"], key)
        start, ceiling = (int(spec[k], 16) for k in ("start", "ceiling"))
        require(start + len(data) <= ceiling, "section overflow")
        if key != "saving":
            put(start, data.ljust(ceiling - start, b"\xff"))

    # Retire the early development GLOBAL tile and its input adapters.
    for address in (0x1f23c, 0x1f60e, 0x1f812):
        put(address, stock["b"][address-0x10000:address-0x10000+4])
    put(0x19e254, bytes([255]) * (0x19e45a - 0x19e254))
    for address, target in ((0x19e344, 0x1f0e4), (0x19e364, 0x1e2bc), (0x19e38c, 0x1f1ba),
                            (0x19e3ae, 0x1d8b4), (0x19e3ce, 0x16920), (0x16cb0a, 0x16cc08),
                            (0x1a93a8, symbols["z_title"])):
        put(address, branch(address, target))
    for address, reg, fn in ((0x19e24e, 10, "z_title_owner"), (0x19e254, 9, "y_strip_owner")):
        put(address, mov_a0(reg) + branch(address + 2, symbols[fn]))

    for start, stop, code in (
        (0x19e916, 0x19e93e, call(0x19e916, "y_screen") + branch(0x19e91a, 0x19e93e)),
        (0x19e9c0, 0x19e9e0, branch(0x19e9c0, 0x19e9e0)),
        (0x19e9e2, 0x19e9fa, b""), (0x19eb10, 0x19eb2a, b""),
    ):
        put(start, code + mov_a0(0) * ((stop - start - len(code)) // 2))

    # SAVE and Home callbacks. Keep the editor's dispatch table as supplied by Peppercorn.
    for address, fn in ((0x22afc, 0x171848), (0x23afe, "w_register"), (0x23734, "w_submit"),
                        (0x2373c, "w_done"), (0x170b7a, "w_request"), (0x19ee0c, 0x1717e0),
                        (0x19ee1a, "y_transfer"), (0x16cf76, 0x19e254), (0x1b1202, "z_load"),
                        (0x16ca0c, 0x19e24e)):
        put(address, call(address, fn))
    handlers = {3: "w_turn", 0x103: "w_k1", 0x203: "w_k2", 0x303: "w_k3",
                0x30302: "w_exit", 0x30502: "w_save", 0x30002: "w_home", 0x30102: "w_home"}
    for i in range(22):
        address = 0xd630c + 8 * i
        key = word(address)
        if key in handlers:
            put(address + 4, le(symbols[handlers.pop(key)]))
        elif key in (0x60502, 0x30202, 0x60202):
            put(address + 4, le(0x236e4))
    require(not handlers, "incomplete SAVE dispatch")
    for i in (0, 1, 2, 3, 4, 6, 7):
        site = word(0x1b63cc + i * 8 + 4) + (14 if i else 12)
        put(site, call(site, "y_home"))

    # Restore all original CC handlers, leaving the additional CC104 entry intact.
    for i, (key, fn) in enumerate(cc_table(stock)):
        address = 0x19ee3c + i * 8
        require(word(address) == key, "CC key order")
        put(address + 4, le(fn))

    # The two logo representations are from PBx's original artwork.
    require(e[0x19960:0x1996c+len(card)] == bytes([255]) * (12 + len(card)), "boot slot not free")
    put(0x1a9960, struct.pack("<III", 4 | (140 << 10) | (84 << 21), len(card), 0x1a996c) + card)
    put(0x140f34, b"Z1.1.0B\0")
    for name, mask in fonts.masks().items():
        spec = PINS["typography"][name]
        check(mask, spec["sha256"], name)
        address = int(spec["start"], 16)
        buf, pos = locate(address, len(mask))
        require(buf[pos:pos + len(mask)] == bytes([255 if name == "soft_lower" else 0]) * len(mask),
                "glyph placement " + name)
        put(address, mask)
    # Smooth only locally supplied LVGL glyphs. Neither the input nor the new pixel planes ship.
    result, objects, _ = stocktype.apply(bytes(b))
    require(len(objects) == 11, "stock font count")
    return dict(base, b=result, e=bytes(e))
