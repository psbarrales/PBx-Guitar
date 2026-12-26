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
static __attribute__((noinline)) void stomp_snapshot(gp50_pbx_ui *u) {
    if (MODE!=GP50_MODE_STOMP) return;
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
}
