#pragma once
/* Retired module-preview scratch in the fixed PBx UI. These bytes
 * are never serialized. No data is stored in the GP-50 globals. */
_Static_assert(offsetof(gp50_pbx_ui,detail)==84 && offsetof(gp50_pbx_ui,expected)==76,"nav UI ABI");
enum { NAV_PRESET=1,NAV_STOMP,NAV_SCENE,NAV_TAP };
#ifdef W_HOST
extern volatile uint8_t test_mode,test_tap;
#define NAV_MODE test_mode
#define NAV_TAPPING test_tap
#else
#define NAV_MODE (*(const volatile uint8_t *)0x2001066cu)
#define NAV_TAPPING (*(const volatile uint8_t *)0x200108fdu)
#endif
static inline unsigned nav_mode(gp50_pbx_ui *u){
    unsigned mode=NAV_MODE;
    if(mode)u->detail[0]=0;
    if(mode>1)return 0;
    if(NAV_TAPPING)return NAV_TAP;
    return mode?NAV_STOMP:u->detail[0]==1?NAV_SCENE:NAV_PRESET;
}
