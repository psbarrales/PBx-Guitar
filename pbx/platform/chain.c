/* PBx Guitar. Pure chain and indexed MIDI translation shared by host and firmware. */
#include "panel.h"

/* FC controller family order is not the physical record order. Stock 1.1.0:
 * 0x16920, jump table 0x16968 and the ten cases ending at 0x16998. */
uint32_t pbxf_family(uint32_t cc) {
    static const uint8_t family[10] = {0,1,2,9,3,4,5,6,7,8};
    return cc >= 48 && cc <= 57 ? family[cc - 48] : P_NO;
}
uint32_t pbxf_cc_target(const PbxPath *p, uint32_t cc, uint32_t value) {
    uint32_t family = pbxf_family(cc), instance = value >> 1, slot = P_NO;
    if (!p || p->n > P_MAX || family == P_NO || value > 127 || instance >= 16) return P_NO;
    if (instance && family != 1 && family != 2 && family != 6 && family != 7) return P_NO;
    for (uint32_t j = 0; j < p->n; j++) {
        if (p->tag[j] != (family | (instance << 4))) continue;
        if (slot != P_NO) return P_NO;                /* ambiguous identity */
        slot = j;
    }
    return slot;
}

static const uint8_t pbxf_core[5] = {2,9,3,4,5};  /* DST, N>S, AMP, CAB, EQ */
uint32_t pbxf_group(uint32_t b) { return (b >= 2 && b <= 5) || b == 9; }
uint32_t pbxf_order_ok(const uint8_t o[10]) {
    if (!o) return 0;
    uint32_t mask = 0, first = 10;
    for (uint32_t i = 0; i < 10; ++i) {
        if (o[i] >= 10 || (mask & (1u << o[i]))) return 0;
        mask |= 1u << o[i];
        if (o[i] == 2) first = i;
    }
    if (first > 5) return 0;
    for (uint32_t i = 0; i < 5; ++i) if (o[first+i] != pbxf_core[i]) return 0;
    return mask == 1023u;
}
/* Six independently movable units. Position numbers are always 0..5. */
uint32_t pbxf_step(const uint8_t o[10], uint32_t block) {
    if (block >= 10 || !pbxf_order_ok(o)) return P_NO;
    uint32_t k = 0;
    for (uint32_t i = 0; i < 10; ++i) {
        if (o[i] == block || (o[i] == 2 && pbxf_group(block))) return k;
        if (o[i] == 2) i += 4;
        ++k;
    }
    return P_NO;
}
uint32_t pbxf_order_preview(const uint8_t from[10], uint8_t to[10], uint32_t block, uint32_t dest) {
    uint32_t start = pbxf_step(from, block);
    if (!to || start >= 6 || dest >= 6) return P_INVALID;
    uint8_t units[6] = {0};
    uint32_t n = 0, groups = 0;
    for (uint32_t i = 0; i < 10; ++i) {
        if (n >= 6) return P_INVALID;
        units[n++] = from[i];
        if (from[i] == 2) { ++groups; i += 4; }
    }
    if (n != 6 || groups != 1) return P_INVALID;
    uint8_t selected = units[start];
    while (start < dest) { units[start] = units[start+1]; ++start; }
    while (start > dest) { units[start] = units[start-1]; --start; }
    units[dest] = selected;
    uint32_t changed = 0;
    for (uint32_t i = 0, j = 0; i < 6; ++i) {
        for (uint32_t k = 0; k < (units[i] == 2 ? 5u : 1u); ++k) {
            uint8_t b = units[i] == 2 ? pbxf_core[k] : units[i];
            changed |= b != from[j];
            to[j++] = b;
        }
    }
    return changed ? P_CHANGED : P_UNCHANGED;
}
