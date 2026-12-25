/* Same synthetic GP-50 services as B. Drive the real Home window callback,
 * including gate, button/turn routing, redraw, clock and scene commands. */
#define main b_regressions
#include "behavior.c"
#undef main
#include "flow.h"

static gp50_features_ram ram;
gp50_features_ram *const gp50_features_ram_block=&ram;
gp50_feature_entry gp50_feature_table[10];
static gp50_pbx_ui *const ui=&ram.pbx_ui;
static unsigned window=3, held, redraws, forwards, events, busy;
static uint8_t home[32]={[0x1c]=21};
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
void wf_modified(uint32_t value) { (void)value;assert(0); }
uint32_t pbxf_dirty(void) { return 0; }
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
    press();key(P_K1,1);key(P_K1,1);key(P_K2,-1);key(P_K3,-1);
    assert(ui->scene==2 && state.active==0);
    assert(!event(GP50_SCREEN_HOME,P_OK,0) && state.active==2);
    tick();press();key(P_K1,-1);key(P_K1,-1);turn(1);press();
    turn(1);turn(1);turn(1);assert(ui->selection==1);
    close_settings();
    assert(pbx_scenes_cc(&ctx,104,0)==PBX_CC_APPLIED);
    tick();assert(ui->active==0);
    press();key(P_K1,1);key(P_K1,1);turn(1);press();
    turn(1);turn(1);turn(1);assert(ui->selection==2);
    press();assert(ui->page==P_CONFIRM);
    back();close_settings();assert(state.bank.flags&4u);
    assert(writes==1 && source==0 && forwards);
    memset(&ram,0,sizeof ram);tick();
    assert(ui->page==P_HOME && ui->valid && writes==1);
    assert(events>=466);
    printf("PASS %u routed buttons, %u redraws, 25 clock previews, Settings bounds, cancel, editor, CC104, protected BASE, deletion guard and RAM reset\n",events,redraws);
    return 0;
}
