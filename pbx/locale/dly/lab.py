"""Exercise actual load, event, capture, rollback and SAVE paths on synthetic services."""
import re


def exercise(d, tree, src, test, L):
    W = L.parent.parent
    V = L / "dly"
    feat = tree / "pbx/features/pbx_scenes"

    def one(s, a, b):
        if s.count(a) != 1:
            raise ValueError(a)
        return s.replace(a, b)

    s=(feat/'pbx_scenes_main.c').read_text()
    for key in ['pbx_seed','pbx_observe','pbx_equal','pbx_bound','pbx_read_param']:
        s,n=re.subn(r'static (uint32_t|void) '+key+r'\(',r'\1 '+key+'(',s);assert n==1
    s=one(s,'if (pbx_decode(&s->bank, in, n))','extern unsigned z_load(PbxBank *,const uint8_t *,unsigned); if (z_load(&s->bank, in, n))')
    (d/'engine.c').write_text(s)
    s = (W / "pbx/tests/behavior.c").read_text()
    s = one(s, "static const unsigned models", "static unsigned models")
    s = one(s, "static PbxState state;",
            "static union { PbxState first; unsigned char arena[1280]; } body;")
    s = one(s, "static float param[10][4]", "static float param[10][5]")
    s = one(s, "GP50_DLY ? 4u", "GP50_DLY ? (models[b]==0xb000005?4u:5u)")
    s = one(s, "? 1000.f : p==3", "? (models[b]==0xb000001?4000.f:models[b]==0xb000005?300.f:1000.f) : p>=3")
    s=one(s,"*lo=b==GP50_DLY", "if(b==7 && models[b]!=0xb000005 && p==1 && param[b][3]==1){*lo=0;*hi=10;*step=1;return GP50_OK;} *lo=b==GP50_DLY")
    s=re.sub(r'\bstate\b','body.first',s)
    s=s.replace('static const gp50_ctx ctx = {&body.first, sizeof body.first};','static const gp50_ctx ctx = {body.arena, sizeof body};')
    s=s[:s.index('static void scenes(void)')]
    s=s.replace('pbx_scenes_event(&ctx','dl_event(&ctx').replace('param[b][p]=v;', 'if(b==7 && reject_param){--reject_param;return GP50_REFUSED;} if(b==7 && models[b]!=0xb000005 && p==3 && param[b][p]!=v)param[b][1]=v?4:375; param[b][p]=v;')
    (d/'sim.h').write_text('#include "delay.h"\nstatic unsigned reject_param;\n'+s)
    (d/'nav.c').write_text((L/'navigation.c').read_text()+"""
unsigned dl_assigned(void){assert(0);return 1;}
uint32_t gp50_block_select(uint32_t b,uint32_t id){(void)b;(void)id;assert(0);return 1;}
""")
    s=(L/'navigation.c').read_text().split('static void open_settings')[0].replace('"behavior.c"','"sim.h"').replace('uint32_t wf_store(', 'uint32_t unused_store(')
    s=s.replace('assert(p==WF && held==1);--held;', 'if(p==WF){assert(held==1);--held;*p->gate=1;}')
    (d/'probe.c').write_text(s+(V/'lab.c').read_text())

    objects = [d / "engine.c", feat / "pbx_scenes_midi.c", feat / "pbx_scenes_format.c",
               *(src / (x + ".c") for x in ["control", "command", "route", "store",
                                             "dialog", "midi", "migration", "delay"])]
    test("navigation", src, d / "nav.c", *objects)
    test("delay", src, "-Wno-unused-function", d / "probe.c", *objects)
