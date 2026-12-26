/* GP-50 1.1.0. A V3 payload consists of a V2 bank (first byte changed
 * to 3, 4 or 5), a V2 discriminator, 3 x 5 fixed bytes, then an outer CRC16.
 * Preserve V2 until the first independent model or clock change. */
#include "delay.h"
#include "host.h"
extern uint32_t pbx_read_param(uint32_t,uint32_t,uint16_t *);
extern void pbx_seed(PbxState *);
enum { D=GP50_DLY, MARK=0xd3, EXTRA=18, FAMILY=0x0b000000u, SLAP=5, SLAP_ID=FAMILY+SLAP };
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
static inline __attribute__((always_inline)) unsigned limit(unsigned id){
    if(id==1)return 4000;
    if(id==4)return 500;
    if(id==SLAP)return 300;
    if(id==19)return 780;
    return id==0||id==2||id==11||id==13?1000:0;
}
/* V3 requires bit 7 clear. V4 carries at least one Sync column.
 * Never reinterpret a malformed legacy millisecond value as a note. */
static unsigned synced(const Delay *v){return v->feedback>>7;}
static unsigned version(const Set *v){
    for(unsigned i=0;i<3;i++)if(v->slot[i].model==SLAP)return 5;
    return 3+(synced(v->slot)|synced(v->slot+1)|synced(v->slot+2));
}
static int valid(const Delay *v){
    return (v->mix&127)<=100 && (v->feedback&127)<=100 && limit(v->model) &&
           (synced(v)?v->model!=SLAP && duration(v)<=10:duration(v)>=20 && duration(v)<=limit(v->model));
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
 * Slapback exposes Trail at public 3 (storage 4), with no Sync.
 * All other admitted models expose Sync at 3 and Trail at 4.
 * Read Time only under the verified range of the current Sync state. */
static int id_ok(unsigned id){
    return (id&0xffffff00u)==FAMILY && limit(id&255);
}
typedef union {float f;uint32_t bits;} Raw;
static unsigned slot_three(void){
    Raw x;
    if(gp50_param_get(D,3,&x.f)==GP50_OK){
        if(!x.bits)return 0;
        if(x.bits==0x3f800000u)return 1;
    }
    return 2;
}
/* Exact SDK float values only. No BPM conversion or guessed default. */
static __attribute__((noinline)) unsigned division(void){
    static const uint32_t notes[]={0,0x3f800000,0x40000000,0x40400000,0x40800000,
        0x40a00000,0x40c00000,0x40e00000,0x41000000,0x41100000,0x41200000};
    Raw lo,hi,step,x;
    if(gp50_param_range(D,1,&lo.f,&hi.f,&step.f)==GP50_OK &&
       !lo.bits&&hi.bits==notes[10]&&step.bits==notes[1]&&gp50_param_get(D,1,&x.f)==GP50_OK)
        for(unsigned i=0;i<=10;i++)if(x.bits==notes[i])return i;
    return PBX_UNKNOWN;
}
static __attribute__((noinline)) unsigned trail_range(void){
    Raw lo,hi,step;
    return gp50_param_range(D,3,&lo.f,&hi.f,&step.f)==GP50_OK &&
           !lo.bits&&hi.bits==0x3f800000u&&step.bits==hi.bits;
}
static int observe(Delay *v){
    unsigned id=gp50_block_model(D);
    if(!id_ok(id)||gp50_param_count(D)!=(id==SLAP_ID?4u:5u))return 0;
    unsigned t=pbx_token(D,id);
    uint16_t value;
    if(!t||!pbx_read_param(t,0,&value))return 0;
    v->model=id&255;v->mix=value;
    if(!pbx_read_param(t,2,&value))return 0;
    v->feedback=value;
    unsigned link=slot_three();
    if(link>1)return 0;
    if(id==SLAP_ID){
        if(!trail_range())return 0;
        value=link;
    }else{
        v->feedback|=link<<7;
        if(!pbx_read_param(t,4,&value))return 0;
    }
    v->mix|=value<<7;
    if(synced(v))value=division();
    else {
        if(!pbx_read_param(t,1,&value))return 0;
        value+=20;
    }
    v->lo=value;v->hi=value>>8;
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
    unsigned blocked=(kn[12]!=slot || fs->owner!=slot || fs->metadata_fault || fs->blocked_mask)?DR_OWNER:0;
    for(unsigned i=0;i<3;i++)if(!blocked&&kn[4*i]&&kn[4*i+1]==D)blocked=DR_KNOB;
    for(unsigned j=0;j<2;j++)if(!blocked&&fs->binding[j].valid && fs->binding[j].group==D)blocked=DR_FOOT;
    wf_leave();
    return blocked;
}
#endif
/* Report the first failing precondition at the check itself. No second
 * inspection of mutable assignments after returning to the LCD. */
static unsigned guard_reason(void){
    gp50_expression exp;
    if(gp50_expression_get(0,&exp)!=GP50_OK)return DR_OWNER;
    if(exp.enabled&&exp.block==D)return DR_EXP;
    return dl_assigned();
}
static int safe(void){return !guard_reason();}
static unsigned decline(unsigned why){
    /* n is not a length until publication. Diagnostic only on this
     * refused path. Never touch the prompt during a regular recall. */
    if(wp()->phase==W_CHECK)wp()->n=(uint8_t)why;
    return 0;
}
static uint32_t extend(PbxState *s,uint8_t *out,unsigned n,unsigned cap){
    if(!typed(s)||!n)return n;
    if(n+EXTRA>cap||n+EXTRA>PBX_CAP)return 0;
    Set set;
    pbx_copy(&set,row(s),16);
    if(!set_ok(&s->bank,&set))return 0;
    out[0]=version(&set);out[n]=2;
    pbx_copy(out+n+1,set.slot,15);
    pbx_put16(out+n+16,pbx_crc(out,n+16));
    return n+EXTRA;
}
uint32_t dl_encode(const PbxBank *b,const PbxFrame *live,uint32_t i,uint8_t *out,uint32_t cap){
    return extend(owner(b),out,pbx_encode(b,live,i,out,cap),cap);
}
uint32_t dl_decode(PbxBank *bank,const uint8_t *in,uint32_t n){
    PbxState *s=owner(bank);
    if(!n||!in||(in[0]!=3&&in[0]!=4&&in[0]!=5)){
        if(!pbx_decode(bank,in,n))return 0;
        row(s)[0]=0;
        return 1;
    }
    if(n<8+EXTRA||n>PBX_CAP||in[n-EXTRA]!=2||pbx_crc(in,n-2)!=pbx_le16(in+n-2))return 0;
    unsigned size=n-EXTRA;
    Set set;set.mark=MARK;pbx_copy(set.slot,in+size+1,15);
    unsigned fmt=in[0];
    if(fmt!=version(&set))return 0;
    if(in!=s->tx)pbx_copy(s->tx,in,size);
    s->tx[0]=2;
    unsigned ok=pbx_decode(bank,s->tx,size);
    s->tx[0]=fmt;
    if(!ok||!set_ok(bank,&set))return 0;
    pbx_copy(row(s),&set,16);
    return 1;
}
uint32_t dl_post(PbxBank *b,const uint8_t *in,uint32_t n){
    return typed(owner(b)) ? (n>=26 && (in[0]==3||in[0]==4||in[0]==5) && pbx_crc(in,n-2)==pbx_le16(in+n-2)) : pbx_decode(b,in,n);
}
/* V2 has no synchronized Time row. Cache the original division in an
 * unused RAM word only, before the first user edit. Never infer it from
 * the target. NS has no dictionary entry and owns no automatic rows. */
_Static_assert(!(PBX_MANAGED & (1u<<GP50_NS)), "NS must remain unmanaged");
enum { NOTE_TAG=0x6b00, TRAIL_TAG=0x6c00 };
static unsigned original(PbxState *s){
    unsigned n=s->seed[GP50_NS][0]-NOTE_TAG;
    return !s->seedtoken[GP50_NS] && n<=10?n:PBX_UNKNOWN;
}
static __attribute__((noinline)) void remember(PbxState *s){
    Delay v;
    /* V2 intentionally has no row for non-identity slot mappings.
     * Keep the pre-edit Trail here only after stable PRESET observation. */
    if(s->chain[D]==SLAP_ID){
        if(!s->seedtoken[GP50_NS] && s->seedtoken[D] && stable(&v) && v.model==SLAP)
            s->seed[GP50_NS][0]=TRAIL_TAG+(v.mix>>7);
        return;
    }
    if(!s->seedtoken[GP50_NS] && s->seed[D][1]==PBX_UNKNOWN &&
       !s->exp_on_entry && s->seedtoken[D] && stable(&v) && synced(&v) &&
       s->chain[D]==(unsigned)FAMILY+v.model)s->seed[GP50_NS][0]=NOTE_TAG+duration(&v);
}
static __attribute__((noinline)) unsigned different(PbxState *s){
    if(!id_ok(s->chain[D])||s->exp_on_entry||!s->seedtoken[D])return 0;
    if(s->chain[D]==SLAP_ID){
        unsigned trail=s->seed[GP50_NS][0]-TRAIL_TAG;
        return trail>1 || slot_three()!=trail;
    }
    if(s->seed[D][1]!=PBX_UNKNOWN)return slot_three()!=0;
    unsigned n=original(s);
    return n<=10 && (slot_three()!=1 || division()!=n);
}
void dl_seed(PbxState *s){
    if(!typed(s)){pbx_seed(s);remember(s);return;}
    pbx_copy(s->tx,row(s),16);
    pbx_seed(s);pbx_copy(row(s),s->tx,16);s->seedtoken[D]=0;
}
uint32_t dl_verify(PbxState *s){
    if(!typed(s)){
        /* V2 cannot see a Trail change during stock reconciliation. */
        if(s->chain[D]!=SLAP_ID||!s->seedtoken[D])return 1;
        unsigned trail=s->seed[GP50_NS][0]-TRAIL_TAG;
        return trail<=1 && slot_three()==trail;
    }
    Delay wanted,live;
    if(s->active>=3)return 0;
    fetch(s,s->active,&wanted);
    return stable(&live)&&same(&wanted,&live);
}
static unsigned shared(PbxState *);
uint32_t dl_event(const gp50_ctx *ctx,const gp50_event *event){
    PbxState *s=pbx_state(ctx);
    unsigned restore=typed(s)&&event&&event->kind==GP50_EVENT_PRESET&&s->waiting;
    if(restore)pbx_copy(s->tx,row(s),16);
    uint32_t ret=pbx_scenes_event(ctx,event);
    if(restore){
        pbx_copy(row(s),s->tx,16);s->seedtoken[D]=0;
        if(!dl_verify(s)){s->active=GP50_NONE;s->result=PBX_MISMATCH;s->recovery=1;}
        else if(!s->recovery && pbx_scenes_ready(s)) (void)shared(s);
    }
    else if(s&&event&&event->kind==GP50_EVENT_PRESET&&pbx_scenes_ready(s)&&
            !typed(s)&&!s->opaque_n&&(s->bank.flags&PBX_AUTO))remember(s);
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
/* SAVE or a reversible in-RAM recall may promote the working bank. Rebuild
 * old columns from the loaded values plus V2 deltas, before replacing
 * the chosen slot. The old V2 record remains in the existing undo area. */
static unsigned from_v2(PbxState *s,Delay *out,unsigned scene){
    unsigned old=s->chain[D],t=pbx_token(D,old);
    if(!id_ok(old)||!t||s->seedtoken[D]!=t)return 0;
    uint16_t x[5];pbx_copy(x,s->seed[D],sizeof x);
    if(old==SLAP_ID){
        unsigned trail=s->seed[GP50_NS][0]-TRAIL_TAG;
        if(s->seedtoken[GP50_NS]||trail>1||x[1]==PBX_UNKNOWN)return 0;
        x[4]=trail;
    }
    /* Missing time means Sync, EXP or unverified limits at load. */
    unsigned sync=x[1]==PBX_UNKNOWN;
    if(sync && (x[1]=original(s))>10)return 0;
    for(unsigned j=0;j<s->bank.count;j++){
        PbxBinding *l=&s->bank.link[j];
        if(pbx_model(l->token)->block!=D)continue;
        if(l->token!=t||l->param>=(old==SLAP_ID?3:5)||l->param==3||(sync&&l->param==1))return 0;
        x[l->param]=l->value[scene];
    }
    if(x[0]>100 || x[1]>3980 || x[2]>100 || x[4]>1)return 0;
    unsigned ms=sync?x[1]:x[1]+20u;
    out->model=old&255;out->mix=x[0]|(x[4]<<7);out->lo=ms;out->hi=ms>>8;out->feedback=x[2]|(sync<<7);
    return valid(out);
}
uint32_t dl_change(PbxState *s){
    Set set;pbx_copy(&set,0,16);set.mark=MARK;
    /* dl_stage runs immediately after z_prepare and validates the live
     * parameters twice, before capture and publication. */
    unsigned live=gp50_block_model(D);
    unsigned reason=guard_reason();
    if(reason)return decline(reason);
    if(!id_ok(live))return decline(DR_TARGET);
    if(!typed(s)&&!id_ok(s->chain[D]))return decline(DR_SOURCE);
    if(!typed(s)&&s->seed[D][1]==PBX_UNKNOWN&&original(s)>10)return decline(DR_SEED);
    if(!typed(s)){
        for(unsigned i=0;i<3;i++)
            if((s->bank.flags&(1u<<i))&&!from_v2(s,&set.slot[i],i))return decline(DR_ROWS);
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
unsigned dl_incompatible(PbxState *s){
    return s->chain[D]!=gp50_block_model(D) || (!typed(s)&&different(s));
}
static unsigned fail(PbxState *s,unsigned rc){
    s->tx_valid=s->tx_page=0;s->result=rc;++s->generation;
    return rc;
}
/* If every present slot already uses the live model, no model switch
 * is needed. Convert all four DLY columns to checked V2 rows before
 * capture. Only after verified preset load or inside the SAVE undo.
 * Raw decoding and rollback preserve the original record type.
 * Even equal rows stay explicit: a live edit may differ from every slot.
 * V2 observes the SDK ranges, Sync, and EXP ownership before publication. */
static __attribute__((noinline)) unsigned shared(PbxState *s){
    PbxBank *b=&s->bank;
    unsigned id=s->chain[D],token=pbx_token(D,id);
    if(id==SLAP_ID||!id_ok(id)||!token||id!=gp50_block_model(D)||!core_ok(b))return 0;
    _Static_assert(PBX_BINDINGS>=35+4,"V2 row capacity");
    for(unsigned i=0;i<3;i++){
        Delay v;
        fetch(s,i,&v);
        unsigned present=b->flags&(1u<<i);
        if(present&&(synced(&v)||!valid(&v)||id!=(unsigned)FAMILY+v.model))return 0;
        for(unsigned j=0;j<4;j++){
            PbxBinding *l=&b->link[b->count+j];
            l->token=token;l->param=j==3?4:j;
            l->value[i]=!present?0:j==0?(v.mix&127):j==1?duration(&v)-20u:
                        j==2?v.feedback:v.mix>>7;
        }
    }
    b->count+=4;
    row(s)[0]=0;
    s->seedtoken[D]=token;
    s->goal.mask|=1u<<D;
    return 1;
}
unsigned dl_stage(PbxState *s,unsigned i){
    if(!typed(s)){
        if(!different(s))return 1;
        if(!dl_change(s))return 0;
    }
    Delay v;
    if(i>=3||!stable(&v)||s->chain[D]!=(unsigned)FAMILY+v.model){
        union {float f;uint32_t bits;} sync;
        if(id_ok(gp50_block_model(D))&&gp50_param_count(D)==5 &&
           gp50_param_get(D,3,&sync.f)==GP50_OK && sync.bits==0x3f800000u)
            return decline(DR_SYNC);
        return decline(DR_READ);
    }
    if(!synced(&v)&&shared(s))return 1;
    unsigned reason=guard_reason();
    if(reason)return decline(reason);
    put(s,i,&v); /* SAVE owns a complete undo until stock acceptance. */
    (void)shared(s); /* Replacing the last distinct model can also converge. */
    return 1;
}
/* No switch is attempted while a controller owns part of that block. A model selection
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
    /* The native Sync setter resets Time. Select it before reading the
     * new default, then restore the exact saved value in that domain. */
    unsigned link=id==SLAP_ID?0:slot_three();
    if(link>1)return PBX_CONFLICT;
    if(link!=synced(v)&&dl_parameter(D,3,synced(v))!=GP50_OK)return PBX_REFUSED;
    Delay cur;
    if(!observe(&cur)||synced(&cur)!=synced(v))return PBX_CONFLICT;
    for(unsigned j=0;j<5;j++){
        if(j==3)continue;
        unsigned value=j==0?(v->mix&127):j==1?duration(v):j==2?(v->feedback&127):v->mix>>7;
        unsigned last=j==0?(cur.mix&127):j==1?duration(&cur):j==2?(cur.feedback&127):cur.mix>>7;
        if(value!=last){
            if(!pbx_scenes_ready(s)||gp50_block_model(D)!=id||
               dl_parameter(D,j==4&&id==SLAP_ID?3:j,value)!=GP50_OK)return PBX_REFUSED;
        }
    }
    if(!identity(s,on)||!stable(&cur)||!same(v,&cur))return PBX_VERIFY;
    s->chain[D]=id;
    return PBX_OK;
}
/* The component gate excludes concurrent SAVE. Invalidate private GET
 * before borrowing its header. pbx_scenes_command leaves the bytes alone. */
typedef struct { WUndo undo; Delay prior; uint8_t on,old,token; } Restore;
_Static_assert(sizeof(Restore)<=sizeof(((PbxState *)0)->tx_hdr),"recall scratch");
enum { SWAP_DIRECT, SWAP_CAPTURE, SHARED_DIRECT, SHARED_CAPTURE, NO_RECALL };
static __attribute__((noinline)) unsigned prepare(PbxState *s,unsigned i){
    Restore x;
    /* A shared model never enters the model swap or assignment guards.
     * Keep the normal V2 capture and rollback for dirty parameters. */
    if(!typed(s)&&s->chain[D]==gp50_block_model(D)&&!different(s)){
        if(!pbxf_dirty()||s->exp_on_entry||!(s->bank.flags&PBX_AUTO))return SHARED_DIRECT;
        if(!w_backup(s,&x.undo))return NO_RECALL;
        s->tx_valid=s->tx_page=0;
        pbx_copy(s->tx_hdr,&x.undo,sizeof x.undo);
        return SHARED_CAPTURE;
    }
    /* Keep the bank identity separate from the live unsaved draft.
     * A failed transition must restore both, even on the first V2 swap. */
    if(!id_ok(s->chain[D]))return NO_RECALL;
    if(typed(s)){
        Delay target;
        fetch(s,i,&target);
        if(!valid(&target))return NO_RECALL;
    }
    x.old=s->chain[D]&255;x.token=s->seedtoken[D];
    x.on=gp50_block_enabled(D);
    if(!safe()||!identity(s,x.on)||!stable(&x.prior)||!w_backup(s,&x.undo))
        return NO_RECALL;
    unsigned changed=!typed(s)||x.old!=x.prior.model;
    if(changed){
        if(s->exp_on_entry || !(s->bank.flags&PBX_AUTO) || !dl_change(s) ||
           s->chain[D]!=(unsigned)FAMILY+x.prior.model){
            if(pbx_scenes_ready(s)){
                s->chain[D]=FAMILY+x.old;s->seedtoken[D]=x.token;
                w_rollback(s,&x.undo);
            }
            return NO_RECALL;
        }
    }
    /* Only validated records or a complete from_v2 set reach here. */
    s->tx_valid=s->tx_page=0;
    s->tx[0]=row(s)[1+5*i];
    pbx_copy(s->tx_hdr,&x,sizeof x);
    return (changed||x.undo.dirty)&&!s->exp_on_entry?SWAP_CAPTURE:SWAP_DIRECT;
}
static __attribute__((noinline)) unsigned change_to(PbxState *s,unsigned i){
    Delay next;
    fetch(s,i,&next);
    return swap(s,&next,s->tx_hdr[offsetof(Restore,on)]);
}
static __attribute__((noinline)) unsigned conclude(PbxState *s,unsigned rc,unsigned attempted){
    Restore x;
    if(!typed(s)){
        pbx_copy(&x.undo,s->tx_hdr,sizeof x.undo);
        if(rc)w_rollback(s,&x.undo);
        return rc;
    }
    pbx_copy(&x,s->tx_hdr,sizeof x);
    if(!pbx_scenes_ready(s))return fail(s,PBX_STALE);
    if(!rc){
        put(s,x.undo.active,&x.prior);
        return 0;
    }
    unsigned lost=attempted && (attempted==2 || swap(s,&x.prior,x.on));
    if(!pbx_scenes_ready(s))return fail(s,PBX_STALE);
    s->chain[D]=FAMILY+x.old;s->seedtoken[D]=x.token;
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
    /* Preserve the V2 command notification for an absent or repeated CC. */
    if(!typed(s)&&(!(s->bank.flags&(1u<<i))||i==s->active))
        return pbx_scenes_command(s,PBX_RECALL,i,0,0,0);
    if(!(s->bank.flags&(1u<<i)))return fail(s,PBX_MISSING);
    if(i==s->active)return 0;
    unsigned mode=prepare(s,i);
    if(mode==NO_RECALL)return fail(s,PBX_CONFLICT);
    if(mode==SHARED_DIRECT)return pbx_scenes_command(s,PBX_RECALL,i,0,0,0);
    unsigned rc=mode==SWAP_DIRECT?0:pbx_scenes_command(s,PBX_CAPTURE,s->active,0,0,0);
    if(rc)return conclude(s,rc,0);
    if(!pbx_scenes_ready(s))return fail(s,PBX_STALE);
    if(mode==SHARED_CAPTURE)return conclude(s,pbx_scenes_command(s,PBX_RECALL,i,0,0,0),0);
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
    if(s&&op==PBX_RECALL)return dl_recall(s,op,i,b,p,tag);
    if(!typed(s))return pbx_scenes_command(s,op,i,b,p,tag);
    return dl_action(s,op,i,b,p,tag);
}
#else
/* Tail-dispatch with the six original ABI arguments intact. r15 is the
 * ABI temporary. No hidden stack, no change to gp or return address. */
_Static_assert(offsetof(PbxState,seed[GP50_CAB])==756 && MARK==211 && PBX_RECALL==104,"ABI");
__asm__(".section .text.w_request,\"ax\"\n"
        ".align 1\n.global w_request\n.type w_request,@function\nw_request:\n"
        "beqz $r0,1f\nbeqc $r1,104,2f\nlbi $r15,[$r0+756]\nbnec $r15,211,1f\n"
        "j dl_action\n1: j pbx_scenes_command\n2: j dl_recall\n"
        ".size w_request,.-w_request\n.previous\n");
#endif
