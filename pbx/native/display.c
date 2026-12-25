/* Z1.1.0v. Two display-only call adapters for the exact checked Z1.1.0t.
 * No static state, storage operations, peripheral access or event handling. */
#include "panel.h"
#include <stddef.h>

_Static_assert(P_LCD_W == 160 && P_LCD_H == 128 && P_LCD_PIXELS == 1600,
               "only the examined 1.1.0 display configuration");

/* LVGL already rotated the dirty rectangle and the original RGB565 data
 * before entering flush_cb. Only the existing PBx draw branch reaches us.
 * Render the inverse-mapped logical rectangle. Then perform LVGL's one
 * half-turn, reversing whole 16-bit pixels across this contiguous clip.
 * All pointers, transfer coordinates and the LCD transaction stay stock. */
uint32_t pbx_wire_draw(const gp50_pbx_ui *ui, uint16_t *p,
                       uint32_t left, uint32_t right, uint32_t top, uint32_t bottom) {
    if (left > right || top > bottom || right >= P_LCD_W || bottom >= P_LCD_H) return 0;
    const uint32_t n = (right - left + 1u) * (bottom - top + 1u);
    if (n > P_LCD_PIXELS) return 0;
    uint32_t drawn = pbxf_draw(ui, p, P_LCD_W-1u-right, P_LCD_W-1u-left,
                               P_LCD_H-1u-bottom, P_LCD_H-1u-top);
    if (drawn) {
        for (uint32_t i=0, j=n-1; i<j; ++i, --j) {
            uint16_t sample = p[i];
            p[i] = p[j];
            p[j] = sample;
        }
    }
    return drawn;
}

/* The original 144x28 GIF remains the clock and fallback. After the
 * native decoder attaches its canvas, rebind only this boot object's
 * image source. Use the already supported, immutable 140x84 CF_TRUE_COLOR
 * descriptor. Never write the object's fields or replace the GIF canvas,
 * destructor, timer or completion callback. No zoom or second LCD pass. */
extern void pbx_original_gif_source(void *, const void *);
extern void pbx_native_image_source(void *, const void *);

static inline __attribute__((always_inline)) uint32_t le32(const unsigned char *p) {
    return p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
void pbx_boot_source(void *object, const void *src) {
    pbx_original_gif_source(object,src);
    const unsigned char *p=object;
    if ((uintptr_t)src==0x1271d0u && p && le32(p)==0x13e75cu &&
        le32(p+0x24)==(uint32_t)(uintptr_t)(p+0x44) &&
        le32(p+0x2c)==0x001c0090u && le32(p+0x3c)!=0 &&
        (p[0x30]|p[0x31]|p[0x36])==0 && p[0x37]==1 &&
        (p[0x38]&0x7fu)==(5u<<2) && !(p[0x39]&3u)) {
        pbx_native_image_source(object,(const void *)(uintptr_t)0x1a9960u);
    }
}
