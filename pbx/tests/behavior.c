/* Synthetic ABI 3 services. Only the scene/control code and the inherited public model dictionary
 * are under test. No device access, framework addresses, user bank or captured packets. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "control.h"

static unsigned source, writes, reject_clock, slot = 6;
static PbxState state;
static const gp50_ctx ctx = {&state, sizeof state};
static gp50_expression exp_state;
static unsigned mask = 1u << GP50_DST, refusal = 100, volume = 45, changes;
static const unsigned models[10] = {[GP50_DST]=0x03000000, [GP50_DLY]=0x0b000000};
static float param[10][4] = {[GP50_DST]={32,41,68}, [GP50_DLY]={19,250,22,0}};

uint32_t gp50_millis(void) { return 7; }
uint32_t gp50_preset_number(void) { return slot; }
void gp50_preset_mark_modified(void) { ++changes; }
uint32_t gp50_pbx_display(uint32_t command) { (void)command; return 0; }
void gp50_pbx_notice(uint32_t value) { (void)value; }
uint32_t gp50_pbx_patch_volume_get(void) { return volume; }
uint32_t gp50_pbx_patch_volume_set(uint32_t v) { volume=v; return GP50_OK; }
uint32_t gp50_block_model(uint32_t b) { assert(b<10); return models[b]; }
uint32_t gp50_block_enabled(uint32_t b) { assert(b<10); return (mask >> b)&1; }
uint32_t gp50_block_model_count(uint32_t b) { return !!models[b]; }
uint32_t gp50_block_model_at(uint32_t b,uint32_t i) { assert(!i); return models[b]; }
uint32_t gp50_block_set_enabled(uint32_t b,uint32_t on) {
    assert(b==GP50_DST || b==GP50_DLY);
    if (on && b==refusal) return GP50_REFUSED;
    mask = (mask & ~(1u<<b)) | (on<<b);
    return GP50_OK;
}
uint32_t gp50_param_count(uint32_t b) { return b==GP50_DST ? 3u : b==GP50_DLY ? 4u : 0u; }
uint32_t gp50_param_name(uint32_t b,uint32_t p,char *s,uint32_t n) {
    (void)b; (void)p; (void)s; (void)n; return 0;
}
uint32_t gp50_param_range(uint32_t b,uint32_t p,float *lo,float *hi,float *step) {
    assert(p<gp50_param_count(b));
    *lo=b==GP50_DLY && p==1 ? 20.f : 0.f;
    *hi=b==GP50_DLY && p==1 ? 1000.f : p==3 ? 1.f : 100.f;
    *step=1.f;
    return GP50_OK;
}
uint32_t gp50_param_get(uint32_t b,uint32_t p,float *v) {
    assert(p<gp50_param_count(b)); *v=param[b][p]; return GP50_OK;
}
uint32_t gp50_param_set(uint32_t b,uint32_t p,float v) {
    assert(p<gp50_param_count(b));
    assert(!(exp_state.enabled && exp_state.block==b && exp_state.param==p));
    param[b][p]=v; return GP50_OK;
}
uint32_t gp50_expression_get(uint32_t pedal,gp50_expression *out) {
    assert(!pedal); *out=exp_state; return GP50_OK;
}
uint32_t y_clock_source(void) { return source; }
void b_clock_set(uint32_t value) {
    assert(value<=4); ++writes;
    if (!reject_clock) source=value;
}
void clock_commit(gp50_pbx_ui *);

static void load_record(const uint8_t *record, unsigned n) {
    const gp50_event event = {.kind=GP50_EVENT_PRESET, .index=slot};
    pbx_scenes_load(&ctx,record,n);
    assert(pbx_scenes_event(&ctx,&event)==GP50_PASS);
    assert(pbx_scenes_ready(&state));
}
static unsigned command(unsigned action,unsigned index) {
    return pbx_scenes_command(&state,action,index,0,0,0);
}
static void settings(void) {
    for (unsigned initial=0;initial<=5;++initial) {
        source=initial; writes=0;
        gp50_pbx_ui u={.valid=1,.number=slot,.active=0,.page=P_TOOLS};
        assert(pbxf_input(&u,&state,P_K2,1)==1 && u.scene==0);
        assert(pbxf_input(&u,&state,P_K3,1)==1 && u.scene==0);
        for (int i=0;i<4;++i) pbxf_input(&u,&state,P_K1,+1);
        assert(u.scene==2 && !u.selection);
        pbxf_input(&u,&state,P_K1,-1);
        assert(u.scene==1 && state.active==0);
        pbxf_input(&u,&state,P_TURN,1); pbxf_input(&u,&state,P_OK,0);
        assert(u.page==P_OPTIONS);
        pbxf_input(&u,&state,P_TURN,1); pbxf_input(&u,&state,P_OK,0);
        assert(u.page==P_MIDI && u.selection==initial && !writes);
        pbxf_input(&u,&state,P_TURN,-1); pbxf_input(&u,&state,P_BACK,0);
        assert(u.page==P_OPTIONS && source==initial && !writes);
        pbxf_input(&u,&state,P_OK,0);
        for (int i=0;i<5;++i) pbxf_input(&u,&state,P_TURN,-1);
        assert(pbxf_input(&u,&state,P_OK,0)==(P_REQUEST|0xfeu));
        assert(!writes);
        clock_commit(&u);
        if (initial==5) { assert(source==5 && !writes); continue; }
        assert(source==0 && writes==(initial!=0) && u.page==P_OPTIONS);
        clock_commit(&u);
        assert(writes==(initial!=0));
        pbxf_input(&u,&state,P_OK,0); pbxf_input(&u,&state,P_TURN,1);
        source=3; unsigned before=writes;
        clock_commit(&u); assert(writes==before && source==3 && u.status==3);
        pbxf_input(&u,&state,P_BACK,0); pbxf_input(&u,&state,P_OK,0);
        pbxf_input(&u,&state,P_TURN,1);
        reject_clock=1; clock_commit(&u); reject_clock=0;
        assert(u.page==P_MIDI && u.message==PX_VERIFY && source==3);
    }
    puts("PASS K1 preview, K2/K3 isolation, clock 0-4, invalid, cancel, readback and stale preview");
}
static void scenes(void) {
    uint8_t record[PBX_CAP], copy[PBX_CAP];
    PbxBank decoded;
    assert(state.active==0 && state.bank.count==0);
    assert(command(PBX_CAPTURE,0)==PBX_OK);
    mask=1u<<GP50_DLY; volume=63;
    param[GP50_DST][0]=77; param[GP50_DST][2]=73;
    param[GP50_DLY][0]=39; param[GP50_DLY][1]=590; param[GP50_DLY][2]=44;
    assert(command(PBX_CAPTURE,2)==PBX_OK && state.active==2);
    assert(state.bank.count==5 && (state.bank.flags & PBX_PVOL));
    unsigned n=pbx_scenes_save(&ctx,record,sizeof record);
    assert(n>0 && n<=PBX_CAP && pbx_decode(&decoded,record,n));
    assert(!pbx_scenes_save(&ctx,copy,n-1));
    load_record(record,n);
    assert(state.active==2 && state.bank.count==5);
    PbxRoutes routes={{0,2,PBX_DISABLED}};
    assert(pbx_scenes_midi(&ctx,&routes,PBX_TRS,0xb0,104,0)==PBX_PASS_CC);
    assert(pbx_scenes_midi(&ctx,&routes,PBX_BT,0xb1,104,0)==PBX_PASS_CC);
    assert(pbx_scenes_midi(&ctx,&routes,PBX_USB,0xb0,73,0)==PBX_PASS_CC);
    assert(pbx_scenes_midi(&ctx,&routes,PBX_USB,0xb0,104,3)==PBX_CC_REJECTED);
    assert(pbx_scenes_midi(&ctx,&routes,PBX_TRS,0xb1,104,0)==PBX_CC_APPLIED);
    assert(state.active==0 && mask==(1u<<GP50_DST) && volume==45 && param[GP50_DST][0]==32);
    assert(param[GP50_DLY][0]==19 && param[GP50_DLY][1]==250 && param[GP50_DLY][2]==22);
    refusal=GP50_DLY;
    assert(pbx_scenes_cc(&ctx,104,2)==PBX_CC_REJECTED);
    assert(state.active==0 && mask==(1u<<GP50_DST) && volume==45 && param[GP50_DST][0]==32);
    refusal=100;
    assert(pbx_scenes_midi(&ctx,&routes,PBX_USB,0xbf,104,2)==PBX_CC_APPLIED);
    assert(state.active==2 && mask==(1u<<GP50_DLY) && volume==63 && param[GP50_DST][0]==77);
    assert(param[GP50_DLY][0]==39 && param[GP50_DLY][1]==590 && param[GP50_DLY][2]==44);
    exp_state=(gp50_expression){.enabled=1,.block=GP50_DLY,.param=0};
    param[GP50_DLY][0]=89;
    /* BASE would bypass the EXP-owned block. B refuses the whole transition. */
    assert(pbx_scenes_cc(&ctx,104,0)==PBX_CC_REJECTED && state.active==2 && volume==63);
    assert(param[GP50_DLY][0]==89 && mask==(1u<<GP50_DLY));
    volume=55;
    assert(command(PBX_CAPTURE,1)==PBX_OK);
    assert(pbx_scenes_cc(&ctx,104,2)==PBX_CC_APPLIED && param[GP50_DLY][0]==89 && volume==63);
    param[GP50_DLY][0]=78;
    assert(pbx_scenes_cc(&ctx,104,1)==PBX_CC_APPLIED && param[GP50_DLY][0]==78 && volume==55);
    exp_state.enabled=0;
    for (unsigned i=0;i<8*n;++i) {
        memcpy(copy,record,n); copy[i/8]^=1u<<(i%8);
        assert(!pbx_decode(&decoded,copy,n));
    }
    load_record(copy,n);
    assert(state.opaque_n==n && pbx_scenes_cc(&ctx,104,0)==PBX_CC_REJECTED);
    assert(pbx_scenes_save(&ctx,record,sizeof record)==n && !memcmp(copy,record,n));
    printf("PASS five parameters, two bypasses, P-VOL, CC104, refusal rollback, EXP, save/load, %u bit flips\n",8*n);
}
int main(void) {
    load_record(NULL,0);
    settings();
    scenes();
    assert(changes>0);
    return 0;
}
