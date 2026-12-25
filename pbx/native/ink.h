/* GP-50 ships wire-order RGB565. In a doubled word R sits at bits 3..7,
 * G at 13..18, B at 24..28. Their two guard bits let us compute three
 * rounded quarter blends at once. Full ink is always the exact old color.
 * All raster tables are read-only and generated offline from PBx Z. */
#ifndef PBX_SOFT_INK_H
#define PBX_SOFT_INK_H
#include <stdint.h>
extern const uint8_t soft_small[95][9];
extern const uint8_t soft_narrow[20][7];
extern const uint8_t soft_upper[48][42];
extern const uint8_t soft_lower[47][42];
#define SOFT_INLINE static inline __attribute__((always_inline))
SOFT_INLINE unsigned soft_row(const uint8_t *p,unsigned j) {
    unsigned offset=j+(j>>2);
    return (p[offset] | ((unsigned)p[offset+1]<<8)) >> ((j&3u)*2);
}
SOFT_INLINE unsigned wide(unsigned word) {
    return (word|(word<<16)) & 0x1f07e0f8u;
}
SOFT_INLINE void ink(uint16_t *pixel,uint16_t fg,unsigned a) {
    if (a==3) {*pixel=fg;return;}
    unsigned src=wide(fg),dst=wide(*pixel);
    unsigned v=((src+dst+2*(a==1?dst:src)+0x02004010u)>>2)&0x1f07e0f8u;
    *pixel=(uint16_t)(v|(v>>16));
}
#endif
