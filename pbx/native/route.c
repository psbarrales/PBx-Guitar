/* PBx Z. Home is the only place that can own the menu. No editor
 * dispatcher calls this file. EDIT CHAIN releases the current SHORT
 * message to the original Home callback, with its original arguments. */
#include "flow.h"
#ifdef W_HOST
extern gp50_pbx_ui *x_host_ui(void);
extern const gp50_feature_entry *x_take(void);
#define pfw_take x_take
#define YUI x_host_ui()
#else
extern const gp50_feature_entry *pfw_take(void);
#define YUI (&WRAM->pbx_ui)
#endif
extern uint32_t x_sdk(uint32_t,uint32_t,uintptr_t,uintptr_t);
_Static_assert(offsetof(gp50_features_ram,editor_text)==36,"verified Peppercorn editor owner");
#define NOINLINE __attribute__((noinline))
enum { LIVE=1, WAIT=2, LIMIT_MS=300 };
/* No module insertion / preview in Y. Use that old scratch word only
 * while the view is invalid. A MIDI notice may update "since" at any
 * time and must never extend the neutral interval. */
_Static_assert(offsetof(gp50_pbx_ui,next_id)==80,"retired preview word");
static unsigned expired(const gp50_pbx_ui *u) {
    return gp50_elapsed_ms(gp50_millis(),u->next_id)>=LIMIT_MS;
}

/* In gp50_gr_editor_tick_base the original editor has just serviced
 * Reorder. Its notice and Peppercorn's Gate strip share ctx + 0xe0.
 * Preserve the existing strip-owner predicate in every other case.
 * The register adapter passes the saved live ctx (r9), never a cache. */
uint32_t y_strip_owner(const uint8_t *ctx) {
    if (ctx && ctx[0xe7] && ctx[0x90]<10 && ctx[0x80+ctx[0x90]]==GP50_NR) return 1;
    /* The pinned Peppercorn getter returns this word verbatim. Avoid
     * another frame on the tick. ztempo compares against the getter. */
    return WRAM->editor_text;
}

/* The linked SDK passes its current editor context in r10 to this
 * leaf. Honor the same prompt flag. During Reorder leave the original
 * title to Valeton. The GR hook and its formatter remain byte-identical. */
uint32_t z_title_owner(const uint8_t *ctx) {
    if (ctx && ctx[0xe7]) return 1;
    return WRAM->editor_text;
}

extern const char *z_preset_name(void);
/* Read-only SDK status callback. The status registry still claims the
 * scene gate, bounds the 32-byte buffer and validates printable ASCII.
 * This is not the model name and must not replace an actual capture. */
uint32_t z_title(const gp50_ctx *ctx,char *out,uint32_t cap) {
    const PbxState *s=pbx_state(ctx);
    if (!out || cap<2 || !s || !pbx_scenes_ready(s)) return 0;
    if (cap>32) cap=32;
    const char *tag;
    if (s->opaque_n) tag="BAD DATA";
    else if (s->recovery || s->active>2) tag="CHECK";
    else if (s->active==2) tag="SC2";
    else if (s->active==1) tag="SC1";
    else tag="BASE";
    const char *name=z_preset_name();
    unsigned n=0;
    while (*tag && n+1<cap) out[n++]=*tag++;
    if (name && name[0] && n+3<cap) {
        out[n++]=' ';out[n++]=' ';
        for (unsigned i=0;i<10 && n+1<cap && name[i];++i) {
            unsigned c=(uint8_t)name[i];out[n++]=(char)(c>=32 && c<=126?c:'?');
        }
    }
    out[n]=0;
    return n;
}

static unsigned take(void) {
    const gp50_feature_entry *f=pfw_take();
    if (!f) return 0;
    if (f==WF && pbx_scenes_ready(ws())) return 1;
    wf_release(f);return 0;
}
static void dismiss(gp50_pbx_ui *u) {
    unsigned redraw=u->painted;
    pbxf_exit(u);u->painted=0;
    if (redraw) wf_dirty();
}
static void present(gp50_pbx_ui *u,unsigned redraw) {
    u->painted=(uint8_t)(u->valid && u->panel && !u->external);
    wf_release(WF);
    if (redraw) wf_dirty();
}
static NOINLINE unsigned pending(const gp50_pbx_ui *u) {
    return WRAM->preset_loads!=WRAM->preset_seen || !WRAM->save_owner ||
        WRAM->save_owner!=u->number+1u || u->number!=gp50_preset_number();
}
/* Only a previously visible Home can enter WAIT. Keep solely the root
 * identity for comparison against the topmost live LVGL child. No
 * dereference of a retained pointer and no reuse of old scene pixels.
 * Re-arm only after a fresh valid tick. Even a failed load is bounded. */
void y_screen(void) {
    gp50_pbx_ui *u=YUI;
    if ((wf_window()&255u)!=3) {
        pbxf_exit(u);u->painted=u->external=0;return;
    }
    if (u->painted==WAIT) {
        if (u->external || expired(u)) dismiss(u);
    } else if (u->painted==LIVE && !u->external && pending(u)) {
        uint32_t root=u->panel;
        pbxf_exit(u);u->panel=root;u->painted=WAIT;
        u->next_id=gp50_millis();wf_dirty();
    }
}
/* Cover only the stock Home clips that the normal epoch check declines
 * during handover. The existing SAVE painter, transfer and separate
 * flush_ready callback still execute exactly once per original clip. */
uint32_t y_transfer(uint32_t a,uint32_t b,uint32_t d,uint32_t e,uint16_t *p) {
    const gp50_pbx_ui *u=YUI;
    if (u->painted && !u->external && (wf_window()&255u)==3 &&
        (u->painted==WAIT ? !expired(u) : u->painted==LIVE && pending(u)) &&
        u->panel && wf_above(u->panel) &&
        p && !((uintptr_t)p&1u) && a<=b && b<160 && d<=e && e<128) {
        unsigned n=(b+1-a)*(e+1-d);
        if (n<=1600) for (unsigned i=0;i<n;++i) p[i]=0x6300u; /* NIGHT in wire RGB565 */
    }
    return w_transfer(a,b,d,e,p);
}
/* This original ABI remains a read-only refresh. Events are filtered
 * once in selected window-3 shims, before their SDK fallback. */
uint32_t pfw_route(uint8_t *ctx,uint32_t word,int32_t move,uint32_t global) {
    (void)move;
    if (word || !ctx || global || (wf_window()&255u)!=3) return 0;
    gp50_pbx_ui *u=YUI;
    uint32_t panel=w_root(ctx);
    if (u->external || !panel || !wf_above(panel)) {
        if (u->painted) { u->painted=0;wf_dirty(); }
        return 0;
    }
    if (!take()) return 0;
    unsigned redraw=u->painted!=LIVE || panel!=u->panel;
    if (u->panel && panel!=u->panel) pbxf_exit(u);
    u->panel=panel;
    redraw|=pbxf_sync(u,ws());
    if (u->valid) u->panel=panel;
    present(u,redraw);
    return 0;
}
/* 0 forwards to the unmodified Valeton callback. 1 consumes the key.
 * Larger values carry a held gate to the outer (shallow) transaction. */
static NOINLINE uint32_t receive(uint32_t screen,uint32_t word,uintptr_t ctx,uintptr_t event) {
    gp50_pbx_ui *u=YUI;
    unsigned open=u->page!=P_HOME;
    if (screen!=GP50_SCREEN_HOME || !ctx || !event || (wf_window()&255u)!=3 ||
        (!open && word!=P_OK))
        return !!x_sdk(screen,word,ctx,event);
    if (!open && x_sdk(screen,word,ctx,event)) return 1;
    uint32_t root=w_root((uint8_t *)ctx);
    if (u->external || !root || !wf_above(root) || (open && u->panel!=root)) {
        if (open) dismiss(u);
        return open ? !!x_sdk(screen,word,ctx,event) : 0;
    }
    if (!take()) {
        if (open && word==P_BACK) dismiss(u);
        return open;
    }
    if (!open) {
        /* Snapshot the Home tile for the diagnostics page only. The
         * normal menu must never operate an assigned lower control. */
        uint8_t linked=u->assigned&2u;
        pbxf_exit(u);u->focus=linked;u->panel=root;u->page=P_TOOLS;
    }
    uint8_t seen=u->active;
    pbxf_sync(u,ws());
    if (open && word==P_OK && u->page!=P_CONFIRM && seen!=u->active) { present(u,1);return 1; }
    if (!u->valid || u->page==P_HOME) { present(u,1);return open; }
    if (!open) {
        u->scene=u->active<3?u->active:0;
        present(u,1);return 1;
    }
    if (u->page==P_TOOLS && !u->selection && word==P_OK &&
        (u->active==u->scene || u->active>2)) {
        /* A quarantined preset must not trap the original editor. */
        pbxf_exit(u);u->painted=0;wf_release(WF);
        return 0; /* exactly one original call to 0x21628 */
    }
    int32_t delta=(word&255u)==3u?(int32_t)w_u32((uint8_t *)event+4):0;
    uint32_t used=pbxf_input(u,ws(),word,delta);
    if (u->page==P_HOME) u->panel=root;
    /* Check the originating message here, before entering w_request.
     * This keeps the event registers off the deep scene stack. */
    if ((used&P_REQUEST) && word!=P_OK) { pbxf_message(u,PX_INVALID);return 2; }
    return (used&P_REQUEST)?used:2;
}
/* The two non-overlapping paths return to the same feature gate.
 * Finish runs only after the deepest scene frames have returned. */
static NOINLINE uint32_t finish(uint32_t rc) {
    gp50_pbx_ui *u=YUI;
    PbxState *s=ws();
    if (rc!=UINT32_MAX) {
        if (!rc && u->page==P_TOOLS && u->scene<3 &&
            s->active==u->scene && !s->opaque_n && !s->recovery && pbx_scenes_ready(s)) {
            /* Deliver this single SHORT to the editor after readback. */
            pbxf_exit(u);u->painted=0;wf_release(WF);
            return 0;
        }
        if (!rc && u->page==P_TOOLS) rc=PBX_VERIFY;
        pbxf_complete(u,s,rc);
    }
    pbxf_sync(u,s);
    present(u,1);
    return 1;
}
uint32_t y_home(uint32_t screen,uint32_t word,uintptr_t ctx,uintptr_t event) {
    uint32_t used=receive(screen,word,ctx,event);
    if (used<2) return used;
#define B_CLOCK_APPLY (P_REQUEST | 0xfeu)
    extern void clock_commit(gp50_pbx_ui *);
    if (used==B_CLOCK_APPLY) { clock_commit(YUI);return finish(UINT32_MAX); }
    if (!(used&P_REQUEST)) return finish(UINT32_MAX);
    return finish(w_request(ws(),used&255u,(used>>8)&255u,(used>>16)&255u,(used>>24)&7u,0));
}
