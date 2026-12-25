/* PBx Guitar / GP-50. Internal UI model shared by the NDS32 and host builds.
 * No retained LVGL objects and no second framebuffer. All positions are pixels.
 * The low nibble of a tag is the GP-50 block number. The high nibble is a
 * zero-based *stable* instance, never a visual position. Only instance 1 is
 * exposed by the 1.1.0 hardware adapter. */
#ifndef PBX_FINAL_PANEL_H
#define PBX_FINAL_PANEL_H
#include <stdint.h>

enum {
    P_HOME, P_EDIT, P_SCENES, P_ACTION, P_CONFIRM, P_TOOLS, P_THEME, P_MIDI,
    P_CONTEXT, P_ADD, P_MODEL, P_MOVE, P_POSITION, P_PERF, P_OPTIONS, P_REPAIR, P_BIND,
    P_LIMIT
};
enum {
    OP_CAPTURE, OP_CLEAR, OP_MODEL, OP_REMOVE, OP_REPAIR, OP_LEARN, OP_INSERT,
    OP_TOGGLE, OP_LOAD, OP_FREE, OP_VOLUME, OP_BIND
};
enum {
    PX_NONE, PX_CAPTURED, PX_RECALLED, PX_NO_SCENE, PX_BAD, PX_CONFLICT,
    PX_CPU, PX_VERIFY, PX_PARTIAL, PX_BUSY, PX_INVALID, PX_FULL, PX_MOVED,
    PX_FIXED, PX_ALREADY, PX_ABSENT, PX_EXP, PX_SAVED_PREF, PX_ORIGINAL,
    PX_MODEL, PX_HIDDEN, PX_INSERTED, PX_INDEX, PX_LEARN, PX_NEED_BASE,
    PX_REPAIRED, PX_EDIT, PX_UNAVAILABLE, PX_CHANGED, PX_LIMIT
};
enum { P_DIRTY = 1, P_EXP = 2, P_DRUM = 4, P_BT = 8, P_SEARCH = 16,
       P_CHARGE = 32, P_AUTO = 64, P_PVOL = 128 };
enum {
    P_TURN = 3, P_K1 = 0x103, P_K2 = 0x203, P_K3 = 0x303,
    P_OK = 0x30202, P_BACK = 0x30302, P_LONG = 0x40202, P_DOUBLE = 0x60202,
    P_GLOBAL = 0x30402, P_SAVE = 0x30502, P_DRUM_KEY = 0x30602, P_DRUM_HOLD = 0x40602,
    P_NO = 255, P_MAX = 12, P_FAMILIES = 10, P_LCD_W = 160, P_LCD_H = 128, P_LCD_PIXELS = 1600
};
typedef struct {
    uint16_t on;
    uint8_t n, tag[P_MAX];
} PbxPath;
typedef struct {
    uint32_t panel, since;
    uint8_t theme, assigned, painted, external, short_layout, pending, indexed, message;
    PbxPath path;
    uint16_t bpm;
    uint8_t number, master, volume, flags, battery, active, slots, bindings;
    uint16_t hidden;
    uint8_t page, selection, scene, focus, param_page, param_count;
    uint8_t action, origin, global, choice, family, position, model_index, model_count;
    uint8_t cpu, arm, status, monitor, oldgen, lock, current, valid;
    uint8_t order[10];
    uint32_t expected, next_id;
    char detail[16];
    union {
        struct { char key[3][9], val[3][9]; };
        struct {
            char name[11];
            union {
                uint8_t proposed[10];
                struct { char control[3][9], reading[3][6]; uint8_t level[3]; };
            };
        };
    };
} gp50_pbx_ui;

_Static_assert(sizeof(gp50_pbx_ui) == 160u, "keep V3 arena");
typedef struct {
    uint16_t *px;
    int16_t l, t, r, b;
} PbxRect;
enum { P_INVALID = 0, P_UNCHANGED = 1, P_CHANGED = 2 };
uint32_t pbxf_order_ok(const uint8_t order[10]);
uint32_t pbxf_order_preview(const uint8_t from[10], uint8_t to[10], uint32_t block, uint32_t dest);
uint32_t pbxf_group(uint32_t block);
uint32_t pbxf_step(const uint8_t order[10], uint32_t block);
uint32_t pbxf_cc_target(const PbxPath *path, uint32_t cc, uint32_t value);
uint32_t pbxf_family(uint32_t cc);
void pbxf_assigned(gp50_pbx_ui *,uint32_t,const char *,const char *,uint32_t);
uint32_t pbxf_draw(const gp50_pbx_ui *, uint16_t *, uint32_t, uint32_t, uint32_t, uint32_t);
#endif
