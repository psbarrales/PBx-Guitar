/* Z1.1.0z. PBx owns only the encoded record, never a model or a DSP
 * setter. All conversions are under the existing per-feature gate. */
#include "flow.h"
extern void pbx_seed(PbxState *);
extern uint32_t pbx_bound(const PbxBank *,uint32_t,uint32_t);
extern uint32_t pbx_read_param(uint32_t,uint32_t,uint16_t *);
extern uint32_t pbx_observe(const PbxState *,PbxFrame *);
extern uint32_t pbx_equal(const PbxBank *,const PbxFrame *,const PbxFrame *);

/* The regular load path still performs CRC and V1/V2 validation first.
 * PRESET will then seed exactly what was loaded, before any edit. Do not
 * invent three historical volumes. The first real difference promotes
 * shared P-VOL to the existing three-column field through pbx_learn. */
uint32_t z_load(PbxBank *bank,const uint8_t *src,uint32_t len) {
    /* The sole caller is the stock load site immediately after clearing
     * PbxState. Its V1 decoder uses a word transfer for IDs at +9/+17.
     * Place those fields on word boundaries regardless of GPFX offset.
     * Borrow only the invalidated tx scratch, never a local page. */
    _Static_assert((offsetof(PbxState,tx)+9)%4==0 && _Alignof(PbxState)>=4,"V1 alignment");
    unsigned legacy=src && len==26 && *src==1;
    if (legacy) {
        PbxState *s=(PbxState *)((uintptr_t)bank - offsetof(PbxState,bank));
        pbx_copy(s->tx,src,len);
        src=s->tx;
    }
    if (!pbx_decode(bank,src,len)) return 0;
    bank->flags|=PBX_AUTO;
    return 1;
}

/* Between the W undo snapshot and finish there is no recall. The models
 * and goal buffers are recall-only scratch. Save the ten identities and
 * ten seed tokens here. No seed values change before acceptance. */
_Static_assert(sizeof(((PbxState *)0)->models)==sizeof(((PbxState *)0)->chain),"identities");
_Static_assert((unsigned)PBX_BINDINGS>=(unsigned)GP50_BLOCKS,"enough temporary seed indices");
static unsigned changed(PbxState *s,unsigned b) {
    uint32_t id=gp50_block_model(b);
    uint32_t on=gp50_block_enabled(b);
    gp50_expression exp;
    if ((!id && on) || (id && !pbx_token(b,id)) ||
        gp50_expression_get(0,&exp)!=GP50_OK || (exp.enabled && exp.block==b))
        return 0;
    PbxBank *bank=&s->bank;
    unsigned kept=0;
    for (unsigned j=0;j<bank->count;++j) {
        PbxBinding *l=&bank->link[j];
        const PbxModel *model=pbx_model(l->token);
        if (model->block==b) {
            /* Never reinterpret old model indices, discard another block
             * or drop distinct scene values. BASE exists on every bank. */
            if (model->id!=s->chain[b]) return 0;
            for (unsigned i=1;i<3;++i)
                if ((bank->flags&(1u<<i)) && l->value[i]!=l->value[0]) return 0;
        } else {
            if (kept!=j) pbx_copy(&bank->link[kept],l,sizeof *l);
            ++kept;
        }
    }
    bank->count=(uint8_t)kept;
    if (!id) {
        for (unsigned i=1;i<3;++i)
            if ((bank->flags&(1u<<i)) && ((bank->mask[0]^bank->mask[i])&(1u<<b))) return 0;
        for (unsigned i=0;i<3;++i) bank->mask[i]&=(uint16_t)~(1u<<b);
    }
    if (gp50_block_model(b)!=id || gp50_block_enabled(b)!=on) return 0;
    /* Replacement is common. Other scenes keep their bypass choice for
     * a present model. Capture sets only the requested scene's choice. */
    s->chain[b]=id;
    s->seedtoken[b]=0;
    s->goal.mask|=(uint16_t)(1u<<b);
    return 1;
}
unsigned z_prepare(PbxState *s) {
    pbx_copy(s->models,s->chain,sizeof s->chain);
    s->goal.mask=0;
    for (unsigned b=0;b<GP50_BLOCKS;++b) s->goal.v[b]=s->seedtoken[b];
    if (!(s->bank.flags&PBX_AUTO) || s->vol_seed>100) return 0;
    for (unsigned b=0;b<GP50_BLOCKS;++b)
        if ((PBX_MANAGED&(1u<<b)) && s->chain[b]!=gp50_block_model(b) && !changed(s,b)) return 0;
    return pbx_scenes_ready(s);
}
void z_abort(PbxState *s,const WUndo *keep) {
    pbx_copy(s->chain,s->models,sizeof s->chain);
    for (unsigned b=0;b<GP50_BLOCKS;++b) s->seedtoken[b]=(uint8_t)s->goal.v[b];
    w_rollback(s,keep);
}
void z_commit(PbxState *s) {
    /* The new common model now supplies a real initial value for each
     * eligible field, without affecting linked rows in any other block. */
    if (s->goal.mask && pbx_scenes_ready(s)) pbx_seed(s);
}
unsigned z_matches(PbxState *s) {
    if (!pbx_observe(s,&s->check) || !pbx_equal(&s->bank,&s->before,&s->check)) return 0;
    /* Stock may reconcile additional controls between capture and its
     * storage call. Reject a new, unlinked difference as well. Otherwise
     * a late edit could silently leak into all scenes. Only on SAVE. */
    if (!(s->bank.flags&PBX_PVOL) && gp50_pbx_patch_volume_get()!=s->vol_seed) return 0;
    gp50_expression e;
    if (gp50_expression_get(0,&e)!=GP50_OK) return 0;
    for (unsigned b=0;b<GP50_BLOCKS;++b) {
        unsigned token=s->seedtoken[b];
        if (!token) continue;
        for (unsigned p=0;p<8;++p) {
            uint16_t initial=s->seed[b][p],observed;
            if (initial==PBX_UNKNOWN || (e.enabled && e.block==b && e.param==p) ||
                pbx_bound(&s->bank,b,p)) continue;
            if (!pbx_read_param(token,p,&observed) || observed!=initial) return 0;
        }
    }
    return pbx_scenes_ready(s);
}

/* The stock submitter consumes the published GPFX cache. Check those
 * bytes as well as the feature's own scratch, after the stock reconcile
 * callback and before touching the original slot or the queue. */
static unsigned same_field(const uint8_t *p,unsigned n,const char *name,unsigned k,
                           const uint8_t *data) {
    if (!n) return 1;
    if (p[0]!=k || p[1]!=n) return 0;
    for (unsigned j=0;j<k;++j) if (p[2+j]!=(uint8_t)name[j]) return 0;
    for (unsigned j=0;j<n;++j) if (p[2+k+j]!=data[j]) return 0;
    return 1;
}
unsigned z_cache(const PbxState *s,const WPrompt *v) {
    unsigned a=v->sizes&3u,b=v->sizes>>2,n=v->n;
    unsigned end_a=a?10+a:0,end_b=end_a+(b?12+b:0);
    if (b>2 || n>PBX_CAP || (s->opaque_n ? n!=s->opaque_n : (!!n!=!!s->configured)) ||
        WRAM->save_used!=end_b+(n?12+n:0)) return 0;
    const uint8_t *p=WRAM->save_records;
    return same_field(p,a,"auto_wah",8,v->extra) &&
        same_field(p+end_a,b,"pbx_layout",10,v->extra+3) &&
        same_field(p+end_b,n,"pbx_scenes",10,s->opaque_n?s->opaque:s->tx);
}
