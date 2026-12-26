"""Build one fixed language from the original PBx B renderers."""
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
}
LANGUAGES = ("en", "es", "pt")
MAX_CELLS = {
    "OPEN": 12, "NOT_SAVED": 24,
    "DELETE1": 23, "DELETE2": 23, "CLOCK": 23, "RESOURCES": 23,
    "SAVE_TO": 10, "NEW": 7, "ACTIVE": 7, "CURRENT": 8,
    "CLOCK0": 10, "CLOCK1": 10, "CLOCK2": 10, "CLOCK3": 10, "CLOCK4": 10,
    "K2_HOME": 15, "LIVE_BPM": 16, "LOCKED": 12, "UNAVAILABLE": 23,
    "REPLACE": 26, "NO_RETRY": 26, "EDIT": 23, "SETTINGS": 20,
    "SCENE": 13, "CHECK": 13, "BAD": 24, "CONFLICT": 24
}


def literal(text, ids):
    return '"' + ''.join('\\%03o' % ids[c] if c in ids else c for c in text) + '"'


def one(source, old, new):
    if source.count(old) != 1:
        raise ValueError("B source changed at " + old[:50])
    return source.replace(old, new)


def read_labels(labels=None):
    if labels is None:
        labels = json.loads((HERE / "strings.json").read_text(encoding="utf-8"))
    if len(labels) != 50 or labels["CURRENT"][0] != labels["ACTIVE"][0]:
        raise ValueError("dictionary schema")
    for key, row in labels.items():
        if not re.fullmatch("[A-Z][A-Z_0-9]*", key) or len(row) != 3 or not row[0].isascii():
            raise ValueError(key)
        for text in row:
            if (not text or text != text.strip() or len(text) > MAX_CELLS.get(key, 24)
                    or unicodedata.normalize("NFC", text) != text
                    or any(c not in GLYPHS and not re.fullmatch(r"[A-Z0-9 ?/]", c) for c in text)):
                raise ValueError("invalid or overlong label " + key)
    if len(set(row[0] for row in labels.values())) != len(labels) - 1:
        raise ValueError("ambiguous English key")
    if {c for row in labels.values() for label in row for c in label if ord(c) > 126} != set(GLYPHS):
        raise ValueError("accent coverage")
    return labels


def accent_header(extras, fonts):
    rows = []
    for ch in extras:
        grid = fonts.grid(GLYPHS[ch])
        values = [v for row in fonts.light(grid, thin=True) for v in row]
        mask = sum(v << (2*i) for i, v in enumerate(values)).to_bytes(9, "little")
        rows.append("    {" + ",".join(map(str, mask)) + "},")
    return """/* Generated for the selected language only. */
#define PBX_ACCENTS %d
#ifdef PBX_DEFINE_MASKS
const uint8_t pbx_accents[PBX_ACCENTS][9] = {
%s
};
#else
extern const uint8_t pbx_accents[PBX_ACCENTS][9];
#endif
static inline __attribute__((always_inline)) const uint8_t *fixed_mask(unsigned ch) {
    if (ch - 128u < PBX_ACCENTS) return pbx_accents[ch - 128];
    if (ch < 32 || ch > 126) ch = '?';
    return soft_small[ch - 32];
}
""" % (len(extras), "\n".join(rows))


def localize(native, lang, fonts):
    """Prepare a private copy of B. No locale selector or preference in the target."""
    col = LANGUAGES.index(lang)
    labels = read_labels()
    extras = sorted({c for row in labels.values() for c in row[col] if ord(c) > 126})
    ids = {ch: 128 + j for j, ch in enumerate(extras)}
    english = {row[0]: key for key, row in labels.items() if key != "CURRENT"}
    used = set()

    def label(key):
        used.add(key)
        return literal(labels[key][col], ids)

    # Only exact literals from these two PBx-owned renderers are eligible.
    # "ACTIVE" agrees with the scene or the clock mode, depending on the use.
    def translate(s):
        def replace(m):
            key = english.get(m[1])
            if not key:
                return m[0]
            if key == "ACTIVE" and s[:m.start()].endswith("clock_active[] B_LABEL="):
                key = "CURRENT"
            return label(key)
        return re.sub(r'"([^"\n]*)"', replace, s)

    lcd, save = native / "lcd.c", native / "screen.c"
    left, right = lcd.read_text(), save.read_text()
    a, b = translate(left), translate(right)
    if used != set(labels):
        raise ValueError(f"missing B labels {set(labels) - used}")
    if not col:
        if (a, b) != (left, right):
            raise ValueError("English must use the B sources unmodified")
    else:
        (native / "accents.h").write_text(accent_header(extras, fonts))
        a = one(a, '#include "ink.h"', '#include "ink.h"\n#define PBX_DEFINE_MASKS\n#include "accents.h"')
        a = one(a, "    if (ch<32 || ch>126) ch='?';",
                "    unsigned original=ch;\n    if (ch<32 || ch>126) ch='?';")
        a = one(a, "else table=soft_small[id];", "else table=fixed_mask(original);")
        b = one(b, '#include "ink.h"', '#include "ink.h"\n#include "accents.h"')
        b = one(b, "        if(ch<32 || ch>126)ch='?';",
                "        const uint8_t *cell=fixed_mask(ch);")
        b = one(b, "soft_row(soft_small[ch-32],", "soft_row(cell,")
        b = one(b, "say(c,127,y+5,", "say(c,%d,y+5," % (145-6*len(labels["NEW"][col])))
        lcd.write_text(a)
        save.write_text(b)
    # Existing masks are overlaid in the gaps after linking. Make those
    # bounds explicit. Keep control.c, route.c and the 160-byte UI intact.
    script = native / "clock.ld"
    text = script.read_text()
    for stop, mask in (("0x172642", "0x17257c"), ("0x1a5554", "0x1a51fc"),
                       ("0x1a6bde", "0x1a63f0")):
        marker = "        . = " + stop
        base = "0x1718dc" if stop == "0x172642" else "0x1a4c44"
        text = one(text, marker, "        . = " + mask + " - " + base + ";\n" + marker)
    if col:
        text = one(text, "        lcd.o(.text.pf_*)", """        lcd.o(.text.pf_*)
        lcd.o(.rodata.messages.* .rodata.id.* .rodata.names.* .rodata.pbx_accents)""")
    text = one(text, "SIZEOF(.display)<=0x1a77d4", "SIZEOF(.display)<=0x1a6fe0")
    route=native/"route.c"
    route.write_text(route.read_text()+'\n#include "scene_nav.h"\n')
    lcd.write_text(one(lcd.read_text(),
        'if (c->b > 33 && c->t < 104) { pf_chain(c,u); stomp_badges(c,u); }',
        'if (c->t < 104) { if(c->b > 33) pf_chain(c,u); stomp_badges(c,u); }'))
    text = one(text, "SECTIONS {", '''nav_snapshot = 0x170de;
nav_previous = 0x27ea2;
nav_next = 0x27e76;
nav_stomp = 0x47452;
nav_set = 0x474ae;
nav_tiles = 0x21d2e;
nav_labels = 0x21680;
nav_leds = 0x47526;
nav_lamp = 0x484f6;
SECTIONS {''')
    text = one(text, "        __saving_code = .;", '''        route.o(.text.nav_*)
        control.o(.text.stomp_yellow*)
        __saving_code = .;''')
    script.write_text(text)
    return dict(language=lang, labels=len(labels), glyphs=extras, mask_bytes=9*len(extras))
