/* GP-50 1.1.0. A V3 payload consists of a V2 bank (first byte changed
 * to 3), a V2 discriminator, 3 x 5 fixed bytes, then an outer CRC16.
 * Preserve V2 until the first independent model change. */
#include "delay.h"
#include "host.h"
extern uint32_t pbx_read_param(uint32_t,uint32_t,uint16_t *);
extern void pbx_seed(PbxState *);
enum { D=GP50_DLY, MARK=0xd3, EXTRA=18, FAMILY=0x0b000000u };
typedef struct { uint8_t model,mix,lo,hi,feedback; } Delay;
typedef struct { uint8_t mark; Delay slot[3]; } Set;
_Static_assert(sizeof(Set)==16 && sizeof(((PbxState *)0)->seed[GP50_CAB])==16,
               "exact existing scratch row");
_Static_assert(!(PBX_MANAGED & (1u<<GP50_CAB)), "CAB never has an automatic scene parameter");
_Static_assert(_Alignof(Set)==1, "byte layout");
/* No access to CAB hardware. This is a RAM-only seed row in PBx.
 * Its dictionary has no CAB entries, so V2 never references its values.
 * V2 seed writes 0xffff, fresh and quarantined state is zero. The only
 * reseed paths in this version are wrapped below. Use byte copies. */
static unsigned char *row(PbxState *s){return (unsigned char *)s->seed[GP50_CAB];}
static int typed(const PbxState *s){return s && *(const unsigned char *)s->seed[GP50_CAB]==MARK;}
static PbxState *owner(const PbxBank *b){return (PbxState *)((uintptr_t)b - offsetof(PbxState,bank));}
static void fetch(PbxState *s,unsigned i,Delay *v){pbx_copy(v,row(s)+1+5*i,5);}
static void put(PbxState *s,unsigned i,const Delay *v){pbx_copy(row(s)+1+5*i,v,5);}
static int same(const Delay *a,const Delay *b){
    return a->model==b->model && a->mix==b->mix && a->lo==b->lo && a->hi==b->hi && a->feedback==b->feedback;
}
static unsigned duration(const Delay *v){return v->lo+256u*v->hi;}
static unsigned limit(unsigned id){
    if(id==1)return 4000;
    if(id==4)return 500;
    if(id==19)return 780;
    return id==0||id==2||id==11||id==13?1000:0;
}
static int valid(const Delay *v){
    return (v->mix&127)<=100 && v->feedback<=100 && duration(v)>=20 && duration(v)<=limit(v->model);
}
static int core_ok(const PbxBank *b){
    if(!(b->flags&PBX_AUTO) || b->count>35)return 0;
    for(unsigned j=0;j<b->count;j++)if(pbx_model(b->link[j].token)->block==D)return 0;
    return 1;
}
static int set_ok(const PbxBank *b,const Set *set){
    if(!core_ok(b))return 0;
    Delay empty;pbx_copy(&empty,0,5);
    for(unsigned i=0;i<3;i++){
        const Delay *v=&set->slot[i];
        if((b->flags>>i)&1u){if(!valid(v))return 0;}
        else if(!same(v,&empty))return 0;
    }
    return 1;
}
/* Never trust the ID, conversion width or a hidden rhythmic division.
 * The seven supported models use identical public and storage indices.
 * time is always read in ms with Sync explicitly verified off. */
static int id_ok(unsigned id){
    return (id&0xffffff00u)==FAMILY && limit(id&255);
}
static int observe(Delay *v){
    unsigned id=gp50_block_model(D);
    if(!id_ok(id)||gp50_param_count(D)!=5)return 0;
    unsigned t=pbx_token(D,id);
    uint16_t mix,ms,fb,trail;
    if(!t||!pbx_read_param(t,0,&mix)||!pbx_read_param(t,1,&ms)||
       !pbx_read_param(t,2,&fb)||!pbx_read_param(t,4,&trail))return 0;
    ms+=20;
    v->model=id&255;v->mix=mix|(trail<<7);v->lo=ms;v->hi=ms>>8;v->feedback=fb;
    return valid(v)&&gp50_block_model(D)==id;
}
static int stable(Delay *v){
    Delay next;
    return observe(v)&&observe(&next)&&same(v,&next);
}
#ifdef W_HOST
extern unsigned dl_assigned(void);
#else
static unsigned dl_assigned(void){
    const volatile uint32_t *kn=(const volatile uint32_t *)0x2001f410u;
    const volatile gp50_fs_ab_state *fs=(const volatile gp50_fs_ab_state *)0x2001f580u;
    unsigned slot=gp50_preset_number();
    wf_enter();
    unsigned blocked=kn[12]!=slot || fs->owner!=slot || fs->metadata_fault || fs->blocked_mask;
    for(unsigned i=0;i<3;i++)if(kn[4*i]&&kn[4*i+1]==D)blocked=1;
    for(unsigned j=0;j<2;j++)if(fs->binding[j].valid && fs->binding[j].group==D)blocked=1;
    wf_leave();
    return blocked;
}
#endif
static int safe(void){
    gp50_expression exp;
    return gp50_expression_get(0,&exp)==GP50_OK && !(exp.enabled&&exp.block==D) && !dl_assigned();
}
static uint32_t extend(PbxState *s,uint8_t *out,unsigned n,unsigned cap){
    if(!typed(s)||!n)return n;
    if(n+EXTRA>cap||n+EXTRA>PBX_CAP)return 0;
    Set set;
    pbx_copy(&set,row(s),16);
    if(!set_ok(&s->bank,&set))return 0;
    out[0]=3;out[n]=2;
    pbx_copy(out+n+1,set.slot,15);
    pbx_put16(out+n+16,pbx_crc(out,n+16));
    return n+EXTRA;
}
uint32_t dl_encode(const PbxBank *b,const PbxFrame *live,uint32_t i,uint8_t *out,uint32_t cap){
    return extend(owner(b),out,pbx_encode(b,live,i,out,cap),cap);
}
uint32_t dl_decode(PbxBank *bank,const uint8_t *in,uint32_t n){
    PbxState *s=owner(bank);
    if(!n||!in||in[0]!=3){
        if(!pbx_decode(bank,in,n))return 0;
        row(s)[0]=0;
        return 1;
    }
    if(n<8+EXTRA||n>PBX_CAP||in[n-EXTRA]!=2||pbx_crc(in,n-2)!=pbx_le16(in+n-2))return 0;
    unsigned size=n-EXTRA;
    Set set;set.mark=MARK;pbx_copy(set.slot,in+size+1,15);
    if(in!=s->tx)pbx_copy(s->tx,in,size);
    s->tx[0]=2;
    unsigned ok=pbx_decode(bank,s->tx,size);
    s->tx[0]=3;
    if(!ok||!set_ok(bank,&set))return 0;
    pbx_copy(row(s),&set,16);
    return 1;
}
uint32_t dl_post(PbxBank *b,const uint8_t *in,uint32_t n){
    return typed(owner(b)) ? (n>=26 && in[0]==3 && pbx_crc(in,n-2)==pbx_le16(in+n-2)) : pbx_decode(b,in,n);
}
void dl_seed(PbxState *s){
    if(!typed(s)){pbx_seed(s);return;}
    pbx_copy(s->tx,row(s),16);
    pbx_seed(s);pbx_copy(row(s),s->tx,16);s->seedtoken[D]=0;
}
uint32_t dl_verify(PbxState *s){
    if(!typed(s))return 1;
    Delay wanted,live;
    if(s->active>=3)return 0;
    fetch(s,s->active,&wanted);
    return stable(&live)&&same(&wanted,&live);
}
uint32_t dl_event(const gp50_ctx *ctx,const gp50_event *event){
    PbxState *s=pbx_state(ctx);
    unsigned restore=typed(s)&&event&&event->kind==GP50_EVENT_PRESET&&s->waiting;
    if(restore)pbx_copy(s->tx,row(s),16);
    uint32_t ret=pbx_scenes_event(ctx,event);
    if(restore){
        pbx_copy(row(s),s->tx,16);s->seedtoken[D]=0;
        if(!dl_verify(s)){s->active=GP50_NONE;s->result=PBX_MISMATCH;s->recovery=1;}
    }
    return ret;
}
uint32_t dl_save(const gp50_ctx *ctx,uint8_t *out,uint32_t cap){
    PbxState *s=pbx_state(ctx);
    if(!typed(s))return pbx_scenes_save(ctx,out,cap);
    if(!out || !pbx_scenes_ready(s)||!s->configured)return 0;
    return dl_encode(&s->bank,0,pbx_selected(&s->bank),out,cap);
}
/* Legacy private scene protocol has no model field. Decline incompatible
 * edits instead of handing out a writable, incomplete V2 snapshot. */
uint32_t dl_set(const gp50_ctx *ctx,const uint8_t *in,uint32_t n){
    if(typed(pbx_state(ctx)))return GP50_REFUSED;
    return pbx_scenes_set(ctx,in,n);
}
uint32_t dl_get(const gp50_ctx *ctx,uint8_t *out,uint32_t cap){
    return typed(pbx_state(ctx))?0:pbx_scenes_get(ctx,out,cap);
}
/* Promotion runs only inside the explicit SAVE transaction. Rebuild
 * old columns from the loaded values plus V2 deltas, before replacing
 * the chosen slot. The old V2 record remains in the existing undo area. */
static unsigned from_v2(PbxState *s,Delay *out,unsigned scene){
    unsigned old=s->chain[D],t=pbx_token(D,old);
    if(!id_ok(old)||!t||s->seedtoken[D]!=t)return 0;
    uint16_t x[5];pbx_copy(x,s->seed[D],sizeof x);
    /* Missing time means Sync, EXP or unverified limits at load. */
    if(x[1]==PBX_UNKNOWN)return 0;
    for(unsigned j=0;j<s->bank.count;j++){
        PbxBinding *l=&s->bank.link[j];
        if(pbx_model(l->token)->block!=D)continue;
        if(l->token!=t||l->param>=5||l->param==3)return 0;
        x[l->param]=l->value[scene];
    }
    if(x[0]>100 || x[1]>3980 || x[2]>100 || x[4]>1)return 0;
    unsigned ms=x[1]+20u;
    out->model=old&255;out->mix=x[0]|(x[4]<<7);out->lo=ms;out->hi=ms>>8;out->feedback=x[2];
    return valid(out);
}
uint32_t dl_change(PbxState *s){
    Set set;pbx_copy(&set,0,16);set.mark=MARK;
    /* dl_stage runs immediately after z_prepare and validates the live
     * parameters twice, before capture and publication. */
    unsigned live=gp50_block_model(D);
    if(!safe()||!id_ok(live))return 0;
    if(!typed(s)){
        for(unsigned i=0;i<3;i++)
            if((s->bank.flags&(1u<<i))&&!from_v2(s,&set.slot[i],i))return 0;
        unsigned n=0;
        for(unsigned j=0;j<s->bank.count;j++){
            PbxBinding *l=&s->bank.link[j];
            if(pbx_model(l->token)->block==D)continue;
            if(n!=j)pbx_copy(&s->bank.link[n],l,sizeof *l);
            ++n;
        }
        s->bank.count=n;
        if(!set_ok(&s->bank,&set))return 0;
        pbx_copy(row(s),&set,16);
    }
    s->chain[D]=live;s->seedtoken[D]=0;
    s->goal.mask|=1u<<D;
    return pbx_scenes_ready(s);
}
static unsigned fail(PbxState *s,unsigned rc){
    s->tx_valid=s->tx_page=0;s->result=rc;++s->generation;
    return rc;
}
unsigned dl_stage(PbxState *s,unsigned i){
    if(!typed(s))return 1;
    Delay v;
    if(i>=3||!safe()||!stable(&v)||s->chain[D]!=(unsigned)FAMILY+v.model)return 0;
    put(s,i,&v); /* SAVE owns a complete undo until stock acceptance. */
    return 1;
}
/* No switch is attempted while the tempo source is linked to DLY,
 * or while a controller owns part of that block. A model selection
 * is allowed to reset its controls, never another model or a bypass. */
static int identity(PbxState *s,unsigned on){
    if(!pbx_scenes_ready(s)||gp50_block_enabled(D)!=on)return 0;
    for(unsigned b=0;b<GP50_BLOCKS;b++)
        if(b!=D&&(PBX_MANAGED&(1u<<b))&&s->chain[b]!=gp50_block_model(b))return 0;
    return 1;
}
#ifdef W_HOST
static unsigned dl_parameter(unsigned b,unsigned j,unsigned v){return gp50_param_set(b,j,(float)v);}
#else
extern unsigned dl_parameter(unsigned,unsigned,unsigned);
/* Soft-float caller to SDK FP ABI. fmtsr $r2,$fs0 ; fui2s $fs0,$fs0.
 * Input is a checked integer in [0,4000], exactly representable. */
__asm__(".section .text.dl_parameter,\"ax\"\n.align 1\n.global dl_parameter\n"
        ".type dl_parameter,@function\ndl_parameter:\n"
        ".byte 0x6a,0x20,0,9,0x6a,0,0x23,0xc0\nj gp50_param_set\n"
        ".size dl_parameter,.-dl_parameter\n.previous\n");
#endif
static unsigned swap(PbxState *s,const Delay *v,unsigned on){
    unsigned id=FAMILY+v->model;
    if(!valid(v)||!pbx_scenes_ready(s))return PBX_CONFLICT;
    if(!pbx_scenes_ready(s)||gp50_block_model(D)!=id||!safe())return PBX_VERIFY;
    if(gp50_block_enabled(D)!=on && gp50_block_set_enabled(D,on)!=GP50_OK)return PBX_REFUSED;
    Delay cur;
    if(!observe(&cur))return PBX_CONFLICT;
    for(unsigned j=0;j<5;j++){
        if(j==3)continue;
        unsigned value=j==0?(v->mix&127):j==1?duration(v):j==2?v->feedback:v->mix>>7;
        unsigned last=j==0?(cur.mix&127):j==1?duration(&cur):j==2?cur.feedback:cur.mix>>7;
        if(value!=last){
            if(!pbx_scenes_ready(s)||gp50_block_model(D)!=id||
               dl_parameter(D,j,value)!=GP50_OK)return PBX_REFUSED;
        }
    }
    if(!identity(s,on)||!stable(&cur)||!same(v,&cur))return PBX_VERIFY;
    s->chain[D]=id;
    return PBX_OK;
}
/* Exclusive component gate. The private GET header is invalid for V3,
 * remains untouched by pbx_scenes_command, and is not used by SAVE here. */
typedef struct { WUndo undo; Delay prior; uint8_t on; } Restore;
_Static_assert(sizeof(Restore)<=sizeof(((PbxState *)0)->tx_hdr),"recall scratch");
static __attribute__((noinline)) unsigned prepare(PbxState *s,unsigned i){
    Restore x;
    Delay next;
    fetch(s,i,&next);
    if(!valid(&next))return PBX_CONFLICT;
    s->tx_valid=s->tx_page=0;
    s->tx[0]=next.model;
    x.on=gp50_block_enabled(D);
    if(!safe()||!identity(s,x.on)||!stable(&x.prior)||s->chain[D]!=(unsigned)FAMILY+x.prior.model||
       !w_backup(s,&x.undo))return PBX_CONFLICT;
    pbx_copy(s->tx_hdr,&x,sizeof x);s->tx_valid=s->tx_page=0;
    return x.undo.dirty&&!s->exp_on_entry?1:0;
}
static __attribute__((noinline)) unsigned change_to(PbxState *s,unsigned i){
    Delay next;
    fetch(s,i,&next);
    return swap(s,&next,s->tx_hdr[offsetof(Restore,on)]);
}
static __attribute__((noinline)) unsigned conclude(PbxState *s,unsigned rc,unsigned attempted){
    Restore x;
    pbx_copy(&x,s->tx_hdr,sizeof x);
    if(!pbx_scenes_ready(s))return fail(s,PBX_STALE);
    if(!rc){
        put(s,x.undo.active,&x.prior);
        return 0;
    }
    unsigned lost=attempted && (attempted==2 || swap(s,&x.prior,x.on));
    w_rollback(s,&x.undo);
    if(lost||s->recovery){s->active=GP50_NONE;s->recovery=1;rc=PBX_PARTIAL;gp50_preset_mark_modified();}
    return fail(s,rc);
}
/* The original selector enters both admission and the stock DSP message
 * path. Keep it directly under dl_recall, outside all frame/undo helpers. */
static inline __attribute__((always_inline)) int selected(unsigned model){
    unsigned id=FAMILY+model;
    return gp50_block_model(D)==id||gp50_block_select(D,id)==GP50_OK;
}
uint32_t dl_recall(PbxState *s,unsigned op,unsigned i,unsigned b,unsigned p,uint8_t tag){
    (void)op;
    if(b||p||tag)return fail(s,PBX_INVALID);
    if(!pbx_scenes_ready(s)||s->opaque_n||s->recovery||s->active>=3||i>=3)
        return fail(s,PBX_CONFLICT);
    if(!(s->bank.flags&(1u<<i)))return fail(s,PBX_MISSING);
    if(i==s->active)return 0;
    unsigned capture=prepare(s,i);
    if(capture>1)return fail(s,PBX_CONFLICT);
    unsigned rc=capture?pbx_scenes_command(s,PBX_CAPTURE,s->active,0,0,0):0;
    if(rc)return conclude(s,rc,0);
    if(!pbx_scenes_ready(s))return fail(s,PBX_STALE);
    rc=selected(s->tx[0])?change_to(s,i):PBX_REFUSED;
    if(!rc)rc=pbx_scenes_command(s,PBX_RECALL,i,0,0,0);
    if(rc && pbx_scenes_ready(s) && !selected(s->tx_hdr[offsetof(Restore,prior)]))
        return conclude(s,rc,2);
    return conclude(s,rc,1);
}
static __attribute__((noinline)) unsigned preview(PbxState *s){
    Delay v;
    if(!safe()||!stable(&v)||s->chain[D]!=(unsigned)FAMILY+v.model)return 0;
    pbx_copy(s->tx_hdr,&v,5);
    return 1;
}
uint32_t dl_action(PbxState *s,uint32_t op,uint32_t i,uint32_t b,uint32_t p,uint8_t tag){
    if(b||p||tag||(op!=PBX_CAPTURE && op!=PBX_CLEAR))return fail(s,PBX_INVALID);
    if(!pbx_scenes_ready(s)||s->opaque_n||s->recovery||s->active>=3||i>=3)
        return fail(s,PBX_CONFLICT);
    if(op==PBX_CAPTURE&&!preview(s))return fail(s,PBX_CONFLICT);
    unsigned rc=pbx_scenes_command(s,op,i,0,0,0);
    if(!rc)pbx_copy(row(s)+1+5*i,op==PBX_CAPTURE?s->tx_hdr:0,5);
    return rc;
}
#ifdef W_HOST
uint32_t w_request(PbxState *s,uint32_t op,uint32_t i,uint32_t b,uint32_t p,uint8_t tag){
    if(!typed(s))return dl_legacy(s,op,i,b,p,tag);
    if(op==PBX_RECALL)return dl_recall(s,op,i,b,p,tag);
    return dl_action(s,op,i,b,p,tag);
}
#else
/* Tail-dispatch with the six original ABI arguments intact. r15 is the
 * ABI temporary. No hidden stack, no change to gp or return address. */
_Static_assert(offsetof(PbxState,seed[GP50_CAB])==756 && MARK==211 && PBX_RECALL==104,"ABI");
__asm__(".section .text.w_request,\"ax\"\n"
        ".align 1\n.global w_request\n.type w_request,@function\nw_request:\n"
        "beqz $r0,1f\nlbi $r15,[$r0+756]\nbnec $r15,211,1f\n"
        "beqc $r1,104,2f\nj dl_action\n1: j dl_legacy\n2: j dl_recall\n"
        ".size w_request,.-w_request\n.previous\n");
#endif
