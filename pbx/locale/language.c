#include "language.h"
#include "labels.inc"

/* Read-only constant pool and 16-bit offsets. No allocation or runtime UTF-8 decoder. */
const char *pbx_text(const gp50_pbx_ui *u,unsigned key) {
    if (key >= T_COUNT) return "?";
    return text_pool + offsets[key][language_of(u)];
}
