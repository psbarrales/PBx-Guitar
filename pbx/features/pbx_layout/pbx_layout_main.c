/* An independent GPFX record. Zero = ordinary stock layout, no record.
 * Bits 0..9 hide explicitly removed blocks only while they are OFF. GPFX
 * covers the mask with both stock-record and area CRCs. A mask with reserved
 * bits or a short record is opaque: never act on or discard it. */
#include "gp50.h"
void pbx_layout_load(const gp50_ctx *ctx, const uint8_t *p, uint32_t n) {
    (void)ctx;
    gp50_pbx_layout_set(p && n ? p[0] | (n == 2 ? (uint32_t)p[1]<<8 : 0x10000u) : 0u);
}
uint32_t pbx_layout_save(const gp50_ctx *ctx, uint8_t *out, uint32_t cap) {
    (void)ctx;
    uint32_t v = gp50_pbx_layout_get();
    if (!out || cap < 2u || !v) return 0;
    out[0] = (uint8_t)v; out[1] = (uint8_t)(v>>8);
    return v & 0x10000u ? 1u : 2u;
}
