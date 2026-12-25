/* UI-only SAVE transaction on the exact 1.1.0 GPFX and GPAM layout.
 * The ordinary name/slot editor, trim, pre-save reconciliation, map, busy
 * check, GPAM staging, CRCs and storage queue are the original paths.
 * The stock slot-and-name wrapper loses the status from 0x4468a. At its
 * single window-5 call site propagate refusal before changing the owner.
 * Nothing here allocates, reads flash directly, retries or queues twice. */
#include "flow.h"
unsigned z_prepare(PbxState *);
void z_abort(PbxState *,const WUndo *);
void z_commit(PbxState *);
unsigned z_matches(PbxState *);
unsigned z_cache(const PbxState *,const WPrompt *);

static unsigned ready(const WPrompt *v) {
    return v->owner<100 && v->dest<100 && v->choice<=W_ALL && w_epoch(v) &&
           v->owner==gp50_preset_number() && WRAM->save_owner==v->owner+1u &&
           (wf_window()&255u)==W_SAVE && wf_above(v->panel);
}
static unsigned valid_source(const WPrompt *v) {
    return ready(v) && v->generation==ws()->generation && v->owner==ws()->owner &&
           pbx_scenes_ready(ws());
}
/* All three records in this pinned registry, with their individual gates.
 * Rebuild synchronously rather than waiting for an application tick. */
static unsigned neighbors(WPrompt *v) {
    const gp50_feature_entry *a=gp50_feature_table+1,*l=gp50_feature_table+7;
    if (!wf_claim(a,1)) return 0;
    unsigned n=auto_wah_save(&a->ctx,v->extra,3);
    wf_release(a);
    if (n>3 || !wf_claim(l,1)) return 0;
    unsigned m=pbx_layout_save(&l->ctx,v->extra+3,2);
    wf_release(l);
    v->sizes=(uint8_t)(n|(m<<2));
    return m<=2;
}
static unsigned field(uint8_t *p,const char *id,unsigned k,const uint8_t *data,unsigned n) {
    if (!n) return 0;
    p[0]=(uint8_t)k; p[1]=(uint8_t)n;
    pbx_copy(p+2,id,k); pbx_copy(p+2+k,data,n);
    return 2+k+n;
}
static unsigned payload(uint8_t *p,const WPrompt *v) {
    unsigned used=field(p,"auto_wah",8,v->extra,v->sizes&3u);
    used+=field(p+used,"pbx_layout",10,v->extra+3,v->sizes>>2);
    used+=field(p+used,"pbx_scenes",10,ws()->tx,v->n);
    return used;
}
/* No other feature in this exact application has a preset_save callback.
 * The linked manifest proves a maximum of 13+14+188=215 occupied bytes.
 * The two ranges below are disjoint within the 432-byte ABI 3 cache. */
static unsigned publish(WPrompt *v) {
    gp50_features_ram *r=WRAM;
    if (!valid_source(v) || r->save_used>W_MAX_CACHE || v->n>PBX_CAP) return 0;
    wf_enter();
    if (!w_epoch(v) || r->save_owner!=v->owner+1u || r->save_used>W_MAX_CACHE) {
        wf_leave(); return 0;
    }
    v->old_used=(uint8_t)r->save_used;
    uint8_t *p=r->save_records;
    pbx_copy(p+GP50_AREA_RECORDS-W_MAX_CACHE,p,v->old_used);
    r->save_used=payload(p,v);
    wf_leave();
    return 1;
}
static void restore_cache(WPrompt *v) {
    gp50_features_ram *r=WRAM;
    wf_enter();
    if (w_epoch(v) && r->save_owner==v->owner+1u && v->old_used<=W_MAX_CACHE) {
        pbx_copy(r->save_records,r->save_records+GP50_AREA_RECORDS-W_MAX_CACHE,v->old_used);
        r->save_used=v->old_used;
    }
    wf_leave();
}
/* Keep the cached fallback tied to the just-staged record on Save As.
 * The application task owns the cache. Interrupt guards cover publication. */
static void cache_after(WPrompt *v) {
    gp50_features_ram *r=WRAM;
    uint8_t *area=r->load_area;
    unsigned n=r->save_used;
    wf_enter(); r->load_valid=0; wf_leave();
    if (n && n<=W_MAX_CACHE) {
        pbx_put32(area,GP50_AREA_MAGIC); pbx_put16(area+4,1); pbx_put16(area+6,n);
        pbx_put32(area+8,wf_crc32(wf_record,426));
        pbx_copy(area+12,r->save_records,n);
        pbx_put32(area+12+n,wf_crc32(area,12+n));
    }
    wf_enter();
    if (w_epoch(v)) {
        r->load_valid=n && n<=W_MAX_CACHE;
        r->save_owner=v->dest+1u;
    }
    wf_leave();
}
static unsigned encode_target(WPrompt *v,WUndo *keep) {
    PbxState *s=ws();
    if (!valid_source(v) || s->opaque_n>PBX_CAP || s->recovery) return WM_LOCKED;
    /* WHOLE PRESET with a healthy scene set must learn the same edits
     * as a normal scene SAVE. Keep unconfigured and opaque records on
     * the original, lossless stock-copy path. */
    unsigned tracking=v->choice<W_ALL || (s->configured && !s->opaque_n);
    unsigned n;
    if (tracking) {
        unsigned scene=v->choice<W_ALL?v->choice:s->active;
        if (scene>=3 || v->active!=s->active || s->opaque_n || !w_backup(s,keep)) return WM_LOCKED;
        if (!z_prepare(s)) return WM_CONFLICT;
        unsigned result=pbx_scenes_command(s,PBX_CAPTURE,scene,0,0,0);
        if (result || s->active!=scene) return result==PBX_FULL?WM_FULL:WM_CONFLICT;
        v->generation=s->generation;
        /* Capture checked two readings and saved exactly that frame.
         * Never use the non-vetoable background encoder's fallback. */
        n=pbx_encode(&s->bank,0,scene,s->tx,PBX_CAP);
        if (!n || n>PBX_CAP) return WM_FULL;
        if (n<8 || ((s->tx[1]>>3)&3u)!=scene ||
            pbx_crc(s->tx,n-2)!=pbx_le16(s->tx+n-2)) return WM_CONFLICT;
    } else {
        if (s->opaque_n>PBX_CAP) return WM_LOCKED;
        n=s->opaque_n;
        if (n) pbx_copy(s->tx,s->opaque,n);
    }
    s->tx_valid=s->tx_page=0;
    v->n=(uint8_t)n;
    return valid_source(v)?WM_NONE:WM_CHANGED;
}
static uint32_t refused(WPrompt *v,unsigned reason) {
    v->notice=(uint8_t)reason; v->phase=W_REFUSED;
    wf_dirty(); return 0;
}
/* The only caller is a new explicit confirmation at the end of window 5.
 * Hold scene ownership through the synchronous stock call and release on
 * every outcome. A refused stage restores both the old bank and cache. */
/* Preparation ends before entering the older storage call tree. Using a
 * caller-owned undo record leaves that deeper stack no taller than on V. */
uint32_t w_apply(uint8_t *ctx,WUndo *keep) {
    WPrompt *v=wp();
    if (v->phase!=W_CHECK || v->dest!=w_dest(ctx) || v->panel!=w_root(ctx) ||
        !ready(v)) return refused(v,WM_CHANGED);
    if (!neighbors(v) || !wf_claim(WF,1)) return refused(v,WM_BUSY);
    keep->n=0;
    unsigned reason=encode_target(v,keep);
    if (!reason && !publish(v)) reason=WM_BUSY;
    if (!reason) { v->phase=W_WAIT; return 1; }
    if (keep->n && w_epoch(v) && gp50_preset_number()==v->owner) z_abort(ws(),keep);
    wf_release(WF);
    return refused(v,reason);
}
void w_finish(const WUndo *keep) {
    WPrompt *v=wp();
    unsigned reason=0;
    if (v->phase!=W_OK && v->phase!=W_UNCERTAIN) {
        restore_cache(v);
        reason=v->notice?v->notice:WM_REFUSED;
        if (keep->n && w_epoch(v) && gp50_preset_number()==v->owner) z_abort(ws(),keep);
    }
    if (v->phase==W_OK && keep->n && w_epoch(v)) z_commit(ws());
    wf_release(WF);
    if (reason) { refused(v,reason); return; }
    if (v->phase==W_OK) v->phase=W_IDLE;
    else wf_dirty();
}
static __attribute__((noinline)) uint32_t post(unsigned slot,unsigned result) {
    WPrompt *v=wp();
    if (result) {
        if (w_epoch(v) && gp50_preset_number()==v->owner) pbx_copy(wf_record+8,ws()->tx_hdr,13);
        v->phase=W_REFUSED; v->notice=WM_REFUSED; return result;
    }
    /* The stock writer reports accepted staging and completion of busy,
     * not independent readback from physical media. Never auto-retry. */
    if (!w_epoch(v) || gp50_preset_number()!=v->owner || pbx_le16(wf_record+8)!=slot) {
        v->phase=W_UNCERTAIN; v->notice=WM_UNKNOWN; return 0;
    }
    PbxState *s=ws();
    if (v->choice==W_ALL && v->n && !s->opaque_n && s->active<3 && !pbx_decode(&s->bank,s->tx,v->n)) {
        v->phase=W_UNCERTAIN; v->notice=WM_UNKNOWN; return 0;
    }
    wf_modified(0);
    wf_changed1=1; wf_changed2=1;
    pbx_put16(wf_number,slot);
    s->owner=(uint8_t)slot; s->changed=0; s->tx_valid=s->tx_page=0;
    ++s->generation;
    WRAM->pbx_ui.message=WRAM->pbx_ui.pending=0;
    WRAM->pbx_ui.oldgen=s->generation;
    cache_after(v);
    v->phase=W_OK;
    wf_notify(5,slot,0);
    return 0;
}
/* Invoked from stock 0x23734, after the ordinary dialog has trimmed the
 * original 11-byte name and reconciled its live controls. 0x45966 updates
 * active +8..20 before 0x4468a and marks clean even on refusal. Mirror
 * only that short pre/post sequence and gate the latter on accepted stage.
 * The host/other stock 0x47630 call sites are never patched. */
static __attribute__((noinline)) unsigned pre(uint32_t slot,const uint8_t *name) {
    WPrompt *v=wp();
    if (v->phase!=W_WAIT || slot!=v->dest || name!=wf_name || !valid_source(v) ||
        *WF->gate!=2 || pbx_le16(wf_number)!=v->owner) {
        v->phase=W_REFUSED; v->notice=WM_CHANGED; return 0;
    }
    v->phase=W_WRITE;
    /* The old host GET header is invalidated before publication. Its 16
     * bytes are disjoint from the staged record and protected by the gate. */
    pbx_copy(ws()->tx_hdr,wf_record+8,13);
    pbx_put16(wf_record+8,slot); pbx_copy(wf_record+10,name,11);
    return 1;
}
static __attribute__((noinline)) unsigned z_guard(unsigned slot,const uint8_t *name) {
    WPrompt *v=wp();
    PbxState *s=ws();
    if (v->phase==W_WAIT && *WF->gate==2 && valid_source(v) &&
        (!z_cache(s,v) || (v->n && !s->opaque_n && (!z_matches(s) || v->n<8 ||
        pbx_crc(s->tx,v->n-2)!=pbx_le16(s->tx+v->n-2))))) {
        v->notice=WM_CONFLICT;v->phase=W_REFUSED;return 0;
    }
    return pre(slot,name);
}
uint32_t w_submit(uint32_t slot,const uint8_t *name) {
    unsigned next=z_guard(slot,name);
    if (!next) return 1;
    unsigned result=wf_store(slot,wf_record);
    return post(slot,result);
}
uint32_t w_done(uint32_t target,uint32_t arg) {
    WPrompt *v=wp();
    if (v->phase==W_OK) return wf_original_leave(target,arg);
    return 0;
}
