/* Home observes assignments. Never dispatch a press or infer one from LEDs.
 * GP-50 1.1.0 only. The caller holds the PBx scene gate and has checked
 * the preset epoch. Read the same guarded FS snapshot as gp50_services.c. */
#include "flow.h"
#include "host.h"
_Static_assert(sizeof(gp50_fs_ab_state)==36 && offsetof(gp50_fs_ab_state,binding)==4,
               "FS ABI");
#ifdef W_HOST
extern volatile uint8_t test_mode, test_assign[8];
extern volatile uint32_t test_owner;
extern volatile gp50_fs_ab_state test_fs;
#define MODE test_mode
#define MASKS test_assign
#define OWNER test_owner
#define FS test_fs
#else
/* 0x46f20 -> 0x44994, lbi.gp -4076, gp = 0x20011658. */
#define MODE (*(const volatile uint8_t *)0x2001066cu)
#define MASKS ((const volatile uint8_t *)0x2001083du)
#define OWNER (*(const volatile uint32_t *)0x2001f440u)
#define FS (*(const volatile gp50_fs_ab_state *)0x2001f580u)
#endif
#include "nav_state.h"
#include "home_filter.h"
#ifndef W_HOST
extern void nav_lamp(unsigned,unsigned,unsigned,unsigned);
static __attribute__((noinline)) void stomp_yellow(void){
    /* GP-50 0x484f6, two RGB slots. Respect transient blink sequences.
     * Active low, 3=blue, 5/6=green/red, 4=red+green. */
    for(unsigned i=0;i<2;i++){
        const volatile uint16_t *led=(const volatile uint16_t *)(0x20010b48u+i*8u);
        if(!led[1] && (led[0]&255)!=4) nav_lamp(i,4,0,0);
    }
}
#endif
static __attribute__((noinline)) void stomp_snapshot(gp50_pbx_ui *u) {
    u->detail[1]=nav_mode(u);
#ifndef W_HOST
    WPrompt *v=wp();
    if(!v->phase&&v->notice==WM_TOAST){
        v->notice=0;
        if(v->owner==u->number && gp50_millis()-v->panel<1800u)
            pbxf_message(u,PX_ABSENT);
    }
    if(u->detail[1]==NAV_SCENE && (wf_window()&255)==3 &&
       u->panel && wf_above(u->panel)) stomp_yellow();
#endif
    /* The physical assignments remain visible in every navigation mode. */
    for (unsigned i=0;i<2;i++) {
        const volatile uint8_t *m=MASKS+4*i;
        const volatile gp50_fs_ab_binding *b=&FS.binding[i];
        wf_enter();
        /* Unaligned little endian masks. Only ten physical block bits. */
        unsigned bits=m[0]|((unsigned)m[1]<<8);
        unsigned live=OWNER==u->number && FS.owner==u->number;
        unsigned blocked=live && (FS.blocked_mask & (1u<<i));
        unsigned bound=live && b->valid;
        unsigned group=b->group, param=b->parameter, model=b->model;
        wf_leave();
        if (blocked) continue;
        /* A/B consumes the press even on a stale binding. Never show
         * the underlying toggle mask for that switch in this case. */
        if (bound) {
            if (group>=10 || !model || gp50_block_model(group)!=model ||
                param>=gp50_param_count(group)) continue;
            bits=1u<<group;
        }
        for (unsigned j=0;j<u->path.n;++j) {
            unsigned index=u->path.tag[j]&15u;
            if (bits & (1u<<index)) u->path.tag[j]|=16u<<i;
        }
    }
    home_filter(u);
}
