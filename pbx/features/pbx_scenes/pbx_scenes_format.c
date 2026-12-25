/* GPFX payloads. No struct casts on byte streams, no dynamic allocation.
 * A key is 7 dictionary bits and 3 slot bits. Values are whole catalog steps.
 * Compact banks can reserve two slots. Recheck the budget before a third. */
#include "pbx_scenes.h"
#include "pbx_scenes_catalog.h"
#define PBX_MODELS (sizeof pbx_models / sizeof pbx_models[0])
_Static_assert(PBX_MODELS <= 128, "model token overflow");

void pbx_copy(void *dest, const void *src, uint32_t n) {
    uint8_t *d = dest;
    const uint8_t *p = src;
    for (uint32_t i = 0; i < n; ++i) d[i] = p ? p[i] : 0;
}
uint16_t pbx_crc(const uint8_t *p, uint32_t n) {
    uint32_t crc = 65535u;
    for (uint32_t i = 0; i < n; ++i) {
        crc ^= (uint32_t)p[i] << 8;
        for (uint32_t j = 0; j < 8; ++j)
            crc = ((crc << 1) ^ ((crc & 32768u) ? 0x1021u : 0u)) & 65535u;
    }
    return (uint16_t)crc;
}
uint32_t pbx_token(uint32_t block, uint32_t model) {
    for (uint32_t i = 1; i < PBX_MODELS; ++i)
        if (pbx_models[i].block == block && pbx_models[i].id == model) return i;
    return 0;
}
const PbxModel *pbx_model(uint32_t t) { return pbx_models + (t < PBX_MODELS ? t : 0); }
const PbxScale *pbx_scale(uint32_t t, uint32_t p) {
    return pbx_scales + (p < 8 ? pbx_model(t)->trait[p] & 15u : 0u);
}
/* Optional compact record, indicated by the wire-only high flag. A short
 * key identifies +1 / +2 in the same model, a local slot or a full key.
 * Omit a missing third column, never a stored value. Charge at least two
 * columns even for BASE-only manual binding, so the first variant fits.
 * Control *values* have fixed width: turning a knob cannot break SAVE. */
#define PBX_SHORT_KEYS 128u
static uint32_t pbx_key_code(const PbxBinding *old, const PbxBinding *l) {
    if (l->token != old->token) return 3;
    if (l->param == old->param+1u) return 0;
    if (l->param == old->param+2u) return 1;
    return 2;
}
static uint32_t pbx_columns(uint32_t flags) {
    return (flags & 7u) == 1u ? 3u : flags & 7u;
}
static uint32_t pbx_record_size(const PbxBank *b, uint32_t short_keys) {
    if (!b || !(b->flags & 1u) || (b->flags & PBX_SHORT_KEYS) || b->count > PBX_BINDINGS) return 0;
    uint32_t bits = (b->flags & PBX_PVOL) ? 21 : 0;
    uint32_t n = short_keys && (b->flags & 7u) != 7u ? 2u : 3u;
    for (uint32_t j = 0; j < b->count; ++j) {
        const PbxBinding *l = b->link + j;
        uint32_t width = pbx_scale(l->token, l->param)->bits;
        if (!width) return 0;
        uint32_t key = 10;
        if (j && short_keys) {
            uint32_t code = pbx_key_code(l-1,l);
            key = code < 2 ? 2u : code == 2 ? 5u : 12u;
        }
        bits += key + n * width;
    }
    return 8 + ((bits + 7) >> 3);
}
uint32_t pbx_size(const PbxBank *b) {
    uint32_t regular = pbx_record_size(b,0);
    return PBX_CAP == 32 && regular > 32 ? pbx_record_size(b,1) : regular;
}
static void pbx_bits_out(uint8_t *p, uint32_t *pos, uint32_t v, uint32_t width) {
    for (uint32_t i = 0; i < width; ++i, ++*pos)
        p[*pos >> 3] |= (uint8_t)(((v >> i) & 1u) << (*pos & 7u));
}
static uint32_t pbx_bits_in(const uint8_t *p, uint32_t *pos, uint32_t width) {
    uint32_t v = 0;
    for (uint32_t i = 0; i < width; ++i, ++*pos)
        v |= ((p[*pos >> 3] >> (*pos & 7u)) & 1u) << i;
    return v;
}
uint32_t pbx_encode(const PbxBank *b, const PbxFrame *live, uint32_t active, uint8_t *out, uint32_t cap) {
    uint32_t short_keys = PBX_CAP == 32 && pbx_record_size(b,0) > 32;
    uint32_t n = pbx_record_size(b,short_keys);
    if (!n || n > cap || n > PBX_CAP || !out) return 0;
    pbx_copy(out, 0, n);
    out[0] = PBX_VERSION;
    out[1] = (uint8_t)(b->flags | (short_keys ? PBX_SHORT_KEYS : 0));
    for (uint32_t i = 0; i < 3; ++i) {
        uint32_t m = live && i == active ? live->mask : b->mask[i];
        out[2+i] = (uint8_t)((m & 15u) | ((m >> 1) & 240u));
    }
    out[5] = b->count;
    uint32_t pos = 48;
    if (b->flags & PBX_PVOL) {
        for (uint32_t i = 0; i < 3; ++i)
            pbx_bits_out(out, &pos, live && i == active ? live->volume : b->volume[i], 7);
    }
    for (uint32_t j = 0; j < b->count; ++j) {
        const PbxBinding *l = b->link + j;
        uint32_t width = pbx_scale(l->token, l->param)->bits;
        uint32_t code = 3;
        if (j && short_keys) {
            code = pbx_key_code(l-1,l);
            pbx_bits_out(out,&pos,code,2);
        }
        if (code == 3) pbx_bits_out(out,&pos,((uint32_t)l->token << 3) | l->param,10);
        else if (code == 2) pbx_bits_out(out,&pos,l->param,3);
        /* Constant column offsets avoid an invalid FP base register for
         * indexed half-word loads in GCC 16.2's NDS32 hard-float backend. */
        uint32_t cols = short_keys ? pbx_columns(b->flags) : 7u;
        /* A moving EXP value is neither a scene edit nor a SAVE override. */
        uint32_t edit = live && live->v[j] != PBX_UNKNOWN;
        pbx_bits_out(out,&pos,edit && active==0 ? live->v[j] : l->value[0],width);
        if (cols & 2u) pbx_bits_out(out,&pos,edit && active==1 ? live->v[j] : l->value[1],width);
        if (cols & 4u) pbx_bits_out(out,&pos,edit && active==2 ? live->v[j] : l->value[2],width);
    }
    pbx_put16(out + n - 2, pbx_crc(out, n - 2));
    return n;
}

/* v1 had two optional keys, each with a full 32-bit public model ID.
 * Densify holes but never remap the BASE / SC1 / SC2 identities. */
static uint32_t pbx_decode_v1(PbxBank *b, const uint8_t *p) {
    if (p[1] & 224u) return 0;
    for (uint32_t i = 0; i < 3; ++i) b->mask[i] = pbx_le16(p + 2 + 2*i);
    for (uint32_t j = 0; j < 2; ++j) {
        const uint8_t *q = p + 8 + 8*j;
        if (!q[0]) {
            for (uint32_t k = 1; k < 8; ++k) if (q[k]) return 0;
            continue;
        }
        PbxBinding *l = b->link + b->count++;
        l->token = (uint8_t)pbx_token((q[0]-1u) >> 3, pbx_le32(q + 1));
        l->param = (uint8_t)((q[0]-1u) & 7u);
        if (pbx_model(l->token)->trait[l->param] != 1) return 0;
        for (uint32_t i = 0; i < 3; ++i) l->value[i] = q[5+i];
    }
    return 1;
}
static uint32_t pbx_decode_v2(PbxBank *b, const uint8_t *p, uint32_t end) {
    uint32_t short_keys = p[1] & PBX_SHORT_KEYS;
    if (p[5] > PBX_BINDINGS || (short_keys && (end > 240u || (p[1] & PBX_PVOL)))) return 0;
    b->flags &= 127u;
#ifndef PBX_PLATFORM_V2
    if (p[1] & PBX_PVOL) return 0; /* preserve unsupported private records */
#endif
    b->count = p[5];
    for (uint32_t i = 0; i < 3; ++i) b->mask[i] = (uint16_t)((p[2+i]&15u) | ((p[2+i]&240u)<<1));
    uint32_t pos = 48;
    if (b->flags & PBX_PVOL) {
        if (pos + 21 > end) return 0;
        for (uint32_t i = 0; i < 3; ++i) {
            b->volume[i] = (uint8_t)pbx_bits_in(p, &pos, 7);
            if (b->volume[i] > 100 || (b->volume[i] && !(b->flags & (1u << i)))) return 0;
        }
    }
    for (uint32_t j = 0; j < b->count; ++j) {
        PbxBinding *l = b->link + j;
        uint32_t code = 3;
        if (short_keys && j) {
            if (pos+2 > end) return 0;
            code = pbx_bits_in(p,&pos,2);
        }
        if (code == 3) {
            if (pos+10 > end) return 0;
            uint32_t key = pbx_bits_in(p,&pos,10);
            l->token = (uint8_t)(key >> 3);
            l->param = (uint8_t)(key & 7u);
        } else {
            if (!j || (code == 2 && pos+3 > end)) return 0;
            l->token = l[-1].token;
            l->param = (uint8_t)(code == 2 ? pbx_bits_in(p,&pos,3) : l[-1].param + code + 1u);
        }
        if (short_keys && j && code != pbx_key_code(l-1,l)) return 0;
        uint32_t w = pbx_scale(l->token,l->param)->bits;
        uint32_t cols = short_keys ? pbx_columns(b->flags) : 7u;
        if (!w || pos + w*(cols == 7 ? 3u : 2u) > end) return 0;
        l->value[0] = (uint16_t)pbx_bits_in(p,&pos,w);
        if (cols & 2u) l->value[1] = (uint16_t)pbx_bits_in(p,&pos,w);
        if (cols & 4u) l->value[2] = (uint16_t)pbx_bits_in(p,&pos,w);
    }
    if (short_keys && pbx_record_size(b,0) <= 32) return 0;
    return end-pos < 8 && !pbx_bits_in(p, &pos, end-pos);
}
uint32_t pbx_decode(PbxBank *b, const uint8_t *p, uint32_t n) {
    if (!p || n < 8 || n > PBX_CAP || pbx_crc(p, n-2) != pbx_le16(p+n-2)) return 0;
    pbx_copy(b, 0, sizeof *b);
    b->flags = p[1];
    uint32_t selected = pbx_selected(b);
    if (!(b->flags & 1u) || selected >= 3 || !(b->flags & (1u << selected))) return 0;
    if (p[0] == 1) {
        if (n != 26 || !pbx_decode_v1(b, p)) return 0;
    } else if (p[0] != PBX_VERSION || !pbx_decode_v2(b, p, 8u*(n-2))) return 0;
    for (uint32_t i = 0; i < 3; ++i)
        if ((b->mask[i] & ~PBX_MANAGED) || (b->mask[i] && !(b->flags & (1u << i)))) return 0;
    for (uint32_t j = 0; j < b->count; ++j) {
        const PbxBinding *l = b->link + j;
        const PbxScale *scale = pbx_scale(l->token, l->param);
        for (uint32_t i = 0; i < 3; ++i)
            if (l->value[i] > scale->high - scale->low ||
                (l->value[i] && !(b->flags & (1u << i)))) return 0;
        for (uint32_t k = 0; k < j; ++k) {
            const PbxBinding *other = b->link + k;
            if (pbx_model(l->token)->block == pbx_model(other->token)->block &&
                (l->token != other->token || l->param == other->param)) return 0;
        }
    }
    return pbx_size(b) <= PBX_CAP;
}
