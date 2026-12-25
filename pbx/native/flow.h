/* Z1.1.0w private UI extension. Exact headers and layout of the V base.
 * No new global storage. UI state belongs to the existing scene feature. */
#ifndef PBX_FLOW_H
#define PBX_FLOW_H
#include "control.h"
#include "gp50_features.h"
#include <stddef.h>
#include <stdint.h>

enum { W_IDLE,W_PICK,W_CHECK,W_WAIT,W_WRITE,W_OK,W_REFUSED,W_UNCERTAIN };
enum { WM_NONE,WM_BUSY,WM_RETRY,WM_CHANGED,WM_LOCKED,WM_FULL,WM_CONFLICT,
       WM_REFUSED,WM_UNKNOWN,WM_BASE,WM_DIRECT,WM_LIMIT };
enum { W_ALL=3,W_SCENE_ENTRY=8,W_MAX_CACHE=215,W_SAVE=5 };
typedef struct {
    uint32_t panel,epoch;
    uint8_t phase,choice,active,slots,owner,dest,generation,notice;
    uint8_t extra[5],sizes,n,old_used;
} WPrompt;
typedef struct {
    uint8_t n,active,selected,configured,changed,exp,dirty;
} WUndo;
_Static_assert(sizeof(PbxState)==1256 && sizeof(WPrompt)==24,"checked T scene arena");
_Static_assert(sizeof(PbxState)+sizeof(WPrompt)==PBX_STATE_BYTES,"arena overflow");
_Static_assert(PBX_CAP==176 && sizeof(gp50_pbx_ui)==160,"exact extended V ABI");
_Static_assert(GP50_AREA_RECORDS>=2*W_MAX_CACHE,"disjoint transaction backup");
_Static_assert(offsetof(gp50_features_ram,pbx_ui)==52 &&
               offsetof(gp50_features_ram,save_records)==660,"verified SDK RAM offsets");

#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(gp50_feature_entry)==100 && offsetof(gp50_feature_entry,preset_save)==56,
               "T ABI registry stride and save offset");
#endif
#ifdef W_HOST
extern gp50_feature_entry gp50_feature_table[10];
#else
extern const gp50_feature_entry gp50_feature_table[];
#endif
extern gp50_features_ram *const gp50_features_ram_block;
#define WRAM gp50_features_ram_block
#define WF (gp50_feature_table+W_SCENE_ENTRY)
PBX_INLINE PbxState *ws(void) { return (PbxState *)WF->ctx.state; }
PBX_INLINE WPrompt *wp(void) { return (WPrompt *)((uint8_t *)WF->ctx.state+sizeof(PbxState)); }
PBX_INLINE uint32_t w_u32(const uint8_t *p) { return pbx_le32(p); }
PBX_INLINE uint32_t w_root(const uint8_t *p) {return p?w_u32(p+0x1c):0;}
PBX_INLINE uint32_t w_dest(const uint8_t *p) {return p?pbx_le16(p+0x5c):100;}
PBX_INLINE unsigned w_epoch(const WPrompt *v) {
    return v->epoch==WRAM->preset_loads && v->epoch==WRAM->preset_seen;
}

uint32_t wf_claim(const gp50_feature_entry *,uint32_t);
void wf_release(const gp50_feature_entry *);
uint32_t wf_above(uint32_t);
void wf_dirty(void);
uint32_t wf_crc32(const uint8_t *,uint32_t);
uint32_t wf_window(void);
void wf_enter(void);
void wf_leave(void);
void wf_modified(uint32_t);
uint32_t wf_original_handler(uint8_t *);
uint32_t wf_original_leave(uint32_t,uint32_t);
uint32_t wf_store(uint32_t,uint8_t *);
void wf_notify(uint32_t,uint32_t,uint32_t);
uint32_t wf_register(const void *,uint32_t);
uint32_t wf_transfer(uint32_t,uint32_t,uint32_t,uint32_t,uint16_t *);
uint32_t pbx_wire_draw(const gp50_pbx_ui *,uint16_t *,uint32_t,uint32_t,uint32_t,uint32_t);
uint32_t auto_wah_save(const gp50_ctx *,uint8_t *,uint32_t);
uint32_t pbx_layout_save(const gp50_ctx *,uint8_t *,uint32_t);
uint32_t wf_digit(uint8_t *,uint8_t *);
uint32_t wf_character(uint8_t *,uint8_t *);
uint32_t wf_move(uint8_t *,uint8_t *);
uint32_t wf_erase(uint8_t *,uint8_t *);
uint32_t wf_escape(uint8_t *);
uint32_t wf_home(void);
#ifdef W_HOST
extern uint8_t wf_record[426],wf_number[2],wf_name[11];
extern volatile uint8_t wf_changed1,wf_changed2;
#else
/* The stock GP is the application's, never the private linker's. The
 * compiler must materialize these unaligned byte addresses explicitly. */
#define wf_record ((uint8_t *)(uintptr_t)0x200106adu)
#define wf_number ((uint8_t *)(uintptr_t)0x20010650u)
#define wf_name ((uint8_t *)(uintptr_t)0x20004dbcu)
#define wf_changed1 (*(volatile uint8_t *)(uintptr_t)0x2001090au)
#define wf_changed2 (*(volatile uint8_t *)(uintptr_t)0x2001091eu)
#endif

uint32_t w_user_input(gp50_pbx_ui *,PbxState *,uint32_t,int32_t);
uint32_t w_request(PbxState *,uint32_t,uint32_t,uint32_t,uint32_t,uint8_t);
uint32_t w_panel(const gp50_pbx_ui *,uint16_t *,uint32_t,uint32_t,uint32_t,uint32_t);
uint32_t w_transfer(uint32_t,uint32_t,uint32_t,uint32_t,uint16_t *);
uint32_t w_register(const void *,uint32_t);
uint32_t w_turn(uint8_t *,uint8_t *);
uint32_t w_k1(uint8_t *,uint8_t *);
uint32_t w_k2(uint8_t *,uint8_t *);
uint32_t w_k3(uint8_t *,uint8_t *);
uint32_t w_exit(uint8_t *);
uint32_t w_home(void);
uint32_t w_save(uint8_t *);
uint32_t w_press(uint8_t *);
uint32_t w_repeat(uint8_t *);
uint32_t w_submit(uint32_t,const uint8_t *);
uint32_t w_done(uint32_t,uint32_t);
uint32_t w_apply(uint8_t *,WUndo *);
void w_finish(const WUndo *);
uint32_t w_backup(PbxState *,WUndo *);
void w_rollback(PbxState *,const WUndo *);
#endif
