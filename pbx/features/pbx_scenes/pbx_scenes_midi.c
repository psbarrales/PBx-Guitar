/* Callable decoded-message port. ABI 3 does not register MIDI callbacks.
 * Use only on the application task, after stock routing, under the feature gate. */
#include "pbx_scenes.h"
uint32_t pbx_scenes_cc(const gp50_ctx *ctx, uint32_t controller, uint32_t value) {
    if (controller != PBX_RECALL) return PBX_PASS_CC;
    if (value >= PBX_SCENES) return PBX_CC_REJECTED;
    return pbx_scenes_command(pbx_state(ctx), PBX_RECALL, value, 0, 0, 0) == PBX_OK
        ? PBX_CC_APPLIED : PBX_CC_REJECTED;
}
uint32_t pbx_scenes_midi(const gp50_ctx *ctx, const PbxRoutes *routes, uint32_t source,
                         uint32_t status, uint32_t cc, uint32_t value) {
    if (!routes || source >= PBX_INPUTS || status < 0xb0 || status > 0xbf ||
        cc != PBX_RECALL || value > 127) return PBX_PASS_CC;
    uint32_t ch = routes->channel[source];
    if (ch && ch != (status & 15u) + 1u) return PBX_PASS_CC;
    return pbx_scenes_cc(ctx, cc, value);
}
