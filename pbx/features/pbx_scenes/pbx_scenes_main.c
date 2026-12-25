/* PBx Guitar. ABI 3 handlers run under the framework's per-feature gate.
 * All sound changes go through the existing public setters and readback.
 * The working frames are private state, never large stack allocations. */
#include "pbx_scenes.h"

uint32_t pbx_scenes_ready(const PbxState *s) {
    return s && !s->waiting && s->owner < 100 && s->owner == gp50_preset_number();
}
/* PRE's COMP has public ID zero on this particular catalogue. ABI 3
 * also uses zero for an empty slot. Only admit a bypass change when
 * the live parameter service confirms both expected names, and the
 * zero and COMP4 ordinals agree. Never send zero to block_select().
 * Keep the V2 model dictionary frozen. COMP has no parameter token. */
uint32_t pbx_scenes_present(uint32_t block) {
    if (block>=GP50_BLOCKS) return 0;
    if (gp50_block_model(block)) return 1;
    if (block!=GP50_PRE || gp50_param_count(block)!=2 ||
        gp50_block_model_count(block)<2 || gp50_block_model_at(block,0)!=0 ||
        gp50_block_model_at(block,1)!=1) return 0;
    char value[10];
    for (uint32_t p=0;p<2;++p) {
        const char *expect=p ? "VOL" : "Sustain";
        uint32_t n=p ? 3u : 7u;
        if (gp50_param_name(block,p,value,sizeof value)!=n) return 0;
        for (uint32_t j=0;j<=n;++j) if (value[j]!=expect[j]) return 0;
    }
    return 1;
}

static uint16_t pbx_enabled(void) {
    uint32_t mask = 0;
    for (uint32_t i = 0; i < GP50_BLOCKS; ++i)
        if (gp50_block_enabled(i)) mask |= 1u << i;
    return (uint16_t)mask;
}
static float pbx_number(const PbxScale *scale, uint32_t index) {
    int32_t ticks = scale->low + (int32_t)index;
    return scale->step ? (float)(ticks * scale->step) : (float)ticks * 0.1f;
}
static uint32_t pbx_read_param(uint32_t token, uint32_t p, uint16_t *out) {
    const PbxModel *model = pbx_model(token);
    const PbxScale *scale = pbx_scale(token, p);
    uint32_t b = model->block;
    if (!scale->bits || gp50_block_model(b) != model->id || p >= gp50_param_count(b)) return 0;
    float lo, hi, step, value;
    if (gp50_param_range(b, p, &lo, &hi, &step) != GP50_OK ||
        lo != pbx_number(scale, 0) || hi != pbx_number(scale, (uint32_t)(scale->high - scale->low)) ||
        step != (scale->step ? (float)scale->step : 0.1f)) return 0;
    uint32_t sync = model->trait[p] >> 4;
    if (sync && (gp50_param_get(b, sync - 1, &value) != GP50_OK || value != 0.0f)) return 0;
    if (gp50_param_get(b, p, &value) != GP50_OK || !(value >= lo && value <= hi)) return 0;
    uint32_t v = (uint32_t)((value - lo) / step + 0.5f);
    float err = value - pbx_number(scale, v);
    if (scale->step ? err != 0.0f : !(err >= -0.00001f && err <= 0.00001f)) return 0;
    *out = (uint16_t)v;
    return 1;
}
static uint32_t pbx_owned(const gp50_expression *e, uint32_t b, uint32_t p) {
    return e->enabled && e->block == b && e->param == p;
}
static uint32_t pbx_observe(const PbxState *s, PbxFrame *live) {
    if (!pbx_scenes_ready(s)) return 0;
    for (uint32_t b = 0; b < GP50_BLOCKS; ++b)
        if ((PBX_MANAGED & (1u << b)) && gp50_block_model(b) != s->chain[b]) return 0;
    gp50_expression e;
    if (s->bank.count && gp50_expression_get(0, &e) != GP50_OK) return 0;
    live->mask = pbx_enabled();
    live->volume = 0;
#ifdef PBX_PLATFORM_V2
    if (s->bank.flags & PBX_PVOL) {
        uint32_t v = gp50_pbx_patch_volume_get();
        if (v > 100) return 0;
        live->volume = (uint8_t)v;
    }
#endif
    for (uint32_t j = 0; j < s->bank.count; ++j) {
        const PbxBinding *l = s->bank.link + j;
        const PbxModel *m = pbx_model(l->token);
        if (pbx_owned(&e, m->block, l->param)) {
            /* EXP may move between any two reads. Preserve its stored scene
             * values, even for a previously bound row. Still enforce identity. */
            if (gp50_block_model(m->block) != m->id || l->param >= gp50_param_count(m->block)) return 0;
            live->v[j] = PBX_UNKNOWN;
        } else if (!pbx_read_param(l->token, l->param, live->v + j)) return 0;
    }
    return pbx_scenes_ready(s);
}
uint32_t pbx_scenes_readable(const PbxState *s) {
    PbxFrame live;
    return s && !s->opaque_n && pbx_observe(s, &live);
}
static uint8_t pbx_address(const PbxBinding *l) {
    return (uint8_t)(1u + 8u * pbx_model(l->token)->block + l->param);
}
static void pbx_store(PbxBank *b, uint32_t i, const PbxFrame *f, uint8_t preserve) {
    uint32_t fresh = !(b->flags & (1u << i));
    b->flags |= (uint8_t)(1u << i);
    b->mask[i] = f->mask & PBX_MANAGED;
    b->volume[i] = f->volume;
    for (uint32_t j = 0; j < b->count; ++j) {
        if (preserve && preserve == pbx_address(b->link+j)) continue;
        if (f->v[j] != PBX_UNKNOWN) b->link[j].value[i] = f->v[j];
        else if (fresh) b->link[j].value[i] = b->link[j].value[pbx_selected(b)];
    }
}
static void pbx_target(PbxState *s, uint32_t i) {
    s->goal.volume = s->bank.volume[i];
    s->goal.mask = (uint16_t)(s->bank.mask[i] | (s->before.mask & ~PBX_MANAGED));
    for (uint32_t j = 0; j < s->bank.count; ++j)
        s->goal.v[j] = s->before.v[j] == PBX_UNKNOWN ? PBX_UNKNOWN : s->bank.link[j].value[i];
}
static uint32_t pbx_equal(const PbxBank *b, const PbxFrame *a, const PbxFrame *c) {
    if (a->mask != c->mask || a->volume != c->volume) return 0;
    for (uint32_t j = 0; j < b->count; ++j) if (a->v[j] != c->v[j]) return 0;
    return 1;
}
static uint32_t pbx_diff(const PbxState *s, const PbxFrame *live) {
    uint32_t i = s->active;
    if (i >= PBX_SCENES) return 0;
    if (s->bank.mask[i] != (live->mask & PBX_MANAGED) || s->bank.volume[i] != live->volume) return 1;
    for (uint32_t j = 0; j < s->bank.count; ++j)
        if (live->v[j] != PBX_UNKNOWN && s->bank.link[j].value[i] != live->v[j]) return 1;
    return 0;
}
static void pbx_select(PbxState *s, uint32_t i) {
    s->exp_on_entry = 0;
    for (uint32_t j=0; j<s->bank.count; ++j)
        if (s->before.v[j] == PBX_UNKNOWN) s->exp_on_entry = pbx_address(s->bank.link+j);
    s->active = (uint8_t)i;
    s->bank.flags = (uint8_t)((s->bank.flags & (7u | PBX_AUTO | PBX_PVOL)) | (i << 3));
}
static void pbx_modified(PbxState *s) {
    s->configured = s->changed = 1;
    gp50_preset_mark_modified();
}

/* Capture-as: a fresh preset seeds its eligible fields once on PRESET.
 * An explicit capture learns only differences, giving every previous slot
 * the original value. No mutation of existing slots before all checks pass. */
static void pbx_seed_block(PbxState *s, uint32_t b, const gp50_expression *e) {
    uint32_t t = pbx_token(b, gp50_block_model(b));
    s->seedtoken[b] = (uint8_t)t;
    for (uint32_t p = 0; p < 8; ++p) {
        uint16_t *v = &s->seed[b][p];
        *v = PBX_UNKNOWN;
        if (e && t && !pbx_owned(e,b,p)) (void)pbx_read_param(t,p,v);
    }
}
static void pbx_seed(PbxState *s) {
    gp50_expression e;
#ifdef PBX_PLATFORM_V2
    uint32_t vol = gp50_pbx_patch_volume_get();
    s->vol_seed = vol > 100 ? GP50_NONE : (uint8_t)vol;
#endif
    uint32_t ok = gp50_expression_get(0, &e) == GP50_OK;
    for (uint32_t b = 0; b < GP50_BLOCKS; ++b)
        pbx_seed_block(s,b,ok ? &e : 0);
}

/* Keep scenes on one stock chain. Observe all eight model IDs, including
 * bypass-only slots, even with Learn disabled. Stock SAVE also ties GPFX
 * to the CRC of this exact preset. Never select, duplicate or move a model. */
uint32_t pbx_scenes_replaced(const PbxState *s, uint32_t b) {
    if (!s || b >= GP50_BLOCKS || !(PBX_MANAGED & (1u << b))) return 0;
    uint32_t id = gp50_block_model(b);
    if (s->chain[b] != id) return 1;
    for (uint32_t j = 0; j < s->bank.count; ++j) {
        const PbxModel *m = pbx_model(s->bank.link[j].token);
        if (m->block == b && m->id != id) return 1;
    }
    return 0;
}

/* Explicit acceptance of a replacement/removal. First validate the live
 * identity and EXP owner, then compact just this block's rows. The model
 * and bypass become common to all slots. Existing unrelated drafts survive. */
static uint32_t pbx_adopt(PbxState *s, uint32_t b, uint32_t expected) {
    if (b >= GP50_BLOCKS || !(PBX_MANAGED & (1u << b))) return PBX_INVALID;
    const PbxModel *m = pbx_model(expected);
    if (expected && (!m->id || m->block != b)) return PBX_INVALID;
    uint32_t id = gp50_block_model(b), enabled = gp50_block_enabled(b);
    gp50_expression e;
    if (id != m->id || (!id && enabled && !pbx_scenes_present(b)) || !pbx_scenes_replaced(s,b) ||
        gp50_expression_get(0,&e) != GP50_OK || (e.enabled && e.block == b)) return PBX_CONFLICT;
    if (!pbx_scenes_ready(s) || id != gp50_block_model(b) || enabled != gp50_block_enabled(b))
        return PBX_STALE;
    uint32_t kept = 0;
    for (uint32_t j = 0; j < s->bank.count; ++j) {
        const PbxBinding *l = &s->bank.link[j];
        if (pbx_model(l->token)->block == b) continue;
        if (kept != j) pbx_copy(&s->bank.link[kept],l,sizeof *l);
        ++kept;
    }
    s->bank.count = (uint8_t)kept;
    for (uint32_t i = 0; i < PBX_SCENES; ++i) {
        if (!(s->bank.flags & (1u << i))) continue;
        s->bank.mask[i] = (uint16_t)((s->bank.mask[i] & ~(1u << b)) | (enabled << b));
    }
    s->chain[b] = id;
    pbx_seed_block(s,b,&e);
    pbx_modified(s);
    return PBX_OK;
}
static uint32_t pbx_bound(const PbxBank *bank, uint32_t b, uint32_t p) {
    for (uint32_t j = 0; j < bank->count; ++j)
        if (pbx_model(bank->link[j].token)->block == b && bank->link[j].param == p) return 1;
    return 0;
}
static uint32_t pbx_append(PbxBank *bank, uint32_t token, uint32_t param, uint16_t value) {
    if (bank->count >= PBX_BINDINGS) return PBX_FULL;
    PbxBinding *l = bank->link + bank->count++;
    l->token = (uint8_t)token; l->param = (uint8_t)param;
    for (uint32_t i = 0; i < PBX_SCENES; ++i)
        l->value[i] = (bank->flags & (1u << i)) ? value : 0;
    if (pbx_size(bank) > PBX_CAP) { --bank->count; return PBX_FULL; }
    return PBX_OK;
}
#ifdef PBX_PLATFORM_V2
static uint32_t pbx_volume(PbxBank *bank, uint32_t enabled, uint32_t v) {
    if (v > 100 && enabled) return PBX_CONFLICT;
    if (enabled && !(bank->flags & PBX_PVOL)) {
        bank->flags |= PBX_PVOL;
        if (pbx_size(bank) > PBX_CAP) { bank->flags &= (uint8_t)~PBX_PVOL; return PBX_FULL; }
        for (uint32_t i = 0; i < 3; ++i)
            bank->volume[i] = (bank->flags & (1u<<i)) ? (uint8_t)v : 0;
    } else if (!enabled) {
        bank->flags &= (uint8_t)~PBX_PVOL;
        pbx_copy(bank->volume, 0, sizeof bank->volume);
    }
    return PBX_OK;
}
#endif
static uint32_t pbx_learn(PbxState *s) {
#ifdef PBX_PLATFORM_V2
    if (!(s->bank.flags & PBX_PVOL) && s->vol_seed <= 100 && s->vol_seed != gp50_pbx_patch_volume_get()) {
        uint32_t rc = pbx_volume(&s->bank, 1, s->vol_seed);
        if (rc != PBX_OK) return rc;
    }
#endif
    gp50_expression e;
    if (gp50_expression_get(0, &e) != GP50_OK) return PBX_CONFLICT;
    for (uint32_t b = 0; b < GP50_BLOCKS; ++b) {
        uint32_t t = s->seedtoken[b];
        if (!t) continue;
        if (gp50_block_model(b) != pbx_model(t)->id) return PBX_CONFLICT;
        for (uint32_t p = 0; p < 8; ++p) {
            uint16_t initial = s->seed[b][p], v;
            if (initial == PBX_UNKNOWN || pbx_bound(&s->bank, b, p) || pbx_owned(&e, b, p)) continue;
            if (!pbx_read_param(t, p, &v)) return PBX_CONFLICT;
            if (initial != v && pbx_append(&s->bank, t, p, initial) != PBX_OK) return PBX_FULL;
        }
    }
    return PBX_OK;
}
static uint32_t pbx_capture(PbxState *s, uint32_t i) {
    if (i >= PBX_SCENES) return PBX_INVALID;
    uint8_t count = s->bank.count, flags = s->bank.flags;
    uint32_t rc = (s->bank.flags & PBX_AUTO) ? pbx_learn(s) : PBX_OK;
    if (rc == PBX_OK && PBX_CAP == 32) {
        uint8_t learned = s->bank.flags;
        s->bank.flags |= (uint8_t)(1u << i);
        if (pbx_size(&s->bank) > PBX_CAP) rc = PBX_FULL;
        s->bank.flags = learned;
    }
    if (rc == PBX_OK && !pbx_observe(s, &s->before)) rc = PBX_CONFLICT;
    if (rc == PBX_OK && (!pbx_observe(s, &s->check) || !pbx_equal(&s->bank, &s->before, &s->check)))
        rc = PBX_VERIFY;
    if (rc != PBX_OK) {
        if (flags != s->bank.flags) {
            s->bank.flags = flags;
            pbx_copy(s->bank.volume, 0, sizeof s->bank.volume);
        }
        s->bank.count = count; /* appended rows after count are unreachable */
        return rc;
    }
    if (s->configured && s->active == i && count == s->bank.count && flags == s->bank.flags && !pbx_diff(s, &s->before)) return PBX_OK;
    pbx_store(&s->bank, i, &s->before, 0);
    pbx_select(s, i);
    pbx_modified(s);
    return PBX_OK;
}
static uint32_t pbx_bind(PbxState *s, uint32_t j, uint32_t b, uint32_t p) {
    if (j != s->bank.count || b >= GP50_BLOCKS || p >= 8 || !(PBX_MANAGED & (1u << b))) return PBX_INVALID;
    uint32_t t = pbx_token(b, gp50_block_model(b));
    uint16_t value;
    gp50_expression e;
    if (!t || pbx_bound(&s->bank, b, p) || !pbx_observe(s, &s->before) ||
        !pbx_read_param(t, p, &value) || gp50_expression_get(0, &e) != GP50_OK ||
        pbx_owned(&e, b, p)) return PBX_CONFLICT;
    if (!pbx_scenes_ready(s)) return PBX_STALE;
    uint32_t rc = pbx_append(&s->bank, t, p, value);
    if (rc == PBX_OK) pbx_modified(s);
    return rc;
}

/* Setters may refuse or clamp a write. The only success path observes all
 * target fields, including the two stock-owned bits, and the same models.
 * Rollback is also checked and may itself be refused by stock. */
static __attribute__((noinline)) uint32_t pbx_write_frame(PbxState *s, const PbxFrame *to, uint32_t restoring) {
    gp50_expression e;
    if (gp50_expression_get(0, &e) != GP50_OK) return PBX_CONFLICT;
    for (uint32_t pass = 0; pass < 3; ++pass) {
        if (pass == 1) {
            for (uint32_t j = 0; j < s->bank.count; ++j) {
                const PbxBinding *l = s->bank.link + j;
                uint32_t b = pbx_model(l->token)->block;
                uint16_t v;
                if (!pbx_scenes_ready(s)) return PBX_STALE;
                if (gp50_expression_get(0,&e) != GP50_OK) return PBX_CONFLICT;
                uint32_t owned = pbx_owned(&e, b, l->param);
                if (owned && to->v[j] == PBX_UNKNOWN) continue;
                if (owned || to->v[j] == PBX_UNKNOWN || !pbx_read_param(l->token, l->param, &v)) {
                    if (!restoring) return PBX_CONFLICT;
                    continue;
                }
                if (v == to->v[j]) continue;
                float value = pbx_number(pbx_scale(l->token, l->param), to->v[j]);
                uint32_t rc = gp50_param_set(b, l->param, value);
                uint32_t ok = pbx_read_param(l->token, l->param, &v) && v == to->v[j];
                if (!restoring && (rc != GP50_OK || !ok)) return rc != GP50_OK ? PBX_REFUSED : PBX_VERIFY;
            }
#ifdef PBX_PLATFORM_V2
            if ((s->bank.flags & PBX_PVOL) && gp50_pbx_patch_volume_get() != to->volume) {
                if (!pbx_scenes_ready(s)) return PBX_STALE;
                uint32_t rc = gp50_pbx_patch_volume_set(to->volume);
                uint32_t ok = gp50_pbx_patch_volume_get() == to->volume;
                if (!restoring && (rc != GP50_OK || !ok)) return rc != GP50_OK ? PBX_REFUSED : PBX_VERIFY;
            }
#endif
            continue;
        }
        uint32_t on = pass == 2;
        for (uint32_t i = 0; i < GP50_BLOCKS; ++i) {
            if (!(PBX_MANAGED & (1u << i)) || ((to->mask >> i) & 1u) != on ||
                gp50_block_enabled(i) == on) continue;
            if (!pbx_scenes_ready(s)) return PBX_STALE;
            if (gp50_expression_get(0,&e) != GP50_OK) return PBX_CONFLICT;
            if (!pbx_scenes_present(i) || gp50_block_model(i) != s->models[i] || (e.enabled && e.block == i) ||
                (i == GP50_AMP && gp50_block_enabled(GP50_NS))) {
                if (!restoring) return PBX_CONFLICT;
                continue;
            }
            uint32_t rc = gp50_block_set_enabled(i, on);
            uint32_t ok = gp50_block_enabled(i) == on;
            if (!restoring && (rc != GP50_OK || !ok)) return rc != GP50_OK ? PBX_REFUSED : PBX_VERIFY;
        }
    }
    return PBX_OK;
}
static uint32_t pbx_verify_frame(PbxState *s, const PbxFrame *to) {
    if (!pbx_scenes_ready(s)) return PBX_STALE;
    if (!pbx_observe(s, &s->check) || !pbx_equal(&s->bank, &s->check, to)) return PBX_VERIFY;
    for (uint32_t i = 0; i < GP50_BLOCKS; ++i)
        if (gp50_block_model(i) != s->models[i]) return PBX_VERIFY;
    return PBX_OK;
}
static uint32_t pbx_recall(PbxState *s, uint32_t i, uint32_t panel_reload) {
    if (i >= PBX_SCENES || !(s->bank.flags & (1u << i))) return PBX_MISSING;
    if (!pbx_observe(s, &s->before)) return PBX_CONFLICT;
    if (i == s->active && !panel_reload) return PBX_OK; /* repeated CC preserves edits */
    pbx_target(s, i);
    uint32_t changed = s->before.mask ^ s->goal.mask;
    if ((changed & (1u << GP50_AMP)) && (s->before.mask & (1u << GP50_NS))) return PBX_CONFLICT;
    gp50_expression e;
    if (gp50_expression_get(0, &e) != GP50_OK) return PBX_CONFLICT;
    for (uint32_t b = 0; b < GP50_BLOCKS; ++b) {
        s->models[b] = gp50_block_model(b);
        if ((changed & (1u << b)) && (!pbx_scenes_present(b) || (e.enabled && e.block == b))) return PBX_CONFLICT;
    }
    if (!pbx_scenes_ready(s)) return PBX_STALE;
    uint32_t rc = pbx_write_frame(s, &s->goal, 0);
    if (rc == PBX_OK) rc = pbx_verify_frame(s, &s->goal);
    if (rc != PBX_OK) {
        if (!pbx_scenes_ready(s)) { s->active = GP50_NONE; return PBX_STALE; }
        if (pbx_write_frame(s, &s->before, 1) != PBX_OK ||
            pbx_verify_frame(s, &s->before) != PBX_OK) {
            s->active = GP50_NONE;
            s->recovery = 1;
            return PBX_PARTIAL;
        }
        return rc;
    }
    /* Releasing EXP must not make its last position an implicit draft.
     * Explicit capture or SAVE can still take that value after release. */
    if (i != s->active && pbx_diff(s, &s->before)) pbx_store(&s->bank, s->active, &s->before, s->exp_on_entry);
    s->recovery = 0;
    pbx_select(s, i);
    pbx_modified(s);
    return PBX_OK;
}

static uint32_t pbx_run(PbxState *s, uint32_t action, uint32_t i, uint32_t b, uint32_t p) {
    if (!pbx_scenes_ready(s)) return PBX_STALE;
    if (s->opaque_n) return PBX_BAD_DATA;
    if (action == PBX_RECALL) return pbx_recall(s, i, b == PBX_PANEL_RELOAD && s->active == i);
    if (action == PBX_ADOPT) return pbx_adopt(s,i,b);
    if (s->recovery && action != PBX_UNBIND) return PBX_PARTIAL;
    if (action == PBX_CAPTURE) return pbx_capture(s, i);
    if (action == PBX_BIND) return pbx_bind(s, i, b, p);
#ifdef PBX_PLATFORM_V2
    if (action == PBX_VOLUME && i < 2) {
        uint32_t rc = pbx_volume(&s->bank, i, gp50_pbx_patch_volume_get());
        if (rc == PBX_OK) {
            if (!i) s->bank.flags &= (uint8_t)~PBX_AUTO;
            pbx_modified(s);
        }
        return rc;
    }
#endif
    if (action == PBX_LEARN && i < 2) {
        if (i) { pbx_seed(s); s->bank.flags |= PBX_AUTO; }
        else s->bank.flags &= (uint8_t)~PBX_AUTO;
    } else if (action == PBX_UNBIND && i < s->bank.count) {
        --s->bank.count;
        for (uint32_t j = i; j < s->bank.count; ++j)
            pbx_copy(s->bank.link + j, s->bank.link + j + 1, sizeof(PbxBinding));
        s->bank.flags &= (uint8_t)~PBX_AUTO; /* do not relearn a removed control */
    } else if (action == PBX_CLEAR && i && i < PBX_SCENES) {
        if (!(s->bank.flags & (1u << i))) return PBX_MISSING;
        if (s->active == i || pbx_selected(&s->bank) == i) return PBX_CONFLICT;
        s->bank.flags &= (uint8_t)~(1u << i);
        s->bank.mask[i] = 0;
        s->bank.volume[i] = 0;
        for (uint32_t j = 0; j < s->bank.count; ++j) s->bank.link[j].value[i] = 0;
    } else return PBX_INVALID;
    pbx_modified(s);
    return PBX_OK;
}
uint32_t pbx_scenes_command(PbxState *s, uint32_t action, uint32_t index,
                            uint32_t block, uint32_t param, uint8_t tag) {
    if (!s) return PBX_STALE;
    s->armed = s->tx_valid = s->tx_page = 0;
    s->tag = tag;
    ++s->generation;
    s->result = (uint8_t)pbx_run(s, action, index, block, param);
#ifdef PBX_PLATFORM_V2
    if (action == PBX_RECALL || action == PBX_CAPTURE || s->result != PBX_OK)
        gp50_pbx_notice(s->result == PBX_OK && s->active == index ? index : GP50_NONE);
#endif
    return s->result;
}

/* Boot may call preset_load before stock has a current chain. Wait for PRESET.
 * Unknown or corrupt records are quarantined and returned byte-for-byte. */
void pbx_scenes_load(const gp50_ctx *ctx, const uint8_t *in, uint32_t n) {
    PbxState *s = pbx_state(ctx);
    if (!s) return;
#ifdef PBX_PLATFORM_V2
    gp50_pbx_notice(GP50_NONE);
    gp50_pbx_display(PBX_DISP_CANCEL);
#endif
    uint8_t next = (uint8_t)(s->generation + 1u);
    pbx_copy(s, 0, sizeof *s);
    s->generation = next;
    s->waiting = 1;
    s->owner = s->active = GP50_NONE;
    s->bank.flags = PBX_AUTO;
    if (!n) return;
    if (pbx_decode(&s->bank, in, n)) { s->configured = 1; return; }
    pbx_copy(&s->bank, 0, sizeof s->bank);
    s->opaque_n = in && n <= sizeof s->opaque ? (uint8_t)n : GP50_NONE;
    if (s->opaque_n != GP50_NONE) pbx_copy(s->opaque, in, n);
    s->result = PBX_BAD_DATA;
}
uint32_t pbx_scenes_event(const gp50_ctx *ctx, const gp50_event *e) {
    PbxState *s = pbx_state(ctx);
    if (!s || !e) return GP50_PASS;
    if (e->kind == GP50_EVENT_SCREEN) s->armed = 0;
    if (e->kind != GP50_EVENT_PRESET) return GP50_PASS;
    if (!s->waiting || e->index >= 100 || gp50_preset_number() != e->index) {
        s->owner = s->active = GP50_NONE;
        s->result = PBX_STALE;
        return GP50_PASS;
    }
    s->owner = e->index;
    s->waiting = 0;
    if (s->opaque_n) return GP50_PASS;
    for (uint32_t b = 0; b < GP50_BLOCKS; ++b)
        s->chain[b] = gp50_block_model(b);
    if (s->bank.flags & PBX_AUTO) pbx_seed(s);
    if (!pbx_observe(s, &s->before)) { s->result = PBX_CONFLICT; return GP50_PASS; }
    if (!s->configured) pbx_store(&s->bank, 0, &s->before, 0);
    uint32_t selected = pbx_selected(&s->bank);
    pbx_target(s, selected);
    if (pbx_equal(&s->bank, &s->before, &s->goal)) {
        pbx_select(s, selected);
        s->cursor = (uint8_t)selected;
    } else s->result = PBX_MISMATCH;
    return GP50_PASS;
}
uint32_t pbx_scenes_save(const gp50_ctx *ctx, uint8_t *out, uint32_t cap) {
    const PbxState *s = pbx_state(ctx);
    if (!out || !pbx_scenes_ready(s)) return 0;
    if (s->opaque_n) {
        if (s->opaque_n > sizeof s->opaque || cap < s->opaque_n) return 0;
        pbx_copy(out, s->opaque, s->opaque_n);
        return s->opaque_n;
    }
    if (!s->configured) return 0;
    PbxFrame live;
    uint32_t valid = s->active < PBX_SCENES && pbx_observe(s,&live);
    uint32_t n = pbx_encode(&s->bank, valid ? &live : 0, s->active, out, cap);
    if (!valid && n) {
        /* Stock SAVE cannot be vetoed. Never persist an old bypass delta
         * onto a replacement without an ID-bearing parameter row. Retain
         * incompatible rows intact so old values can be recovered. */
        uint32_t override = 0;
        for (uint32_t b = 0; b < GP50_BLOCKS; ++b)
            if ((PBX_MANAGED & (1u << b)) && s->chain[b] != gp50_block_model(b)) override |= 1u << b;
        for (uint32_t j = 0; j < s->bank.count; ++j)
            override &= ~(1u << pbx_model(s->bank.link[j].token)->block);
        if (override) {
            uint32_t m = (override & 15u) | ((override >> 1u) & 240u), enable = pbx_enabled();
            uint32_t value = (enable & 15u) | ((enable >> 1u) & 240u);
            for (uint32_t i = 0; i < PBX_SCENES; ++i)
                if (s->bank.flags & (1u << i))
                    out[2+i] = (uint8_t)((out[2+i] & ~m) | (value & m));
            pbx_put16(out+n-2,pbx_crc(out,n-2));
        }
    }
    return n;
}

/* A normal GET freezes page zero and the whole serialized bank. SET PAGE
 * is read-only and selects one continuation for the next GET. A changed
 * owner, generation, snapshot ticket or first-page CRC invalidates the host transaction. */
uint32_t pbx_scenes_set(const gp50_ctx *ctx, const uint8_t *in, uint32_t n) {
    PbxState *s = pbx_state(ctx);
    if (!in || n != PBX_SET_BYTES || !pbx_scenes_ready(s) || in[0] != PBX_VERSION ||
        in[1] != s->owner || in[2] != s->generation || !in[3]) return GP50_REFUSED;
    uint32_t op = in[4];
    if (op == PBX_PAGE) {
        uint32_t total = s->tx_hdr[13];
        if (!s->tx_valid || in[3] != s->tx_hdr[15] || !in[5] || in[5] * PBX_CHUNK >= total ||
            pbx_le16(in + 6) != pbx_crc(s->tx, PBX_CHUNK)) return GP50_REFUSED;
        s->tx_page = in[5];
        return GP50_OK;
    }
    if (op == PBX_ADOPT) {
        if (in[7] || in[5] >= GP50_BLOCKS || !(PBX_MANAGED & (1u << in[5]))) return GP50_REFUSED;
        (void)pbx_scenes_command(s, op, in[5], in[6], 0, in[3]);
        return GP50_OK;
    }
    if ((op != PBX_BIND && (in[6] || in[7])) ||
        (op != PBX_RECALL && op != PBX_LEARN && op != PBX_VOLUME && (op < PBX_CAPTURE || op > PBX_UNBIND))) return GP50_REFUSED;
    (void)pbx_scenes_command(s, op, in[5], in[6], in[7], in[3]);
    return GP50_OK;
}
uint32_t pbx_scenes_get(const gp50_ctx *ctx, uint8_t *out, uint32_t cap) {
    PbxState *s = pbx_state(ctx);
    if (!out || cap < PBX_GET_BYTES || !pbx_scenes_ready(s)) return 0;
    uint8_t *h = s->tx_hdr;
    uint32_t page = s->tx_page;
    s->tx_page = 0;
    if (!page) {
        uint32_t ok = !s->opaque_n && pbx_observe(s, &s->check);
        h[0] = PBX_VERSION; h[1] = 'P'; h[2] = 'B'; h[3] = 'x';
        h[4] = s->owner;
        h[5] = ok ? s->active : GP50_NONE;
        h[6] = s->result;
        h[7] = (uint8_t)((s->configured ? PBX_CONFIGURED : 0) |
                        (s->changed ? PBX_CHANGED_SINCE_LOAD : 0) |
                        (ok && pbx_diff(s, &s->check) ? PBX_LIVE_EDIT : 0) |
                        (s->recovery ? PBX_RECOVERY : 0) | (!ok ? PBX_LOCKED : 0));
        h[8] = s->tag;
        pbx_put16(h + 9, ok ? s->check.mask : pbx_enabled());
        h[11] = s->generation;
        h[12] = 0;
        h[13] = s->opaque_n ? 0 : (uint8_t)pbx_encode(&s->bank, ok ? &s->check : 0, s->active,
                                                      s->tx, sizeof s->tx);
        h[14] = PBX_CAP;
        if (!++h[15]) ++h[15];
        s->tx_valid = 1;
    }
    uint32_t start = page * PBX_CHUNK;
    if (!s->tx_valid || start > h[13]) return 0;
    pbx_copy(out, h, 16);
    out[12] = (uint8_t)page;
    for (uint32_t k = 0; k < PBX_CHUNK; ++k) out[16+k] = start+k < h[13] ? s->tx[start+k] : 0;
    pbx_put16(out + 38, pbx_crc(out, 38));
    return PBX_GET_BYTES;
}
