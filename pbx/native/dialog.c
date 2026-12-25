/* Stock window 5 retains name, slot and cancellation. Only 0x30502
 * (short SAVE) can advance the dialog or write. The stock ignored-key
 * handler receives PARA press, PARA repeat and SAVE repeat. */
#include "flow.h"

static unsigned visible(const uint8_t *ctx) {
    return ctx && (wf_window()&255u)==W_SAVE && w_root(ctx) &&
           w_root(ctx)==wp()->panel && wf_above(wp()->panel);
}
uint32_t w_register(const void *table,uint32_t count) {
    /* A stock window may reuse the identical address on reopening. */
    wp()->phase=W_IDLE;
    return wf_register(table,count);
}
uint32_t w_exit(uint8_t *ctx) {
    WPrompt *v=wp();
    if (!v->phase) return wf_escape(ctx);
    if (v->phase==W_UNCERTAIN || (v->phase==W_REFUSED && v->notice==WM_CHANGED)) {
        v->phase=W_IDLE; return wf_home();
    }
    if (v->phase==W_PICK || v->phase==W_REFUSED) {
        v->phase=W_IDLE; wf_dirty(); return wf_escape(ctx);
    }
    return 0;
}
uint32_t w_home(void) {
    WPrompt *v=wp();
    if (v->phase==W_WRITE || v->phase==W_WAIT) return 0;
    v->phase=W_IDLE;
    return wf_home();
}
uint32_t w_turn(uint8_t *ctx,uint8_t *e) {
    WPrompt *v=wp();
    if (!v->phase) return wf_digit(ctx,e);
    if (e && v->phase==W_PICK && visible(ctx)) {
        uint32_t d=w_u32(e+4);
        if (d) {
            if (d>>31) v->choice=(v->choice+3u)&3u;
            else v->choice=(v->choice+1u)&3u;
            v->sizes=0; v->notice=(v->active==W_ALL && v->choice!=W_ALL)?WM_LOCKED:0; wf_dirty();
        }
    }
    return 0;
}
uint32_t w_k1(uint8_t *ctx,uint8_t *e) { return wp()->phase?0:wf_character(ctx,e); }
uint32_t w_k2(uint8_t *ctx,uint8_t *e) { return wp()->phase?0:wf_move(ctx,e); }
uint32_t w_k3(uint8_t *ctx,uint8_t *e) { return wp()->phase?0:wf_erase(ctx,e); }

static uint32_t open_pick(uint8_t *ctx) {
    WPrompt *v=wp();
    v->panel=w_root(ctx);
    if (!visible(ctx)) { v->phase=W_IDLE; return 0; }
    v->phase=W_REFUSED; v->notice=WM_BUSY; v->choice=W_ALL;
    v->epoch=WRAM->preset_loads; v->dest=(uint8_t)w_dest(ctx);
    v->owner=(uint8_t)gp50_preset_number();
    if (v->owner>=100 || w_dest(ctx)>=100) { v->notice=WM_CHANGED; return 0; }
    if (!w_epoch(v) || WRAM->save_owner!=v->owner+1u || !wf_claim(WF,1)) return 0;
    PbxState *s=ws();
    if (pbx_scenes_ready(s) && s->owner==v->owner && w_epoch(v)) {
        v->generation=s->generation;
        v->active=(s->opaque_n || s->recovery || s->active>=3)?W_ALL:s->active;
        v->slots=s->bank.flags&7u; v->choice=v->active;
        v->sizes=0; v->phase=W_PICK; v->notice=0;
    }
    wf_release(WF);
    return 0;
}
static __attribute__((noinline)) uint32_t action(uint8_t *ctx) {
    WPrompt *v=wp();
    if (!ctx || (wf_window()&255u)!=W_SAVE) return 0;
    if (!v->phase || (v->phase==W_REFUSED && v->notice!=WM_CHANGED && visible(ctx))) {
        open_pick(ctx); wf_dirty(); return 0;
    }
    if (v->phase!=W_PICK || !visible(ctx)) return 0;
    if (!w_epoch(v) || v->owner!=gp50_preset_number() || v->dest!=w_dest(ctx) ||
        v->generation!=ws()->generation || v->choice>W_ALL) {
        v->phase=W_REFUSED; v->notice=WM_CHANGED; wf_dirty(); return 0;
    }
    if (v->active==W_ALL && v->choice!=W_ALL) {
        v->notice=WM_LOCKED; wf_dirty(); return 0;
    }
    /* During PICK only, sizes tracks four rendered landmarks. Never
     * accept the opening key again or commit before a changed selection
     * has been painted. neighbors() replaces it before encoding GPAM. */
    if (v->sizes!=15) { wf_dirty(); return 0; }
    v->phase=W_CHECK;  /* transaction guard only, no screen or user input */
    return 1;
}
uint32_t w_save(uint8_t *ctx) {
    WUndo keep;
    if (action(ctx) && w_apply(ctx,&keep)) {
        wf_original_handler(ctx);
        w_finish(&keep);
    }
    return 0;
}
