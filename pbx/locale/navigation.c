/* Same synthetic GP-50 services as B. Drive the real Home window callback,
 * including gate, button/turn routing, redraw, clock and scene commands. */
#define main b_regressions
#include "behavior.c"
#undef main
#include "flow.h"
#include "host.h"
volatile uint8_t test_mode, test_tap, test_assign[8];
volatile uint32_t test_owner;
volatile gp50_fs_ab_state test_fs;
static unsigned guarded, dirty, stores;
void wf_enter(void) { assert(!guarded); guarded=1; }
void wf_leave(void) { assert(guarded); guarded=0; }
uint32_t wf_store(uint32_t n,uint8_t *body) { (void)n;(void)body;++stores;return 0; }

static gp50_features_ram ram;
gp50_features_ram *const gp50_features_ram_block=&ram;
gp50_feature_entry gp50_feature_table[10];
static gp50_pbx_ui *const ui=&ram.pbx_ui;
static unsigned window=3, held, redraws, forwards, events, busy;
static uint8_t home[224]={[0x1c]=21};
gp50_pbx_ui *x_host_ui(void) { return ui; }
const gp50_feature_entry *x_take(void) {
    assert(!held);
    if(busy) return NULL;
    ++held;return WF;
}
uint32_t x_sdk(uint32_t screen,uint32_t word,uintptr_t root,uintptr_t event) {
    assert(screen<=3 && word && root && event);
    ++forwards;return 0;
}
void wf_release(const gp50_feature_entry *p) { assert(p==WF && held==1);--held; }
uint32_t wf_window(void) { return window; }
uint32_t wf_above(uint32_t panel) { return panel==21; }
void wf_dirty(void) { ++redraws; }
void wf_modified(uint32_t value) { dirty=value; }
uint32_t pbxf_dirty(void) { return dirty; }
uint32_t pbxf_read_order(uint8_t order[10]) {
    for(unsigned i=0;i<10;i++) order[i]=(uint8_t)i;
    return 1;
}
uint32_t pbxf_order_ok(const uint8_t order[10]) { return order[9]==9; }
void pbxf_metrics(gp50_pbx_ui *u) { u->cpu=44; u->arm=33; u->monitor=22; }
void pbxf_read_home(gp50_pbx_ui *u) { strcpy(u->name,"Blue Lead"); u->volume=volume; }
uint32_t z_live_bpm(void) { return 128; }
const char *z_preset_name(void) { return "Blue Lead"; }
uint32_t y_home(uint32_t,uint32_t,uintptr_t,uintptr_t);
uint32_t pfw_route(uint8_t *,uint32_t,int32_t,uint32_t);
void y_screen(void);
static void tick(void) { assert(!pfw_route(home,0,0,0) && !held); }
static unsigned event(unsigned screen,unsigned word,int value) {
    uint32_t message[]={word,(uint32_t)value};
    unsigned result=y_home(screen,word,(uintptr_t)home,(uintptr_t)message);
    assert(!held);
    ++events;
    return result;
}
static void key(unsigned word,int value) {
    assert(event(GP50_SCREEN_HOME,word,value)==1);
    tick();
}
static void press(void) { key(P_OK,0); }
static void turn(int d) { key(P_TURN,d); }
static void back(void) { key(P_BACK,0); }
unsigned nav_home(unsigned,unsigned,uintptr_t,uintptr_t);
static unsigned lamp[2],mode_writes,stock_acts,snapshots;
void nav_snapshot(void){++snapshots;}
void nav_previous(void){++stock_acts;}
void nav_next(void){++stock_acts;}
void nav_stomp(unsigned i){assert(i<2);++stock_acts;}
void nav_set(unsigned m){assert(m<2);test_mode=m;++mode_writes;}
void nav_tiles(uint8_t *ctx){assert(ctx==home && home[0xb1]==test_mode);}
void nav_labels(uint8_t *ctx){assert(ctx==home);}
void nav_lamp(unsigned i,unsigned rgb,unsigned n,unsigned period){
    assert(i<2 && rgb==4 && !n && !period);
    lamp[i]=rgb;
}
void nav_leds(void){lamp[0]=test_mode?5:3;lamp[1]=test_mode?6:3;}
static void foot(unsigned code,unsigned i,unsigned expected){
    uint32_t data[]={(code<<16)|(i<<8)|2,0};
    assert(nav_home(0,data[0],(uintptr_t)home,(uintptr_t)data)==expected);
    assert(!held && !stores);
    if(code==3)home[0xda]=0; /* release housekeeping in 0x21cf4 */
    tick();
}
static void open_settings(void) {
    assert(ui->page==P_HOME);press();
    assert(ui->page==P_TOOLS && !ui->selection);
    turn(1);press();assert(ui->page==P_OPTIONS && !ui->selection);
}
static void close_settings(void) {
    assert(ui->page==P_OPTIONS);
    back();assert(ui->page==P_TOOLS && ui->selection==1);
    back();assert(ui->page==P_HOME);
}
static unsigned tags(unsigned block) {
    for (unsigned j=0;j<ui->path.n;++j)
        if ((ui->path.tag[j]&15u)==block) return ui->path.tag[j]>>4;
    return 0;
}
static void live(unsigned i) {
    assert(ui->page==P_TOOLS && ui->active==i && ui->scene==i && state.active==i && !stores);
}
static void home_scene(unsigned i) {
    assert(ui->page==P_HOME && state.active==i && ui->active==i && !stores);
}
static void sound(unsigned i) {
    static const unsigned expected[][7]={
        {4,45,32,68,19,250,22},{132,53,54,68,27,380,22},{128,63,77,73,39,590,44}
    };
    const unsigned *p=expected[i];
    assert(mask==p[0] && volume==p[1] && param[GP50_DST][0]==p[2] && param[GP50_DST][2]==p[3]);
    for(unsigned n=0;n<3;++n) assert(param[GP50_DLY][n]==p[4+n]);
}
int main(void) {
    WF->ctx=ctx;load_record(NULL,0);
    source=1;tick();
    assert(ui->valid && ui->bpm==128 && ui->page==P_HOME);
    PbxState original=state;
    unsigned clean=changes;
    /* Each round starts on the real Home callback. Check both bounds,
     * turns on the wrong knobs, preview, cancel and return to Home. */
    for (unsigned clock=0;clock<5;clock++) for (unsigned dest=0;dest<5;dest++) {
        source=clock;open_settings();
        turn(-1);assert(ui->selection==0);
        press();assert(ui->page==P_PERF && ui->status==clock);
        back();assert(ui->page==P_OPTIONS && !ui->selection);
        turn(1);turn(1);turn(1);
        assert(ui->selection==1 && ui->page==P_OPTIONS);
        key(P_K1,1);key(P_K2,1);key(P_K3,-1);key(P_LONG,0);
        assert(ui->page==P_OPTIONS && ui->selection==1);
        press();assert(ui->selection==clock && ui->page==P_MIDI);
        for(unsigned i=0;i<5;i++)turn(-1);
        for(unsigned i=0;i<dest;i++)turn(1);
        assert(ui->selection==dest && ui->status==clock && ui->page==P_MIDI);
        back();assert(ui->page==P_OPTIONS && ui->selection==1 && source==clock && !writes);
        close_settings();assert(!held && !memcmp(&original,&state,sizeof state) && changes==clean);
    }
    source=1;open_settings();busy=1;press();busy=0;
    assert(ui->page==P_OPTIONS);
    window=4;y_screen();assert(ui->page==P_HOME);
    assert(!event(GP50_SCREEN_EDITOR,P_LONG,0) && !event(GP50_SCREEN_EDITOR,P_OK,0));
    window=3;tick();
    ++slot;load_record(NULL,0);tick();assert(ui->number==slot);
    open_settings();turn(1);press();turn(-1);press();
    assert(writes==1 && source==0 && ui->page==P_OPTIONS);
    close_settings();
    /* Stomp numbering follows the block ID, even for an off block. */
    test_owner=slot;test_fs.owner=slot;
    test_assign[0]=(1<<GP50_DST)|(1<<GP50_DLY);
    test_assign[4]=(1<<GP50_DLY);
    tick();assert(tags(GP50_DLY)==3);
    test_mode=1;tick();
    assert(tags(GP50_DLY)==3 && tags(GP50_DST)==1 && !guarded);
    test_fs.blocked_mask=1;tick();assert(tags(GP50_DLY)==2 && !tags(GP50_DST));
    test_fs.blocked_mask=0;
    test_fs.binding[1]=(gp50_fs_ab_binding){.valid=1,.group=GP50_DST,.model=models[GP50_DST]};
    tick();assert(tags(GP50_DLY)==1 && tags(GP50_DST)==3);
    ++test_fs.binding[1].model;tick();assert(tags(GP50_DLY)==1 && tags(GP50_DST)==1);
    test_mode=0;tick();assert(tags(GP50_DLY)==1 && tags(GP50_DST)==1);
    test_mode=1;test_fs.binding[1].valid=0;test_assign[4]=0;test_assign[0]=0;
    tick();assert(!tags(GP50_DLY));test_mode=0;

    /* Exercise every enable mask against both stomps in every mode. */
    unsigned prior=mask;
    for(unsigned mode=0;mode<3;mode++){
        test_mode=mode==1;ui->detail[0]=mode==2;
        for(mask=0;mask<1024;mask++){
            unsigned a=mask%11,b=mask%13;
            test_assign[0]=1u<<a;test_assign[1]=(1u<<a)>>8;
            test_assign[4]=1u<<b;test_assign[5]=(1u<<b)>>8;
            tick();
            unsigned visible=0,lit=0;
            for(unsigned j=0;j<ui->path.n;j++){
                unsigned block=ui->path.tag[j]&15;
                assert(block<10 && !(visible&(1u<<block)));
                assert(tags(block)==((block==a)+2*(block==b)));
                visible|=1u<<block;
                if(ui->path.on&(1u<<j))lit|=1u<<block;
            }
            assert(lit==mask && visible==((mask|(1u<<a)|(1u<<b))&1023));
            assert(!pbxf_sync(ui,&state));
        }
    }
    test_assign[0]=test_assign[1]=test_assign[4]=test_assign[5]=0;
    test_mode=0;ui->detail[0]=0;mask=prior;tick();
    puts("PASS Home filter and stable redraw across 3072 masks and modes");
    /* Empty scenes become working copies immediately. */
    press();key(P_K1,1);live(1);key(P_K1,1);live(2);
    key(P_K1,1);key(P_K2,-1);key(P_K3,-1);live(2);
    assert((state.bank.flags&7)==7);back();home_scene(2);
    press();key(P_K1,-1);live(1);key(P_K1,-1);live(0);back();home_scene(0);
    assert(command(PBX_CAPTURE,0)==PBX_OK);
    mask=(1u<<GP50_DST)|(1u<<GP50_DLY);volume=53;
    param[GP50_DST][0]=54;param[GP50_DLY][0]=27;param[GP50_DLY][1]=380;
    assert(command(PBX_CAPTURE,1)==PBX_OK);
    mask=1u<<GP50_DLY;volume=63;
    param[GP50_DST][0]=77;param[GP50_DST][2]=73;
    param[GP50_DLY][0]=39;param[GP50_DLY][1]=590;param[GP50_DLY][2]=44;
    assert(command(PBX_CAPTURE,2)==PBX_OK && state.bank.count==5);
    assert(pbx_scenes_cc(&ctx,104,0)==PBX_CC_APPLIED);tick();
    ram.save_owner=slot+1;
    foot(1,1,1);foot(4,1,1);assert(test_mode==1 && lamp[0]==5 && lamp[1]==6);
    foot(1,1,1);foot(4,1,1);assert(!test_mode && lamp[0]==4 && lamp[1]==4);
    assert(snapshots==2 && !stock_acts);
    for(unsigned j=0;j<6;j++){
        unsigned i=j<3;
        foot(1,i,1);foot(3,i,0);
        unsigned target=i?(j+1)%3:(5-j)%3;
        home_scene(target);sound(target);
    }
    busy=1;foot(1,1,1);foot(3,1,0);busy=0;home_scene(0);
    refusal=GP50_DLY;foot(1,1,1);foot(3,1,0);home_scene(0);sound(0);
    refusal=100;foot(1,1,1);++ram.preset_loads;foot(3,1,0);++ram.preset_seen;
    tick();home_scene(0);sound(0);
    foot(1,1,1);foot(4,1,1);assert(!test_mode && lamp[0]==3 && lamp[1]==3);
    assert(mode_writes==2 && !stock_acts && !stores);
    test_tap=1;foot(1,1,0);foot(3,1,0);test_tap=0;
    puts("PASS A/B ring, mode hold, epoch, Tap, CPU, busy and no preset writes");
    press();live(0);refusal=GP50_DLY;key(P_K1,1);live(0);
    assert(ui->message==PX_CPU && mask==(1u<<GP50_DST) && volume==45);
    refusal=100;busy=1;key(P_K1,1);busy=0;live(0);
    key(P_K1,1);live(1);sound(1);back();home_scene(1);sound(1);
    press();key(P_K1,77);live(2);sound(2);
    key(P_K1,-1);live(1);sound(1);key(P_K1,-1);live(0);sound(0);
    key(P_K1,-1);live(0);back();home_scene(0);
    press();key(P_K1,1);live(1);sound(1);
    unsigned calls=changes;
    assert(!event(GP50_SCREEN_HOME,P_OK,0) && changes==calls);
    tick();home_scene(1);
    param[GP50_DST][0]=58;dirty=1;
    press();key(P_K1,1);live(2);sound(2);key(P_K1,-1);live(1);
    assert(param[GP50_DST][0]==58);dirty=0;
    assert(pbx_scenes_cc(&ctx,104,0)==PBX_CC_APPLIED);tick();live(0);sound(0);
    turn(1);press();turn(1);turn(1);assert(ui->selection==2 && ui->scene==1);
    turn(1);assert(ui->scene==2);turn(-1);assert(ui->scene==1);
    turn(-1);assert(ui->selection==1 && ui->scene==0);
    turn(1);assert(ui->scene==1);press();assert(ui->page==P_CONFIRM);
    back();close_settings();assert((state.bank.flags&7)==7);
    assert(writes==1 && source==0 && forwards && !stores && !guarded);
    memset(&ram,0,sizeof ram);tick();assert(ui->page==P_HOME && ui->valid && writes==1);
    printf("PASS %u routed buttons, %u redraws, K1 immediate, EXIT, editor, dirty edits, rollback, CC104, Stomp, zero preset writes\n",events,redraws);
    return 0;
}
