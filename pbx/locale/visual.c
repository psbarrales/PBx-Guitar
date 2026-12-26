/* Static, synthetic service boundary. Exercise both real PBx LCD paths, with
 * two different physical clipping grids and guard words around every tile. */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "flow.h"

static gp50_features_ram ram;
gp50_features_ram *const gp50_features_ram_block=&ram;
gp50_feature_entry gp50_feature_table[10];
static _Alignas(4) uint8_t arena[PBX_STATE_BYTES];
uint8_t wf_name[11]="Blue Lead";
uint32_t wf_above(uint32_t panel) { return panel==21; }
uint32_t wf_window(void) { return W_SAVE; }
uint32_t wf_transfer(uint32_t a,uint32_t b,uint32_t d,uint32_t e,uint16_t *p) {
    assert(a<=b && b<160 && d<=e && e<128 && p);
    return 1;
}
void pbx_original_gif_source(void *o, const void *p) {(void)o;(void)p;assert(0);}
void pbx_native_image_source(void *o, const void *p) {(void)o;(void)p;assert(0);}

static uint16_t full[128][160];
static void capture(const char *title, unsigned index) {
    gp50_pbx_ui *u=&ram.pbx_ui;
    WPrompt *v=wp();
    uint16_t guarded[P_LCD_PIXELS+2];
    for (unsigned pass=0;pass<2;pass++) {
        unsigned dx=pass?47:160, dy=pass?23:10;
        v->sizes=0;
        for(unsigned y=0;y<128;y+=dy) for(unsigned x=0;x<160;x+=dx) {
            unsigned w=160-x<dx?160-x:dx, h=128-y<dy?128-y:dy;
            for (unsigned i=0;i<1602;i++) guarded[i]=pass?0xf8e1:0x0372;
            if (v->phase) assert(w_transfer(x,x+w-1,y,y+h-1,guarded+1));
            else assert(pbx_wire_draw(u,guarded+1,x,x+w-1,y,y+h-1));
            assert(guarded[0]==(pass?0xf8e1:0x0372));
            for(unsigned i=w*h+1;i<1602;i++) assert(guarded[i]==guarded[0]);
            for(unsigned i=0;i<w*h;i++) {
                uint16_t *pixel=&full[127-y-i/w][159-x-i%w];
                if (pass) assert(*pixel==guarded[i+1]);
                else *pixel=guarded[i+1];
            }
        }
        unsigned painted=v->phase==W_PICK;
        assert(v->sizes==(painted?15:0));
    }
    printf("%s-%02u\n",title,index);
    assert(fwrite(full,1,sizeof full,stdout)==sizeof full);
}

#ifdef PBX_AUTO_SAVE
#include "home_filter.h"
#endif
static void render(unsigned tone) {
    gp50_pbx_ui *u=&ram.pbx_ui;
    WPrompt *v=wp();
    *u=(gp50_pbx_ui){.valid=1,.page=P_HOME,.number=12,.battery=4,.flags=P_EXP|P_BT,
        .active=0,.scene=0,.slots=7,.master=70,.volume=62,.bpm=128,.name="Blue Lead",
        .path={.n=10,.tag={1,0,2,9,3,4,5,6,7,8},.on=0x176}};
    *v=(WPrompt){0};
    u->theme=tone;
    capture("home",0);
    for(unsigned i=0;i<3;i++){
        u->active=i;
        u->detail[1]=3;
        capture("nav",i);
    }
    u->active=u->detail[1]=0;
    /* Keep the original 500 reference frames. Exercise assigned PRE
     * while bypassed, a lower row, both footswitches, and all tiles. */
    u->path.tag[0]|=32; capture("badge",0);
    u->path.tag[8]|=16; capture("badge",1);
    u->path.tag[0]|=16; capture("badge",2);
#ifdef PBX_AUTO_SAVE
    PbxPath all=u->path;
    capture("filter",0);home_filter(u);capture("filter",1);
    u->path=all;u->path.on|=1u<<7;home_filter(u);capture("filter",2);
    u->message=PX_ABSENT;capture("filter",3);u->message=0;
    u->path=all;
#endif
    for (unsigned j=0;j<10;j++) u->path.tag[j]|=48;
    capture("badge",3);
    for (unsigned j=0;j<10;j++) u->path.tag[j]&=15;
    u->page=P_TOOLS; u->active=u->scene=2;
    capture("menu",0);
    u->page=P_HOME;
    for(unsigned k=0;k<3;k++) pbxf_assigned(u,k,"FEEDBACK","100%+",k*50);
    assert(u->level[2]==100);
    strcpy(u->name,"WWWWWWWWWW"); u->number=99; u->flags|=P_DIRTY|P_CHARGE|P_DRUM;
    capture("home",1);
    u->page=P_TOOLS; u->selection=1;
    for(unsigned a=0;a<3;a++) for(unsigned s=0;s<3;s++) {
        u->active=a; u->scene=s; u->slots=1u<<a;
        capture("new",3*a+s);
    }
    u->active=P_NO; capture("check",0);
    u->active=0; u->scene=2; u->slots=7;
    for(unsigned i=1;i<PX_LIMIT;i++) {u->message=i;capture("notice",i);}
    u->message=0; u->page=P_OPTIONS;
    for(unsigned i=0;i<3;i++) {
        u->selection=i; u->scene=2;
        capture("settings",i);
    }
    /* No third item except deletion of an existing inactive SC1/SC2. */
    u->selection=0; u->scene=0; capture("settings",3);
    u->selection=1; capture("settings",4);
    u->scene=1;u->selection=2;capture("settings",5);
    u->active=1;u->selection=1;capture("settings",6);
    u->active=P_NO;capture("settings",7);
    u->active=0;u->scene=2;u->slots=1;capture("settings",8);
    u->selection=3;assert(!pbx_wire_draw(u,&full[0][0],0,159,0,9));
    u->slots=7;u->selection=0;
    u->page=P_CONFIRM;
    for(unsigned s=1;s<3;s++) {u->scene=s; capture("confirm",s);}
    u->page=P_MIDI;u->focus=0;
    for(unsigned i=0;i<5;i++) {
        u->origin=u->status=i;
        for(unsigned j=0;j<5;j++) {u->selection=j;capture("clock",5*i+j);}
    }
    u->origin=2;capture("clock",25);
    u->origin=4;u->focus=1;capture("clock",26);
    u->status=P_NO;capture("clock",27);
    u->page=P_PERF;u->cpu=70;u->arm=100;u->monitor=255;
    for(unsigned i=0;i<6;i++) {
        u->focus=i%2;u->status=i==5?P_NO:i;
        capture("resources",i);
    }
    *v=(WPrompt){.phase=W_PICK,.owner=12,.dest=12,.panel=21,.slots=7,.active=1};
    for(unsigned i=0;i<4;i++) {
        v->choice=i; v->slots=7;v->dest=12;capture("save",i);
        v->slots=2;v->dest=99;capture("replace",i);
    }
    strcpy((char *)wf_name,"WWWWWWWWWW");
    v->dest=12;
    for(unsigned i=1;i<WM_LIMIT;i++) {
        v->notice=i;
        v->phase=W_PICK;capture("locked",i);
        v->phase=W_REFUSED;capture("refused",i);
        v->phase=W_UNCERTAIN;capture("uncertain",i);
    }
    v->phase=W_WRITE;capture("writing",0);
    strcpy((char *)wf_name,"Blue Lead");
}
int main(void) {
    WF->ctx.state=arena;
    for (unsigned tone=0;tone<4;tone++) render(tone);
    return ferror(stdout)!=0;
}
