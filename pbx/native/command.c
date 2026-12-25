/* Z1.1.0x shares the W transaction format, rollback and EXP guards. */
#include "flow.h"

uint32_t w_backup(PbxState *s,WUndo *u) {
    if (!s || s->opaque_n || s->recovery || s->active>=3 || !pbx_scenes_ready(s)) return 0;
    /* The quarantine buffer is unused only when opaque_n is zero. While
     * the scene gate is held it can carry the reversible in-RAM snapshot. */
    u->n=(uint8_t)pbx_encode(&s->bank,0,s->active,s->opaque,PBX_CAP);
    u->active=s->active; u->selected=s->cursor;
    u->configured=s->configured; u->changed=s->changed;
    u->exp=s->exp_on_entry; u->dirty=!!pbxf_dirty();
    return u->n!=0;
}
void w_rollback(PbxState *s,const WUndo *u) {
    if (!u->n || !pbx_scenes_ready(s) || s->opaque_n) return;
    if (!pbx_decode(&s->bank,s->opaque,u->n)) {
        s->active=GP50_NONE; s->recovery=1; s->result=PBX_PARTIAL;
        gp50_preset_mark_modified(); return;
    }
    s->configured=u->configured; s->changed=u->changed; s->cursor=u->selected;
    s->exp_on_entry=u->exp;
    if (!s->recovery && s->result!=PBX_PARTIAL && s->result!=PBX_STALE) {
        s->active=u->active; wf_modified(u->dirty);
    } else gp50_preset_mark_modified();
    s->tx_valid=s->tx_page=0;
}
/* The selector and CC104 use this same helper under the component gate.
 * No file, storage or UI operations on this path.
 * Auto mode learns a changed field before leaving. Do not turn an EXP
 * release into a learned value. In that case preserve V's protected recall.
 * A repeated CC is intentionally a no-op for the current live edits. */
uint32_t w_request(PbxState *s,uint32_t action,uint32_t i,uint32_t b,uint32_t p,uint8_t tag) {
    if (action!=PBX_RECALL || !s || i>=3 || i==s->active || b || p || tag || s->active>=3 ||
        !(s->bank.flags&(1u<<i)) || !(s->bank.flags&PBX_AUTO) ||
        s->opaque_n || s->recovery || s->exp_on_entry)
        return pbx_scenes_command(s,action,i,b,p,tag);
    if (!pbxf_dirty()) return pbx_scenes_command(s,PBX_RECALL,i,0,0,0);
    WUndo keep;
    if (!w_backup(s,&keep)) return PBX_CONFLICT;
    uint32_t rc=pbx_scenes_command(s,PBX_CAPTURE,s->active,0,0,0);
    if (!rc) rc=pbx_scenes_command(s,PBX_RECALL,i,0,0,0);
    if (rc) w_rollback(s,&keep);
    return rc;
}
