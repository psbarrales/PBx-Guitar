/* PBx front panel. One physical PARA, three rotary knobs, EXIT. No changes
 * to the firmware's SAVE, GLOBAL, DRUM, Bluetooth or A/B event semantics. */
#include "control.h"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-jump-tables")
#pragma GCC optimize("no-function-cse")
#endif

static void pn_copy(char *out, const char *s, uint32_t size) {
    uint32_t j = 0;
    while (j+1 < size && s[j]) { out[j] = s[j]; ++j; }
    out[j] = 0;
}
static uint32_t pn_delta(uint32_t i, int32_t d, uint32_t n) {
    if (!n) return 0;
    if (i >= n) i = 0;
    /* One encoder message selects at most one item. Stock accelerates
     * parameter turns separately. Avoid negating INT32_MIN. */
    return d > 0 ? (i+1 == n ? 0 : i+1) : d < 0 ? (i ? i-1 : n-1) : i;
}
static uint32_t pn_eq(const uint8_t *a, const uint8_t *b, uint32_t n) {
    for (uint32_t i=0; i<n; ++i) if (a[i] != b[i]) return 0;
    return 1;
}
static uint32_t pn_result(uint32_t code) {
    static const uint8_t msg[] = {PX_NONE,PX_NO_SCENE,PX_BAD,PX_CONFLICT,PX_CPU,PX_VERIFY,
                                  PX_PARTIAL,PX_BUSY,PX_VERIFY,PX_INVALID,PX_FULL};
    return code < sizeof msg ? msg[code] : PX_INVALID;
}
void pbxf_message(gp50_pbx_ui *u, uint32_t message) {
    u->since = gp50_millis();
    u->message = (uint8_t)message;
}
static void pn_page(gp50_pbx_ui *u, uint32_t page, uint32_t selection) {
    u->page = (uint8_t)page; u->selection = (uint8_t)selection;
    u->message = 0;
}
void pbxf_exit(gp50_pbx_ui *u) {
    u->global = u->assigned = u->scene = u->param_page = u->lock = 0;
    u->pending = u->valid = 0;
    u->panel = 0;
    pn_page(u,P_HOME,0);
}
void pbxf_global_open(gp50_pbx_ui *u) {
    pbxf_exit(u); u->global = 1; pn_page(u,P_TOOLS,0);
}
uint32_t pbxf_slot_allowed(uint32_t window, const gp50_pbx_ui *u, uint32_t ready) {
    if (!ready || !u || !u->valid || u->external) return 0;
    return u->global ? window == 9 && u->page != P_HOME : window == 3;
}

static uint32_t pn_preview_order(gp50_pbx_ui *u, const uint8_t current[10]) {
    return pn_eq(u->order,current,10) &&
           pbxf_order_preview(current,u->proposed,u->family,u->position) != P_INVALID;
}
static void pn_path(gp50_pbx_ui *u, const uint8_t order[10]) {
    PbxPath *p = &u->path; p->n = 0; p->on = 0;
    for (uint32_t j=0; j<10; ++j) {
        uint32_t b = order[j];
        uint32_t on = gp50_block_enabled(b);
        uint32_t show_new = u->page == P_POSITION && u->family == b;
        if (!show_new && !on && (!pbx_scenes_present(b) || (!u->short_layout && u->hidden < 1024 && (u->hidden & (1u << b))))) continue;
        if (on) p->on |= (uint16_t)(1u << p->n);
        p->tag[p->n++] = (uint8_t)b;
    }
}
static uint32_t pn_find(const PbxPath *path, uint32_t block) {
    for (uint32_t j=0; j<path->n; ++j) if (path->tag[j] == block) return j;
    return P_NO;
}
static uint32_t pn_pedal(uint32_t b, uint32_t p) {
    gp50_expression e;
    if (gp50_expression_get(0,&e) != GP50_OK) return 1;
    return e.enabled && e.block == b && (p == P_NO || e.param == p);
}
/* Public model lists include bank-specific IDs beyond the ordinary
 * catalogue. Match sdk/web/gp50/params.mjs::Catalog.valid for those two
 * families. A foreign ID is display-only. Legacy events go to stock. */
static uint32_t pn_foreign(unsigned b) {
    if (b!=GP50_CAB && b!=GP50_NS) return 0;
    uint32_t id=gp50_block_model(b);
    if (b==GP50_NS) return id-0x0f000000u>=80;
    return id-0x0a000000u>0x3cu && id-0x0a100000u>=20;
}
static void pn_edit_fields(gp50_pbx_ui *u) {
    uint32_t b = u->focus;
    if (pn_find(&u->path,b) == P_NO) {
        u->param_page = 0;
        if (!u->path.n) { pn_page(u,P_TOOLS,2); return; }
        b = u->focus = u->path.tag[0];
    }
    unsigned foreign = pn_foreign(b);
    uint32_t n = foreign ? 0 : gp50_param_count(b);
    u->param_count = n > 8 ? 8 : (uint8_t)n;
    if (u->param_page > (u->param_count+2u)/3u) u->param_page = 0;
    u->detail[0] = 0; gp50_block_name(b,u->detail,sizeof u->detail);
    if (foreign) pn_copy(u->detail,"ORIGINAL",sizeof u->detail);
    if (b==GP50_PRE && !gp50_block_model(b) && pbx_scenes_present(b))
        pn_copy(u->detail,"COMP",sizeof u->detail);
    for (uint32_t k=0; k<3; ++k) {
        char *key = u->key[k], *val = u->val[k];
        key[0] = val[0] = 0;
        if (!u->param_page && k < 2) {
            pn_copy(key,k ? "MODELO" : "BLOQUE",9);
            pn_copy(val,k ? u->detail : gp50_block_enabled(b) ? "ON" : "OFF",9);
        } else {
            uint32_t p = u->param_page ? (u->param_page-1u)*3+k : 0;
            if (p < u->param_count) {
                gp50_param_name(b,p,key,9);
                if (pn_pedal(b,p)) pn_copy(val,"EXP",9);
                else gp50_param_text(b,p,val,9);
            }
        }
        if (!val[0]) pn_copy(val,"-",9);
    }
}
static uint32_t pn_digest(const gp50_pbx_ui *u) {
    const unsigned char *p = (const unsigned char *)u;
    uint32_t d = 5381u;
    for (uint32_t i=0; i<sizeof(*u); ++i) d = ((d << 5) + d) ^ p[i];
    return d;
}
/* Returns nonzero when the retained view has changed. The epoch check in
 * the platform adapter precludes reading a replacement preset mid-load. */
uint32_t pbxf_sync(gp50_pbx_ui *u, PbxState *s) {
    if (!u || !s || !pbx_scenes_ready(s)) return 0;
    uint32_t stamp = pn_digest(u);
    uint8_t raw[10];
    if (!pbxf_read_order(raw) || !pbxf_order_ok(raw)) {
        uint32_t redraw = u->valid;
        pbxf_exit(u);
        return redraw;
    }
    /* 0x21970 passes the current preset verbatim to 0x27870 ("%02d").
     * save_owner uses a separate +1 sentinel. Never display that sentinel. */
    if (u->valid && u->number != s->owner) pbxf_exit(u);
    u->number = s->owner;
    if (u->message && gp50_elapsed_ms(gp50_millis(),u->since) >= 1800u) u->message = 0;
    u->active = (s->opaque_n || s->recovery) ? P_NO : s->active;
    u->slots = (uint8_t)(s->bank.flags & 7u); u->bindings = s->bank.count;
    if (u->oldgen != s->generation || u->pending) {
        u->oldgen = s->generation;
        if (s->result) pbxf_message(u,pn_result(s->result));
        u->pending = 0;
    }
    if (u->page == P_HOME) pbxf_read_home(u);
    else u->flags = (uint8_t)((u->flags & ~P_DIRTY) | (pbxf_dirty() ? P_DIRTY : 0));
    if (u->page == P_PERF) pbxf_metrics(u);
    u->flags = (uint8_t)((u->flags & ~(P_AUTO|P_PVOL)) |
                         ((s->bank.flags & PBX_AUTO) ? P_AUTO : 0u) |
                         ((s->bank.flags & PBX_PVOL) ? P_PVOL : 0u));
    if (u->page == P_MOVE || u->page == P_POSITION) {
        if (pn_preview_order(u,raw)) pn_path(u,u->proposed);
        else { pn_page(u,P_TOOLS,1); pn_path(u,raw); pbxf_message(u,PX_CONFLICT); }
    } else {
        pn_path(u,raw);
        if (u->page == P_EDIT) pn_edit_fields(u);
    }
    u->valid = 1;
    return pn_digest(u) != stamp;
}

/* The hardware adapter never advertises a fictitious second algorithm.
 * Only an exact identity match reaches the same CPU-gated setter as stock. */
uint32_t pbxf_indexed(gp50_pbx_ui *u, uint32_t cc, uint32_t value) {
    if (!u || !u->indexed || value > 127u || pbxf_family(cc) == P_NO) return 4;
    uint8_t raw[10]; PbxPath p;
    if (!pbxf_read_order(raw) || !pbxf_order_ok(raw)) return 4;
    p.n = 0;
    for (unsigned j = 0; j < 10; ++j) if (pbx_scenes_present(raw[j])) p.tag[p.n++] = raw[j];
    uint32_t k = pbxf_cc_target(&p,cc,value);
    if (k == P_NO) { pbxf_message(u,PX_ABSENT); return 4; }
    uint32_t b = p.tag[k];
    if (pn_foreign(b)) { pbxf_message(u,PX_ORIGINAL); return 4; }
    if (gp50_block_set_enabled(b,value & 1u) != GP50_OK || gp50_block_enabled(b) != (value & 1u)) {
        pbxf_message(u,PX_CPU); return 4;
    }
    return 0;
}

static void pn_tool(gp50_pbx_ui *u, uint32_t which) {
    /* GLOBAL omits the editor, add and stock editor entries. */
    pn_page(u,P_TOOLS,u->global && which >= 3 ? which-2 : which);
}
static void pn_scenes(gp50_pbx_ui *u, uint32_t scene) {
    pn_page(u,P_SCENES,scene < 3 ? scene : 0);
}
static void pn_enter_edit(gp50_pbx_ui *u, uint32_t block) {
    if (!u->path.n) { pn_page(u,P_ADD,0); u->origin = P_TOOLS; u->choice = 2; return; }
    u->focus = pn_find(&u->path,block) != P_NO ? (uint8_t)block : u->path.tag[0];
    u->param_page = 0;
    pn_page(u,P_EDIT,0);
}
static void pn_confirm(gp50_pbx_ui *u, uint32_t action) {
    u->action = (uint8_t)action;
    pn_page(u,P_CONFIRM,0);
}
static void pn_start_order(gp50_pbx_ui *u, uint32_t page, uint32_t b) {
    if (!pbxf_read_order(u->order) || !pbxf_order_ok(u->order)) { pbxf_message(u,PX_FIXED); return; }
    uint32_t dest = pbxf_step(u->order,b);
    if (page == P_POSITION) {
        if (u->choice == 2 || u->current >= 10) dest = 5;
        else {
            uint32_t center = pbxf_step(u->order,u->current);
            if (dest != center) dest = center - (dest < center) + (u->choice == 0);
        }
    }
    u->position = (uint8_t)dest;
    u->focus = u->family = (uint8_t)b;
    pn_page(u,page,0);
}
static uint32_t pn_order_commit(gp50_pbx_ui *u) {
    uint8_t actual[10];
    if (!pbxf_read_order(actual) || !pn_preview_order(u,actual)) return PX_CONFLICT;
    if (pn_eq(actual,u->proposed,10)) return PX_NONE;
    pbxf_send_order(u->proposed);
    if (pbxf_read_order(actual) && pn_eq(actual,u->proposed,10)) {
        gp50_preset_mark_modified(); return PX_NONE;
    }
    if (pn_eq(actual,u->order,10)) return PX_VERIFY;
    pbxf_send_order(u->order);
    return pbxf_read_order(actual) && pn_eq(actual,u->order,10) ? PX_VERIFY : PX_PARTIAL;
}

/* Model changes go through the stock CPU gate. Never pretend a preview
 * was committed. N>S and CAB use their own tables in the original editor. */
static uint32_t pn_model_pick(gp50_pbx_ui *u, int32_t delta) {
    uint32_t b = u->family, i = u->model_index, n = u->model_count;
    if (b >= 10 || n < 1) return 0;
    for (uint32_t j=0; j<n; ++j) {
        if (delta || j) i = pn_delta(i,delta < 0 ? -1 : 1,n);
        uint32_t id = gp50_block_model_at(b,i);
        if (!id && (i || u->expected || !pbx_scenes_present(b))) continue;
        if (id != u->expected && !pbx_token(b,id)) continue;
        u->next_id = id;
        u->model_index = (uint8_t)i;
        u->detail[0] = 0;
        pbxf_ordinal_name(b,i,u->detail,sizeof u->detail);
        if (!u->detail[0]) pn_copy(u->detail,"MODELO",sizeof u->detail);
        return 1;
    }
    return 0;
}
static void pn_begin_model(gp50_pbx_ui *u, uint32_t b, uint32_t adding, int32_t delta) {
    if (b >= 10) { pbxf_message(u,PX_INVALID); return; }
    if (pn_foreign(b) || (b==GP50_AMP && pn_foreign(GP50_CAB))) {
        pbxf_message(u,PX_ORIGINAL); return;
    }
    if (adding && gp50_block_enabled(b)) { pbxf_message(u,PX_ALREADY); return; }
    uint32_t id = gp50_block_model(b);
    if (b == GP50_NS || b == GP50_CAB) {
        if (adding && id) {
            u->family = (uint8_t)b; u->expected = u->next_id = id;
            u->action = OP_INSERT;
            gp50_block_name(b,u->detail,sizeof u->detail);
            pn_start_order(u,P_POSITION,b);
        } else pbxf_message(u,PX_ORIGINAL);
        return;
    }
    uint32_t n = gp50_block_model_count(b);
    if (!n || n > 255 || (!adding && !pbx_scenes_present(b))) { pbxf_message(u,PX_ORIGINAL); return; }
    u->family = (uint8_t)b;
    u->expected = id;
    u->model_count = (uint8_t)n;
    u->model_index = 0;
    for (uint32_t i=0; i<n; ++i) if (gp50_block_model_at(b,i) == id) {
        u->model_index = (uint8_t)i; break;
    }
    if (!pn_model_pick(u,delta)) { pbxf_message(u,PX_ORIGINAL); return; }
    u->action = adding ? OP_INSERT : OP_MODEL; pn_page(u,P_MODEL,0);
}
static uint32_t pn_model_apply(gp50_pbx_ui *u, PbxState *s) {
    unsigned b = u->family;
    if (b >= 10 || gp50_block_model(b) != u->expected) return PX_CONFLICT;
    if (pn_foreign(b) || (b==GP50_AMP && pn_foreign(GP50_CAB))) return PX_ORIGINAL;
    if (u->expected == u->next_id) return pbx_scenes_present(b) ? PX_NONE : PX_CONFLICT;
    if (!u->next_id) return PX_INVALID;
    if (pn_pedal(b,P_NO)) return PX_EXP;
    uint32_t t = pbx_token(b,u->next_id);
    if (!t || gp50_block_model_at(b,u->model_index) != u->next_id || s->opaque_n || s->recovery)
        return PX_CONFLICT;
    if (gp50_block_select(b,u->next_id) != GP50_OK || gp50_block_model(b) != u->next_id)
        return gp50_block_model(b) == u->expected ? PX_CPU : PX_PARTIAL;
    gp50_preset_mark_modified();
    return PX_NONE;
}
static uint32_t pn_enable(uint32_t b, uint32_t on) {
    if (pn_foreign(b)) return PX_ORIGINAL;
    if (!pbx_scenes_present(b)) return PX_ABSENT;
    if (gp50_block_enabled(b) == on) return PX_NONE;
    if (gp50_block_set_enabled(b,on) != GP50_OK || gp50_block_enabled(b) != on) return PX_CPU;
    gp50_preset_mark_modified(); return PX_NONE;
}
static void pn_toggle(gp50_pbx_ui *u, uint32_t on) {
    unsigned b = u->focus;
    if (on && !gp50_block_enabled(b) &&
        ((b == GP50_NS && (gp50_block_enabled(GP50_AMP) || gp50_block_enabled(GP50_CAB))) ||
        ((b == GP50_AMP || b == GP50_CAB) && gp50_block_enabled(GP50_NS)))) {
        u->family = (uint8_t)b; u->expected = gp50_block_model(b); pn_confirm(u,OP_TOGGLE); return;
    }
    unsigned msg = pn_enable(b,on);
    if (msg) pbxf_message(u,msg);
}
/* Commit is deliberately conservative. After an admitted model replacement
 * stock can reset its parameters. A subsequent refusal is reported as a
 * partial edit, never as a rollback we cannot verify. */
static uint32_t pn_can_insert(gp50_pbx_ui *u) {
    uint8_t actual[10];
    uint32_t b=u->family;
    return b<10 && !u->short_layout && u->hidden<1024 && !gp50_block_enabled(b) &&
           pbxf_read_order(actual) && pn_preview_order(u,actual);
}
static uint32_t pn_insert(gp50_pbx_ui *u) {
    uint32_t b=u->family;
    if (!pn_can_insert(u) || gp50_block_model(b)!=u->next_id)
        return u->expected==u->next_id ? PX_CONFLICT : PX_PARTIAL;
    uint32_t rc=pn_enable(b,1);
    if (rc) return u->expected == u->next_id ? rc : PX_PARTIAL;
    rc = pn_order_commit(u);
    if (rc) {
        if (pn_enable(b,0) || u->expected != u->next_id || b==GP50_NS || b==GP50_AMP || b==GP50_CAB)
            return PX_PARTIAL;
        return rc;
    }
    u->hidden &= (uint16_t)~(1u << b);
    gp50_preset_mark_modified();
    return PX_NONE;
}
static unsigned pn_row(const PbxState *s, unsigned key) {
    for (unsigned j=0; j<s->bank.count; ++j) {
        const PbxBinding *l = &s->bank.link[j];
        if (pbx_model(l->token)->block*8u + l->param == key) return j;
    }
    return P_NO;
}
static void pn_bind_pick(gp50_pbx_ui *u, const PbxState *s, int32_t d) {
    unsigned key = u->selection;
    for (unsigned j=0; j<80; ++j) {
        key = pn_delta(key,d,80);
        unsigned b = key/8, p = key%8;
        if (!(PBX_MANAGED & (1u<<b))) continue;
        unsigned i = pn_row(s,key), t = pbx_token(b,gp50_block_model(b));
        if (i == P_NO && (!t || !pbx_scale(t,p)->bits || p>=gp50_param_count(b))) continue;
        u->family = (uint8_t)b; u->choice = (uint8_t)i;
        u->expected = gp50_block_model(b);
        u->detail[0] = 0;
        if (i != P_NO && s->bank.link[i].token != t) pn_copy(u->detail,"MODELO PREVIO",sizeof u->detail);
        else gp50_param_name(b,p,u->detail,sizeof u->detail);
        u->current = (uint8_t)key;
        pn_page(u,P_BIND,key); return;
    }
    pn_page(u,P_OPTIONS,3); pbxf_message(u,PX_UNAVAILABLE);
}

/* The command is consumed synchronously by pfw_route before releasing
 * the same feature gate. Returning it unwinds the entire input stack
 * before the deeper scene transaction (including its rollback) runs. */
static uint32_t pn_request(unsigned op,unsigned index,unsigned b,unsigned param) {
    return P_REQUEST | op | (index<<8) | (b<<16) | (param<<24);
}
static uint32_t pn_finish(gp50_pbx_ui *u, PbxState *s, uint32_t fail) {
    unsigned a=u->action, b=u->family, scene=u->scene, ok=PX_LEARN;
    if (a==OP_CAPTURE || a==OP_CLEAR || a==OP_LOAD) {
        if (!fail && a!=OP_CLEAR && s->active!=scene) fail=PX_VERIFY;
        if (!fail && a!=OP_CLEAR) {
            ok=a==OP_CAPTURE ? PX_CAPTURED : PX_RECALLED;
            if (u->global) pn_scenes(u,scene);
            else pbxf_exit(u);
        } else pn_scenes(u,scene);
    } else if (a==OP_LEARN || a==OP_VOLUME) {
        pn_page(u,P_OPTIONS,a==OP_LEARN ? 0 : 2);
    } else if (a==OP_BIND || a==OP_FREE) {
        u->selection=(uint8_t)(u->current ? u->current-1 : 79); pn_bind_pick(u,s,1);
    } else if (a==OP_REPAIR) {
        ok=PX_REPAIRED; pn_page(u,P_OPTIONS,1);
    } else if (a==OP_TOGGLE) {
        ok=PX_NONE; pn_enter_edit(u,b);
    } else if (a==OP_MODEL || a==OP_INSERT) {
        if (!fail && a==OP_INSERT) fail=pn_insert(u);
        ok=a==OP_MODEL ? PX_MODEL : PX_INSERTED;
        pn_page(u,P_EDIT,0); u->focus=(uint8_t)b; u->param_page=0;
    } else if (a==OP_REMOVE) {
        ok=PX_HIDDEN; pn_tool(u,1);
    } else fail=PX_INVALID;
    if (fail || ok) pbxf_message(u,fail ? fail : ok);
    return 1;
}
void pbxf_complete(gp50_pbx_ui *u,PbxState *s,uint32_t code) {
    uint32_t fail=pn_result(code);
    /* Failure to reconcile the previously accepted stock model is
     * necessarily a partial change, even on a clean bank rollback. */
    if (fail && (u->action==OP_MODEL || u->action==OP_INSERT)) fail=PX_PARTIAL;
    (void)pn_finish(u,s,fail);
    /* The panel already translated this exact transaction, including a
     * partial model change. Only later notifications may supersede it. */
    u->oldgen=s->generation; u->pending=0;
}
static uint32_t pn_apply(gp50_pbx_ui *u, PbxState *s) {
    unsigned a=u->action, b=u->family, fail=PX_NONE;
    if (s->opaque_n && a!=OP_TOGGLE) { pbxf_message(u,PX_BAD); return 1; }
    if (u->lock!=s->generation) {
        pn_tool(u,0); pbxf_message(u,PX_CHANGED); return 1;
    }
    if (a==OP_CAPTURE || a==OP_CLEAR || a==OP_LOAD) {
        unsigned op=a==OP_CAPTURE ? PBX_CAPTURE : a==OP_CLEAR ? PBX_CLEAR : PBX_RECALL;
        return pn_request(op,u->scene,op==PBX_RECALL && u->active==u->scene ? PBX_PANEL_RELOAD : 0,0);
    }
    if (a==OP_LEARN || a==OP_VOLUME) {
        unsigned flag=a==OP_LEARN ? PBX_AUTO : PBX_PVOL;
        return pn_request(a==OP_LEARN ? PBX_LEARN : PBX_VOLUME,!(s->bank.flags & flag),0,0);
    }
    if (a==OP_BIND || a==OP_FREE) {
        unsigned key=u->current, row=pn_row(s,key);
        if (row!=u->choice || b!=key/8 || gp50_block_model(b)!=u->expected) fail=PX_CONFLICT;
        else if (a==OP_BIND) return pn_request(PBX_BIND,s->bank.count,b,key%8);
        else return pn_request(PBX_UNBIND,row,0,0);
    } else if (a==OP_REPAIR) {
        unsigned t=pbx_token(b,u->expected);
        if (gp50_block_model(b)!=u->expected || (!t && u->expected)) fail=PX_CONFLICT;
        else return pn_request(PBX_ADOPT,b,t,0);
    } else if (a==OP_TOGGLE) {
        fail=u->expected!=gp50_block_model(b) ? PX_CONFLICT : pn_enable(b,1);
    } else if (a==OP_MODEL || a==OP_INSERT) {
        if (a==OP_INSERT && !pn_can_insert(u)) fail=PX_CONFLICT;
        else {
            fail=pn_model_apply(u,s);
            if (!fail && u->next_id!=u->expected && pbx_scenes_replaced(s,b))
                return pn_request(PBX_ADOPT,b,pbx_token(b,u->next_id),0);
        }
    } else if (a==OP_REMOVE) {
        if (b>=10 || u->short_layout || u->hidden>=1024 || u->expected!=gp50_block_model(b)) fail=PX_CONFLICT;
        else if (pn_pedal(b,P_NO)) fail=PX_EXP;
        else if (!(fail=pn_enable(b,0))) {
            u->hidden|=(uint16_t)(1u<<b); gp50_preset_mark_modified();
        }
    } else fail=PX_INVALID;
    return pn_finish(u,s,fail);
}
static void pn_back(gp50_pbx_ui *u) {
    switch (u->page) {
        case P_SCENES: pn_tool(u,0); break;
        case P_ACTION: pn_scenes(u,u->scene); break;
        case P_EDIT: pn_tool(u,1); break;
        case P_CONTEXT: pn_page(u,P_EDIT,0); break;
        case P_ADD:
            u->focus = u->current;
            if (u->origin == P_TOOLS) pn_tool(u,2);
            else pn_page(u,P_CONTEXT,u->choice);
            break;
        case P_THEME: pn_tool(u,3); break;
        case P_MIDI: pn_tool(u,4); break;
        case P_PERF: pn_tool(u,6); break;
        case P_OPTIONS: pn_tool(u,5); break;
        case P_REPAIR: pn_page(u,P_OPTIONS,1); break;
        case P_BIND: pn_page(u,P_OPTIONS,3); break;
        case P_MOVE: pn_page(u,P_CONTEXT,3); break;
        case P_POSITION:
            if (u->family == GP50_CAB || u->family == GP50_NS) pn_page(u,P_ADD,u->family==GP50_CAB ? 5 : 3);
            else pn_page(u,P_MODEL,0);
            break;
        case P_MODEL:
            if (u->action == OP_INSERT) {
                unsigned j = 0;
                while (j<9 && pbxf_family(j+48) != u->family) ++j;
                u->focus = u->current; pn_page(u,P_ADD,j);
            } else if (u->origin == P_EDIT) pn_page(u,P_EDIT,0);
            else pn_page(u,P_CONTEXT,4);
            break;
        case P_CONFIRM:
            switch (u->action) {
                case OP_CAPTURE: case OP_CLEAR: case OP_LOAD:
                    pn_page(u,P_ACTION,u->action==OP_CLEAR ? 2 : u->action == OP_CAPTURE ? 1 : 0); break;
                case OP_MODEL: pn_page(u,P_MODEL,0); break;
                case OP_INSERT: pn_page(u,P_POSITION,0); break;
                case OP_REMOVE: pn_page(u,P_CONTEXT,5); break;
                case OP_TOGGLE: pn_page(u,P_EDIT,0); break;
                case OP_REPAIR: pn_page(u,P_REPAIR,u->choice); break;
                case OP_LEARN: case OP_VOLUME: pn_page(u,P_OPTIONS,u->action == OP_VOLUME ? 2 : 0); break;
                case OP_BIND: case OP_FREE: pn_page(u,P_BIND,u->current); break;
                default: pn_tool(u,0); break;
            }
            break;
        default: pbxf_exit(u); break;
    }
}
static void pn_encoder(gp50_pbx_ui *u, PbxState *s, int32_t d) {
    unsigned n = 0;
    switch (u->page) {
        case P_TOOLS: n = u->global ? 5 : 8; break;
        case P_SCENES: n = 3; break;
        case P_ACTION:
            if (!(u->slots & (1u<<u->scene))) { u->selection=1; return; }
            n = u->scene ? 3 : 2; break;
        case P_OPTIONS: case P_THEME: n = 4; break;
        case P_MIDI: n = 2; break;
        case P_CONTEXT: n = 7; break;
        case P_ADD: case P_REPAIR: n = 10; break;
        case P_BIND: pn_bind_pick(u,s,d); return;
        case P_MODEL: if (!pn_model_pick(u,d)) pbxf_message(u,PX_ORIGINAL); return;
        case P_POSITION: case P_MOVE:
            if (d>0 && u->position<5) ++u->position;
            if (d<0 && u->position) --u->position;
            return;
        case P_EDIT: {
            unsigned k = pn_find(&u->path,u->focus);
            if (k == P_NO) { pn_tool(u,1); return; }
            /* At either end the next stop selects the menu. Each effect also
             * opens this menu after its final parameter page. */
            if (u->selection) {
                u->selection = 0;
                if ((d < 0 && u->status) || (d > 0 && !u->status)) return;
                k = d > 0 ? 0 : u->path.n-1u;
            } else if ((d < 0 && k == 0) || (d > 0 && k+1 == u->path.n)) {
                u->selection = 1; u->status = (uint8_t)(d>0); return;
            } else k = pn_delta(k,d,u->path.n);
            u->focus = u->path.tag[k]; u->param_page = 0; return;
        }
        default: return;
    }
    u->selection = (uint8_t)pn_delta(u->selection,d,n);
}
static void pn_knob(gp50_pbx_ui *u, unsigned knob, int32_t d) {
    unsigned b = u->focus;
    if (u->selection || b>=10 || knob>=3) return;
    if (pn_foreign(b)) { pbxf_message(u,PX_ORIGINAL); return; }
    if (!u->param_page) {
        if (knob == 0) { pn_toggle(u,d>0); return; }
        if (knob == 1) { u->origin=P_EDIT; pn_begin_model(u,b,0,d); return; }
    }
    unsigned p = u->param_page ? (u->param_page-1u)*3+knob : 0;
    if (p>=u->param_count) return;
    if (pn_pedal(b,p)) { pbxf_message(u,PX_EXP); return; }
    if (gp50_param_nudge(b,p,d>128 ? 128 : d < -128 ? -128 : d) != GP50_OK) pbxf_message(u,PX_CPU);
}
static void pn_add(gp50_pbx_ui *u, unsigned how) {
    u->origin = u->page; u->choice = (uint8_t)how;
    u->current = u->page == P_EDIT || u->page == P_CONTEXT ? u->focus : P_NO;
    pn_page(u,P_ADD,0);
}
static uint32_t pn_ok(gp50_pbx_ui *u, PbxState *s) {
    unsigned i = u->selection;
    switch (u->page) {
        case P_TOOLS:
            if (u->global && i) i += 2;
            if (!i) pn_scenes(u,u->active);
            else if (i==1) pn_enter_edit(u,u->focus);
            else if (i==2) pn_add(u,2);
            else if (i==3) pn_page(u,P_THEME,u->theme & 3u);
            else if (i==4) pn_page(u,P_MIDI,!!u->indexed);
            else if (i==5) pn_page(u,P_OPTIONS,0);
            else if (i==6) pn_page(u,P_PERF,0);
            else { pbxf_exit(u); return 0; } /* forward this actual PARA to stock */
            break;
        case P_SCENES:
            u->scene = (uint8_t)i; pn_page(u,P_ACTION,(u->slots & (1u<<i)) ? 0 : 1); break;
        case P_ACTION:
            if (i == 1) pn_confirm(u,OP_CAPTURE);
            else if (!(u->slots & (1u<<u->scene))) pbxf_message(u,PX_NO_SCENE);
            else if (!i) {
                if ((u->flags & P_DIRTY) || u->active==u->scene) pn_confirm(u,OP_LOAD);
                else { u->action = OP_LOAD; u->lock = s->generation; return pn_apply(u,s); }
            } else if (u->active == u->scene) pbxf_message(u,PX_NEED_BASE);
            else pn_confirm(u,OP_CLEAR);
            break;
        case P_CONFIRM: return pn_apply(u,s);
        case P_THEME: case P_MIDI:
            if (u->page == P_THEME) { u->theme = (uint8_t)(i&3u); pn_tool(u,3); }
            else { u->indexed = (uint8_t)!!i; pn_tool(u,4); }
            pbxf_message(u,PX_SAVED_PREF); break;
        case P_EDIT:
            if (i) pn_page(u,P_CONTEXT,0);
            else if (u->param_page == (u->param_count+2u)/3u) pn_page(u,P_CONTEXT,0);
            else ++u->param_page;
            break;
        case P_CONTEXT:
            if (i<=2) pn_add(u,i);
            else if (i==3) pn_start_order(u,P_MOVE,u->focus);
            else if (i==4) { u->origin=P_CONTEXT; pn_begin_model(u,u->focus,0,0); }
            else if (i==5) { u->family=u->focus; u->expected=gp50_block_model(u->family); pn_confirm(u,OP_REMOVE); }
            else { pbxf_exit(u); return 0; }
            break;
        case P_MOVE: {
            unsigned result = pn_order_commit(u);
            pn_page(u,P_EDIT,0); pbxf_message(u,result ? result : PX_MOVED); break;
        }
        case P_ADD: pn_begin_model(u,pbxf_family(i+48),1,0); break;
        case P_POSITION: pn_confirm(u,OP_INSERT); break;
        case P_MODEL:
            if (u->action == OP_INSERT) pn_start_order(u,P_POSITION,u->family);
            else if (u->expected == u->next_id) pn_page(u,P_EDIT,0);
            else pn_confirm(u,OP_MODEL);
            break;
        case P_PERF: pn_tool(u,6); break;
        case P_OPTIONS:
            if (i==0) pn_confirm(u,OP_LEARN);
            else if (i==1) pn_page(u,P_REPAIR,0);
            else if (i==2) pn_confirm(u,OP_VOLUME);
            else { u->selection=79; pn_bind_pick(u,s,1); }
            break;
        case P_BIND: pn_confirm(u,u->choice == P_NO ? OP_BIND : OP_FREE); break;
        case P_REPAIR: {
            unsigned b = pbxf_family(48u+i);
            if (!pbx_scenes_replaced(s,b)) { pbxf_message(u,PX_UNAVAILABLE); break; }
            u->choice = (uint8_t)i; u->family = (uint8_t)b; u->expected = gp50_block_model(b);
            pn_confirm(u,OP_REPAIR); break;
        }
        default: break;
    }
    if (u->page == P_CONFIRM) u->lock = s->generation;
    return 1;
}
uint32_t pbxf_input(gp50_pbx_ui *u, PbxState *s, uint32_t word, int32_t move) {
    if (!u || !s || !u->valid || u->external || !pbx_scenes_ready(s) || u->number != s->owner) return 0;
    if (u->page == P_HOME) {
        if (word != P_OK) return 0;
        pn_tool(u,0); return 1;
    }
    if (word == P_BACK) { pn_back(u); return 1; }
    if (word == P_OK) { u->message=0; return pn_ok(u,s); }
    if (word == P_LONG || word == P_DOUBLE) {
        /* No secondary gesture may confirm a change or escape to the
         * stock editor while a PBx panel owns the PARA gesture. */
        if (u->page == P_EDIT) pn_page(u,P_CONTEXT,0);
        return 1;
    }
    if (word == P_TURN || word == P_K1 || word == P_K2 || word == P_K3) {
        if (!move) return 1;
        u->message = 0;
        if (word == P_TURN || (word == P_K3 && (u->page == P_THEME || u->page == P_MIDI)))
            pn_encoder(u,s,move);
        else if (u->page == P_EDIT) {
            pn_knob(u,(word>>8)-1u,move);
            if (u->page == P_CONFIRM) u->lock = s->generation;
        }
        return 1;
    }
    if (word == P_GLOBAL || word == P_SAVE || word == P_DRUM_KEY || word == P_DRUM_HOLD ||
        word == 0x60402 || word == 0x60502) pbxf_exit(u);
    return 0;
}
