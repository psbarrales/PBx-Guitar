/* Window 3 only. Included in the fixed-language route translation unit.
 * The SDK callback still runs first. A return of zero hands the event
 * back to the original wrapper, including stock key-up housekeeping. */
#include "nav_state.h"
extern void nav_lamp(unsigned,unsigned,unsigned,unsigned);
extern void nav_snapshot(void), nav_previous(void), nav_next(void), nav_stomp(unsigned);
extern void nav_set(unsigned), nav_tiles(uint8_t *), nav_labels(uint8_t *), nav_leds(void);

/* Do not nest the input frame under stock services. This keeps both
 * native LED lookups and the Stomp dispatcher on their stock budget. */
enum { NAV_RECALL=2, NAV_SNAPSHOT=5, NAV_BACK, NAV_FORWARD, NAV_A, NAV_B,
       NAV_HOLD };
static NOINLINE unsigned nav_cycle(uint8_t *ctx,gp50_pbx_ui *u,unsigned mode) {
    /* The native setter only accepts Patch and Stomp. Scene is a
     * session overlay on Patch. Exit it without another global write. */
    if(mode==NAV_SCENE) u->detail[0]=0;
    else {
        u->detail[0]=(mode==NAV_STOMP && NAV_MODE==0);
        ctx[0xb1]=NAV_MODE;
        nav_tiles(ctx);
        nav_labels(ctx);
    }
    u->detail[1]=nav_mode(u);
    if(u->detail[1]==NAV_SCENE){
        nav_lamp(0,4,0,0);
        nav_lamp(1,4,0,0);
    }
    wf_dirty();
    return u->detail[1]==NAV_SCENE;
}
static NOINLINE unsigned nav_input(unsigned screen,unsigned word,uintptr_t context,uintptr_t e){
    gp50_pbx_ui *u=YUI;
    uint8_t *ctx=(uint8_t *)context;
    if(x_sdk(screen,word,context,e))return 1;
    if(screen!=GP50_SCREEN_HOME||!ctx||!e||(wf_window()&255u)!=3)return 0;
    unsigned code=word>>16, key=(word>>8)&255;
    if(key>1 || (word&255)!=2 || w_u32((const uint8_t *)e)!=word)return 0;
    unsigned mode=nav_mode(u);
    if(!mode||mode==NAV_TAP){
        u->detail[2]=0;
        if(code==4)u->detail[0]=0;
        return 0; /* Tap timing stays on the native press. */
    }
    if(code==1){
        if(ctx[0xda]||ctx[0xd8+key]){
            /* The second down belongs to the pair. Its own short event
             * must never navigate, even if the other key is released. */
            u->detail[2]=0;
            return mode==NAV_SCENE;
        }
        /* Stock hold-A and A+B pop this snapshot. Defer the musical
         * action until the scanner classifies a genuine short press. */
        ctx[0xda]=1;
        ctx[0xd2+key]=0;
        u->detail[2]=(char)(2*mode+key);
        u->expected=WRAM->preset_loads;
        return NAV_SNAPSHOT;
    }
    unsigned match=ctx[0xda] && u->detail[2]==(int)(2*mode+key);
    u->detail[2]=0;
    if(code==4 && key){
        if(match){
            --ctx[0xda];
            return NAV_HOLD+mode;
        }
        return 1; /* 0x60102 still runs the native release handler. */
    }
    if(code!=3 || !match || u->expected!=WRAM->preset_loads)return 0;
    if(mode==NAV_PRESET)return key?NAV_FORWARD:NAV_BACK;
    if(mode==NAV_STOMP){
        ctx[0xd2+key]=1;
        return key?NAV_B:NAV_A;
    }
    if(!u->valid||u->external||u->page!=P_HOME||u->panel!=w_root(ctx)||
       !wf_above(u->panel)||pending(u)||!take())return 0;
    const PbxState *s=ws();
    if(s->active<3 && !s->opaque_n && !s->recovery){
        unsigned i=s->active;
        for(unsigned n=0;n<2;n++){
            i=(i+(key?1u:2u))%3u;
            if(s->bank.flags&(1u<<i))return NAV_RECALL+i;
        }
    }
    wf_release(WF);
    return 0;
}
unsigned nav_home(unsigned screen,unsigned word,uintptr_t ctx,uintptr_t event){
    unsigned action=nav_input(screen,word,ctx,event);
    if(action<NAV_RECALL)return action;
    if(action<NAV_SNAPSHOT){
        unsigned rc=w_request(ws(),PBX_RECALL,action-NAV_RECALL,0,0,0);
        finish(rc);
    } else if(action==NAV_SNAPSHOT){
        nav_snapshot();
        return 1;
    } else if(action>=NAV_HOLD){
        unsigned mode=action-NAV_HOLD;
        if(mode!=NAV_SCENE)nav_set(mode==NAV_PRESET);
        if(!nav_cycle((uint8_t *)ctx,YUI,mode))nav_leds();
        return 1;
    } else if(action==NAV_BACK)nav_previous();
    else if(action==NAV_FORWARD)nav_next();
    else nav_stomp(action-NAV_A);
    return 0;
}
