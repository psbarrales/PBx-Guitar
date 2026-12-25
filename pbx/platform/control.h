/* Board boundary. The host and the verified GP-50 1.1.0 implement these
 * five operations separately. All mutation is on the GUI task under the
 * component gate. Selection and confirmation never run from the LCD hook. */
#ifndef PBX_FINAL_CONTROL_H
#define PBX_FINAL_CONTROL_H
#include "panel.h"
#include "pbx_scenes.h"
uint32_t pbxf_read_order(uint8_t [10]);
void pbxf_send_order(const uint8_t [10]);
void pbxf_ordinal_name(uint32_t, uint32_t, char *, uint32_t);
void pbxf_metrics(gp50_pbx_ui *);
void pbxf_read_home(gp50_pbx_ui *);
uint32_t pbxf_dirty(void);
uint32_t pbxf_sync(gp50_pbx_ui *, PbxState *);
#define P_REQUEST 0x80000000u
void pbxf_complete(gp50_pbx_ui *, PbxState *,uint32_t);
uint32_t pbxf_input(gp50_pbx_ui *, PbxState *, uint32_t, int32_t);
uint32_t pbxf_indexed(gp50_pbx_ui *, uint32_t, uint32_t);
void pbxf_exit(gp50_pbx_ui *);
void pbxf_message(gp50_pbx_ui *, uint32_t);
void pbxf_global_open(gp50_pbx_ui *);
uint32_t pbxf_slot_allowed(uint32_t, const gp50_pbx_ui *, uint32_t);
#endif
