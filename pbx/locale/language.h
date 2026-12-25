/* PBx-local, volatile preference. The last byte belongs to the UI, not a preset or stock GLOBAL. */
#ifndef PBX_LANGUAGE_H
#define PBX_LANGUAGE_H
#include "panel.h"
#include "ink.h"
#include "labels.h"
#include <stddef.h>

enum { P_LANGUAGE=P_REPAIR, LANGUAGE_ROW=2, DELETE_ROW=3 };
_Static_assert(offsetof(gp50_pbx_ui, language)==159 && sizeof(gp50_pbx_ui)==160, "B UI ABI");
_Static_assert(offsetof(gp50_pbx_ui, level)==156, "keep all three knob levels");
_Static_assert(T_PT==T_EN+2 && T_CLOCK4==T_CLOCK0+4, "indexed labels");
static inline unsigned language_of(const gp50_pbx_ui *u) {
    return u->language < L_COUNT ? u->language : 0;
}
const char *pbx_text(const gp50_pbx_ui *,unsigned);
static inline const uint8_t *label_mask(unsigned ch) {
    if (ch-128u < L_EXTRA) return language_glyphs[ch-128];
    if (ch<32 || ch>126) ch='?';
    return soft_small[ch-32];
}
#endif
