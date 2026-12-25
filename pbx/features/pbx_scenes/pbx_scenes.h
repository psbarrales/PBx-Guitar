/* PBx v2. Peppercorn ABI 3, one application-task owner per feature. */
#ifndef PBX_SCENES_H
#define PBX_SCENES_H
#include "gp50.h"

enum {
    PBX_VERSION = 2, PBX_SCENES = 3, PBX_BINDINGS = 42, PBX_CAP = GP50_PRESET_BYTES_MAX,
    PBX_SET_BYTES = 8, PBX_GET_BYTES = 40, PBX_CHUNK = 22, PBX_STATE_BYTES = 1280,
    PBX_CAPTURE = 1, PBX_CLEAR = 2, PBX_BIND = 3, PBX_UNBIND = 4, PBX_PAGE = 5,
    PBX_LEARN = 6, PBX_VOLUME = 7, PBX_ADOPT = 8, PBX_RECALL = 104, PBX_AUTO = 32, PBX_PVOL = 64, PBX_UNKNOWN = 65535u
};
enum {
    PBX_OK, PBX_MISSING, PBX_BAD_DATA, PBX_CONFLICT, PBX_REFUSED, PBX_VERIFY,
    PBX_PARTIAL, PBX_STALE, PBX_MISMATCH, PBX_INVALID, PBX_FULL
};
enum { PBX_PASS_CC, PBX_CC_APPLIED, PBX_CC_REJECTED };
enum { PBX_CONFIGURED = 1, PBX_CHANGED_SINCE_LOAD = 2, PBX_LIVE_EDIT = 4, PBX_LOCKED = 8, PBX_RECOVERY = 16 };
/* Only independent bypass controls. N>S can disable AMP and CAB implicitly.
 * Leave N>S, CAB, the global cabinet setting and the signal path to stock. */
#define PBX_MANAGED ((1u << GP50_NR) | (1u << GP50_PRE) | (1u << GP50_DST) | \
                     (1u << GP50_AMP) | (1u << GP50_EQ) | (1u << GP50_MOD) | \
                     (1u << GP50_DLY) | (1u << GP50_RVB))


typedef struct { int16_t low, high; uint8_t step, bits; } PbxScale;
typedef struct { uint32_t id; uint8_t block, trait[8]; } PbxModel;
typedef struct { uint8_t token, param; uint16_t value[PBX_SCENES]; } PbxBinding;
typedef struct {
    uint8_t flags, count, volume[PBX_SCENES];
    uint16_t mask[PBX_SCENES];
    PbxBinding link[PBX_BINDINGS];
} PbxBank;
typedef struct { uint16_t mask, v[PBX_BINDINGS]; uint8_t volume; } PbxFrame;
typedef struct {
    uint32_t models[GP50_BLOCKS], chain[GP50_BLOCKS];
    PbxBank bank;
    PbxFrame before, goal, check;
    uint16_t seed[GP50_BLOCKS][8];
    uint8_t vol_seed, seedtoken[GP50_BLOCKS], tx[PBX_CAP], tx_hdr[16], tx_page, tx_valid;
    uint8_t opaque[PBX_CAP], opaque_n, owner, active, result, changed, configured;
    uint8_t generation, tag, waiting, cursor, armed, armed_at[4], recovery;
    uint8_t pick, pick_token, pick_index, pick_error, changed_block, exp_on_entry;
} PbxState;

_Static_assert(GP50_ABI == 3 && GP50_BLOCKS == 10, "check SDK block mapping");
_Static_assert(PBX_CAP == 32 || PBX_CAP == 176, "unreviewed record cap");
_Static_assert(sizeof(PbxState) <= PBX_STATE_BYTES, "increase state_bytes");
_Static_assert(PBX_GET_BYTES <= GP50_HOST_BYTES_MAX, "reply too large");

#define PBX_INLINE static inline __attribute__((always_inline))
PBX_INLINE uint16_t pbx_le16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint32_t)p[1] << 8)); }
PBX_INLINE void pbx_put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
PBX_INLINE uint32_t pbx_selected(const PbxBank *b) { return (b->flags >> 3) & 3u; }
PBX_INLINE uint32_t pbx_le32(const uint8_t *v) {
    return v[0] | ((uint32_t)v[1] << 8) | ((uint32_t)v[2] << 16) | ((uint32_t)v[3] << 24);
}
PBX_INLINE void pbx_put32(uint8_t *v, uint32_t n) {
    for (uint32_t i = 0; i < 4; ++i) v[i] = (uint8_t)(n >> (8u*i));
}
/* Two translation units include this helper. Force inlining so the SDK
 * can identify every static frame unambiguously in the final link. */
PBX_INLINE PbxState *pbx_state(const gp50_ctx *ctx) {
    return ctx && ctx->state && ctx->state_bytes >= sizeof(PbxState) ? (PbxState *)ctx->state : 0;
}


void pbx_copy(void *, const void *, uint32_t);
uint16_t pbx_crc(const uint8_t *, uint32_t);
uint32_t pbx_token(uint32_t, uint32_t);
const PbxModel *pbx_model(uint32_t);
const PbxScale *pbx_scale(uint32_t, uint32_t);
uint32_t pbx_size(const PbxBank *);
uint32_t pbx_decode(PbxBank *, const uint8_t *, uint32_t);
uint32_t pbx_encode(const PbxBank *, const PbxFrame *, uint32_t, uint8_t *, uint32_t);

/* For a decoded CC in the application task, with the feature gate held.
 * Not an ISR or a registered ABI 3 callback. Only a matched 104 is claimed. */
enum { PBX_USB, PBX_TRS, PBX_BT, PBX_INPUTS, PBX_DISABLED = 255 };
typedef struct { uint8_t channel[PBX_INPUTS]; } PbxRoutes;
uint32_t pbx_scenes_midi(const gp50_ctx *, const PbxRoutes *, uint32_t source,
                         uint32_t status, uint32_t cc, uint32_t value);
uint32_t pbx_scenes_cc(const gp50_ctx *, uint32_t controller, uint32_t value);
uint32_t pbx_scenes_command(PbxState *, uint32_t action, uint32_t index,
                            uint32_t block, uint32_t param, uint8_t tag);
uint32_t pbx_scenes_ready(const PbxState *);
uint32_t pbx_scenes_present(uint32_t);
#define PBX_PANEL_RELOAD 128u
uint32_t pbx_scenes_replaced(const PbxState *, uint32_t);
uint32_t pbx_scenes_readable(const PbxState *);
uint32_t pbx_scenes_event(const gp50_ctx *, const gp50_event *);
uint32_t pbx_scenes_get(const gp50_ctx *, uint8_t *, uint32_t);
uint32_t pbx_scenes_set(const gp50_ctx *, const uint8_t *, uint32_t);
void pbx_scenes_load(const gp50_ctx *, const uint8_t *, uint32_t);
uint32_t pbx_scenes_save(const gp50_ctx *, uint8_t *, uint32_t);
uint32_t pbx_scenes_status(const gp50_ctx *, char *, uint32_t);
uint32_t pbx_scenes_menu_value(const gp50_ctx *, uint32_t, char *, uint32_t);
uint32_t pbx_scenes_menu_change(const gp50_ctx *, uint32_t, int32_t);

#endif
