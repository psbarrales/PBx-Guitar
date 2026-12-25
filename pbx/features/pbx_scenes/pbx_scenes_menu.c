#include "pbx_scenes.h"
static const char *pbx_slot_name(uint32_t slot) {
    return slot == 0 ? "BASE" : slot == 1 ? "SC1" : slot == 2 ? "SC2" : "--";
}
static uint32_t pbx_text(char *out, uint32_t cap, const char *prefix, const char *text) {
    if (!out || !cap) return 0;
    uint32_t n = 0;
    while (*prefix && n + 1 < cap) out[n++] = *prefix++;
    while (*text && n + 1 < cap) out[n++] = *text++;
    out[n] = 0;
    return n;
}
static const char *pbx_problem(const PbxState *s) {
    if (!pbx_scenes_ready(s)) return "Wait preset";
    if (s->opaque_n) return "Bad record";
    if (s->recovery) return "PARTIAL!";
    if (!pbx_scenes_readable(s)) return "Conflict";
    if (s->result == PBX_FULL) return "Bank full";
    if (s->result == PBX_REFUSED) return "Refused";
    if (s->result == PBX_VERIFY) return "Not applied";
    if (s->result == PBX_MISMATCH) return "Check sound";
    if (s->result == PBX_CONFLICT) return "Conflict";
    if (s->result == PBX_MISSING) return "Empty";
    if (s->result == PBX_INVALID) return "Invalid";
    if (s->result == PBX_STALE) return "Reload";
    if (s->active == GP50_NONE) return "Check sound";
    return 0;
}
uint32_t pbx_scenes_status(const gp50_ctx *ctx, char *out, uint32_t cap) {
    const PbxState *s = pbx_state(ctx);
    if (!s || !pbx_scenes_ready(s) || (!s->configured && !s->opaque_n && !s->result)) return 0;
    const char *err = pbx_problem(s);
    return pbx_text(out, cap, "PBx ", err ? err : pbx_slot_name(s->active));
}

/* Stock GLOBAL keeps all eleven original tiles. These hints remain readable
 * even with PBx closed. No hidden encoder gesture performs a write. */
uint32_t pbx_scenes_menu_value(const gp50_ctx *ctx, uint32_t item, char *out, uint32_t cap) {
    (void)ctx;
    return pbx_text(out,cap,"",item == 0 ? "Menu PBx" : item == 1 ? "Escenas" : "Display");
}
uint32_t pbx_scenes_menu_change(const gp50_ctx *ctx, uint32_t item, int32_t delta) {
    (void)ctx; (void)item; (void)delta;
    return GP50_REFUSED;
}
