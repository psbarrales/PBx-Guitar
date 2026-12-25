/* GP-50 application callback only, behind the untouched CC104 validator.
 * The public MIDI API still accepts the same values. The event reaching
 * this private helper is already decoded. Reuse the original feature
 * lookup, owner/epoch checks and gate, then enter the W transaction once.
 * No change to any transport, channel filters or MIDI controller table. */
#include "flow.h"
#ifdef W_HOST
extern const gp50_feature_entry *x_take(void);
#define pfw_take x_take
#else
extern const gp50_feature_entry *pfw_take(void);
#endif
uint32_t gp50_pbx_dispatch(uint32_t value) {
    if (value>=PBX_SCENES || WRAM->preset_loads!=WRAM->preset_seen || !WRAM->save_owner) return 1;
    unsigned window=wf_window()&255u;
    if (window!=3 && window!=4) return 1;
    const gp50_feature_entry *f=pfw_take();
    if (!f) return 1;
    PbxState *s=pbx_state(&f->ctx);
    unsigned result=(f==WF && s)?w_request(s,PBX_RECALL,value,0,0,0):PBX_STALE;
    wf_release(f);
    return result!=PBX_OK;
}
