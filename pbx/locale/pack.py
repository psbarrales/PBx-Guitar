"""Offline language compiler for PBx-owned small labels. UTF-8 sources, one cell per glyph."""
import json
from pathlib import Path
import re
import unicodedata

HERE = Path(__file__).resolve().parent
# Original PBx 5x7 glyphs. High bits are the leftmost column. Only new cells are encoded.
GLYPHS = {
    "¿": (4, 0, 4, 8, 16, 17, 14),
    "Á": (2, 4, 14, 17, 31, 17, 17),
    "Ã": (10, 20, 14, 17, 31, 17, 17),
    "Ç": (15, 16, 16, 16, 15, 4, 8),
    "Í": (2, 4, 14, 4, 4, 4, 14),
    "Ó": (2, 4, 14, 17, 17, 17, 14),
    "ê": (4, 10, 0, 14, 31, 16, 14),
    "ñ": (10, 20, 0, 22, 25, 17, 17),
}
LANGUAGES = ("en", "es", "pt")
MAX_CELLS = {
    "EN": 13, "ES": 13, "PT": 13, "OPEN": 12, "NOT_SAVED": 24,
    "DELETE1": 23, "DELETE2": 23, "CLOCK": 23, "LANGUAGE": 23, "RESOURCES": 23,
    "SAVE_TO": 10, "NEW": 7, "ACTIVE": 7, "CURRENT": 8,
    "CLOCK0": 13, "CLOCK1": 13, "CLOCK2": 13, "CLOCK3": 13, "CLOCK4": 13,
    "K2_HOME": 15, "LIVE_BPM": 16, "LOCKED": 12, "UNAVAILABLE": 23,
    "REPLACE": 26, "NO_RETRY": 26, "EDIT": 23, "SETTINGS": 20,
    "SCENE": 13, "CHECK": 13, "BAD": 24, "CONFLICT": 24
}


def compile_labels(out, fonts, labels=None):
    if labels is None:
        labels = json.loads((HERE / "strings.json").read_text(encoding="utf-8"))
    extras = sorted({c for row in labels.values() for s in row for c in s if ord(c) > 126})
    if set(extras) != set(GLYPHS):
        raise ValueError("missing or unused accent glyph")
    ids = {c: 128 + i for i, c in enumerate(extras)}

    def encode(text):
        return bytes(ids.get(ch, ord(ch)) for ch in text) + bytes(1)

    for k, row in labels.items():
        if not re.fullmatch("[A-Z][A-Z_0-9]*", k) or len(row) != 3:
            raise ValueError(k)
        for text in row:
            if not text or text != text.strip() or not text.isprintable() or \
                    unicodedata.normalize("NFC", text) != text or len(text) > MAX_CELLS.get(k, 24):
                raise ValueError(f"unrepresentable {k}: {text!r}")
        if k not in ("ES", "PT") and not row[0].isascii():
            raise ValueError("non-ASCII English baseline")
    strings = [encode(s) for row in labels.values() for s in row]
    pool = bytearray()
    for s in sorted(set(strings), key=lambda b: (-len(b), b)):
        if s not in pool:
            pool.extend(s)
    if len(pool) > 65535 or len(labels) >= 255:
        raise ValueError("offset overflow")
    ids_c = ",\n    ".join("T_" + k for k in labels)
    header = f"""/* Generated in the private temporary directory. */
enum {{
    {ids_c},
    T_COUNT
}};
enum {{ L_EXTRA = {len(extras)}, L_COUNT = 3 }};
extern const uint8_t language_glyphs[L_EXTRA][9];
"""
    (out / "labels.h").write_text(header)
    lines = ["static const char text_pool[] = {"]
    for i in range(0, len(pool), 20):
        lines.append("    " + ",".join("(char)" + str(v) if v > 127 else str(v) for v in pool[i:i+20]) + ",")
    lines += ["};", "static const uint16_t offsets[T_COUNT][L_COUNT] = {"]
    for k, row in labels.items():
        offsets = [pool.index(encode(s)) for s in row]
        lines.append("    [T_" + k + "]={" + ",".join(map(str, offsets)) + "},")
    lines += ["};", "const uint8_t language_glyphs[L_EXTRA][9] = {"]
    for ch in extras:
        grid = fonts.grid(GLYPHS[ch])
        levels = [v for row in fonts.light(grid, thin=True) for v in row]
        packed = sum(v << (2*i) for i, v in enumerate(levels)).to_bytes(9, "little")
        lines.append("    {" + ",".join(map(str, packed)) + "},")
    lines += ["};", ""]
    (out / "labels.inc").write_text("\n".join(lines))
    return dict(labels=len(labels), choices=len(strings), unique=len(set(strings)), raw=sum(map(len, strings)),
                pool=len(pool), offsets=2*len(strings), glyphs=9*len(extras), extras=extras)
