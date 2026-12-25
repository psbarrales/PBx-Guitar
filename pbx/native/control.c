/* PBx Guitar Z. Scene shortcuts belong exclusively to the Home menu.
 * Window 4 owns all model, bypass, page, movement and parameter edits. */
#include "control.h"
#define P_CLOCK P_MIDI
extern uint32_t y_clock_source(void);
extern uint32_t z_live_bpm(void);
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-jump-tables")
#pragma GCC optimize("no-function-cse")
#endif

static uint32_t pn_result(uint32_t code) {
    static const uint8_t msg[] = {PX_NONE,PX_NO_SCENE,PX_BAD,PX_CONFLICT,PX_CPU,PX_VERIFY,
                                  PX_PARTIAL,PX_BUSY,PX_VERIFY,PX_INVALID,PX_FULL};
    return code < sizeof msg ? msg[code] : PX_INVALID;
}
void pbxf_message(gp50_pbx_ui *u, uint32_t message) {
    u->since = gp50_millis();
    u->message = (uint8_t)message;
}
static void pn_page(gp50_pbx_ui *u, uint32_t page, uint32_t selection) {
    u->page = (uint8_t)page; u->selection = (uint8_t)selection;
    u->message = 0;
}
void pbxf_exit(gp50_pbx_ui *u) {
    u->global = u->assigned = u->scene = u->param_page = u->lock = 0;
    u->pending = u->valid = 0;
    u->panel = 0;
    pn_page(u,P_HOME,0);
}
uint32_t pbxf_slot_allowed(uint32_t window,const gp50_pbx_ui *u,uint32_t ready) {
    return ready && u && u->valid && !u->global && !u->external &&
           window==3 && u->number==gp50_preset_number();
}
static void pn_path(gp50_pbx_ui *u, const uint8_t order[10]) {
    PbxPath *p = &u->path; p->n = 0; p->on = 0;
    for (uint32_t j=0; j<10; ++j) {
        uint32_t b = order[j];
        uint32_t on = gp50_block_enabled(b);
        if (!on && (!pbx_scenes_present(b) || (!u->short_layout && u->hidden < 1024 && (u->hidden & (1u << b))))) continue;
        if (on) p->on |= (uint16_t)(1u << p->n);
        p->tag[p->n++] = (uint8_t)b;
    }
}
static uint32_t pn_digest(const gp50_pbx_ui *u) {
    const unsigned char *p = (const unsigned char *)u;
    uint32_t d = 5381u;
    for (uint32_t i=0; i<sizeof(*u); ++i) d = ((d << 5) + d) ^ p[i];
    return d;
}
/* Returns nonzero when the retained view has changed. The epoch check in
 * the platform adapter precludes reading a replacement preset mid-load. */
uint32_t pbxf_sync(gp50_pbx_ui *u, PbxState *s) {
    if (!u || !s || !pbx_scenes_ready(s)) return 0;
    uint32_t stamp = pn_digest(u);
    uint8_t raw[10];
    if (!pbxf_read_order(raw) || !pbxf_order_ok(raw)) {
        uint32_t redraw = u->valid;
        pbxf_exit(u);
        return redraw;
    }
    /* 0x21970 passes the current preset verbatim to 0x27870 ("%02d").
     * save_owner uses a separate +1 sentinel. Never display that sentinel. */
    if (u->valid && u->number != s->owner) pbxf_exit(u);
    u->number = s->owner;
    if (u->message && gp50_elapsed_ms(gp50_millis(),u->since) >= 1800u) u->message = 0;
    uint8_t previous=u->active;
    u->active = (s->opaque_n || s->recovery) ? P_NO : s->active;
    u->slots = (uint8_t)(s->bank.flags & 7u); u->bindings = s->bank.count;
    /* A real CC104 change supersedes the preview. A rejected command
     * cannot promote an empty, CPU-refused or unconfirmed scene. */
    if (u->page!=P_HOME && u->page!=P_CONFIRM && previous!=u->active)
        u->scene=u->active<3?u->active:0;
    if (u->page==P_OPTIONS && u->selection>=2 && (!u->scene || u->scene>=3 || u->scene==u->active ||
        u->active>=3 || !(u->slots&(1u<<u->scene)))) u->selection=0;
    if (u->oldgen != s->generation || u->pending) {
        u->oldgen = s->generation;
        if (s->result) pbxf_message(u,pn_result(s->result));
        u->pending = 0;
    }
    if (u->page == P_HOME || u->page==P_TOOLS) pbxf_read_home(u);
    else u->flags = (uint8_t)((u->flags & ~P_DIRTY) | (pbxf_dirty() ? P_DIRTY : 0));
    if (u->page==P_HOME || u->page==P_PERF) {
        /* Valeton 0x472fa -> 0x451fe reads the live 16-bit tempo.
         * Keep the stock Home value as fallback for transient bad input.
         * Never write tempo, clock source, assignments or ctx from PBx. */
        uint32_t bpm=z_live_bpm();
        if (bpm>=40 && bpm<=260) u->bpm=(uint16_t)bpm;
    }
    if (u->page==P_CLOCK) u->status=(uint8_t)y_clock_source();
    if (u->page == P_PERF) {
        pbxf_metrics(u);
        /* Read-only diagnostic. Same getter as stock Home K2. */
        u->status=(uint8_t)y_clock_source();
    }
    u->flags = (uint8_t)((u->flags & ~(P_AUTO|P_PVOL)) |
                         ((s->bank.flags & PBX_AUTO) ? P_AUTO : 0u) |
                         ((s->bank.flags & PBX_PVOL) ? P_PVOL : 0u));
    pn_path(u,raw);
    u->valid=1;
    return pn_digest(u)!=stamp;
}
/* Deletion is the only exceptional action in Settings. Never expose
 * a switch that disables automatic tracking. */
static inline __attribute__((always_inline)) unsigned deletable(const gp50_pbx_ui *u) {
    return u->scene>0 && u->scene<3 && u->active<3 && u->scene!=u->active && (u->slots&(1u<<u->scene));
}
#define B_CLOCK_APPLY (P_REQUEST | 0xfeu)
#ifdef W_HOST
#define B_SECTION(name)
#else
#define B_SECTION(name) section(name),
#endif
/* B. The unused legacy page number P_MIDI is private to this menu.
 * status is the current readback, origin the value on entry, and
 * selection a preview. No state is added to the 160-byte UI object. */
extern void b_clock_set(uint32_t source);
_Static_assert(P_CLOCK==7 && P_OPTIONS==14, "preserve window and page numbers");

static __attribute__((B_SECTION(".clock_input") noinline))
uint32_t clock_input(gp50_pbx_ui *u, const PbxState *s, uint32_t word, int32_t move) {
    unsigned clock=u->page==P_CLOCK;
    unsigned last=clock?4u:1u+deletable(u);
    if (word==P_BACK) {
        pn_page(u,clock?P_OPTIONS:P_TOOLS,1);
        return 1;
    }
    if (word==P_TURN && move) {
        if (u->selection>last || (clock && (u->origin>4 || u->status!=u->origin))) return 1;
        if (move>0 && u->selection<last) ++u->selection;
        if (move<0 && u->selection) --u->selection;
        u->message=0;
        return 1;
    }
    if (word!=P_OK) return 1;
    if (!clock) {
        if (u->selection==0) pn_page(u,P_PERF,0);
        else if (u->selection==1) {
            unsigned source=y_clock_source();
            u->origin=u->status=(uint8_t)source;
            pn_page(u,P_CLOCK,source);
        } else if (u->selection==2 && deletable(u)) {
            u->lock=s->generation; u->action=OP_CLEAR;
            pn_page(u,P_CONFIRM,0);
        }
        return 1;
    }
    return B_CLOCK_APPLY;
}

/* Called only from the short-PARA transaction after receive has returned.
 * Keep the gate until the stock service and its readback have finished. */
__attribute__((B_SECTION(".clock_input") noinline))
void clock_commit(gp50_pbx_ui *u) {
    if (u->page!=P_CLOCK || !u->valid || u->external || u->global) return;
    unsigned target=u->selection;
    if (target>4 || u->origin>4 || u->status!=u->origin) return;
    /* The GUI owns the gate. Never change a newer global value based on
     * an older preview. A repeated press on the same value is inert. */
    unsigned live=y_clock_source();
    if (live!=u->origin) { u->status=(uint8_t)live;return; }
    if (target!=live) {
        b_clock_set(target); /* stock 0x470fc, owns validation and persistence */
        live=y_clock_source();
        u->status=(uint8_t)live;
        if (live!=target) { pbxf_message(u,PX_VERIFY);return; }
    }
    pn_page(u,P_OPTIONS,1);
}

static void back(gp50_pbx_ui *u) {
    switch (u->page) {
        case P_CONFIRM: case P_PERF: pn_page(u,P_OPTIONS,0); break;
        default: pbxf_exit(u); break;
    }
}
void pbxf_complete(gp50_pbx_ui *u,PbxState *s,uint32_t code) {
    pn_page(u,u->action==OP_CLEAR?P_OPTIONS:P_TOOLS,0);
    unsigned fail=pn_result(code);
    if (fail) pbxf_message(u,fail);
    u->oldgen=s->generation; u->pending=0;
}
uint32_t pbxf_input(gp50_pbx_ui *u,PbxState *s,uint32_t word,int32_t move) {
    if (!u || !s || !u->valid || u->global || u->external || u->page==P_HOME ||
        !pbx_scenes_ready(s) || u->number!=s->owner) return 0;
    if (u->page==P_OPTIONS || u->page==P_CLOCK) {
        return clock_input(u,s,word,move);
    }
    if (word==P_BACK) { back(u); return 1; }
    if (u->page==P_TOOLS && word==P_K1 && move && u->active<3 && !s->recovery && !s->opaque_n) {
        u->message=0;
        if (move>0 && u->scene<2) ++u->scene;
        if (move<0 && u->scene) --u->scene;
        return 1;
    }
    if (word==P_TURN && move && u->page==P_TOOLS) {
        u->selection^=1; u->message=0;
    }
    if (word!=P_OK) return 1;
    u->message=0;
    if (u->page==P_TOOLS) {
        if (u->selection) { pn_page(u,P_OPTIONS,0);return 1; }
        unsigned i=u->scene;
        if (i>=3 || s->opaque_n || s->recovery || s->active>=3) {
            pbxf_message(u,PX_BAD);return 1;
        }
        unsigned exists=(s->bank.flags>>i)&1u;
        u->action=exists?OP_LOAD:OP_CAPTURE;
        return P_REQUEST | (exists?PBX_RECALL:PBX_CAPTURE) | (i<<8);
    }
    if (u->page==P_CONFIRM) {
        if (u->lock!=s->generation || s->opaque_n || s->recovery || !deletable(u) || u->action!=OP_CLEAR) {
            u->scene=u->active<3?u->active:0;
            pn_page(u,P_TOOLS,0);pbxf_message(u,PX_CHANGED);return 1;
        }
        return P_REQUEST|PBX_CLEAR|((unsigned)u->scene<<8);
    }
    return 1;
}
