/* Paint only the exact LVGL rectangle being transferred. The raster is also
 * used unchanged in the native navigation test, including the RGB byte order. */
#include "panel.h"
#ifdef W_HOST
#include "font.inc"
#else
extern const uint8_t wf_font[95][7];
#define pbxf_font wf_font
#endif
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-jump-tables")
#pragma GCC optimize("no-function-cse")
#endif
#define PF_565(x) ((((x) >> 8) & 0xf800u) | (((x) >> 5) & 0x7e0u) | (((x) >> 3) & 31u))
#define RGB(x) ((uint16_t)((PF_565(x) << 8) | (PF_565(x) >> 8)))
enum {
    NIGHT=RGB(0x030e19), INK=RGB(0x07090b), ICE=RGB(0xf7fbff), PALE=RGB(0xbed0e3),
    MUTED=RGB(0x89a4bd), NAVY=RGB(0x102339), GOLD=RGB(0xffd56b), WARNING=RGB(0xff94a1),
    WIRE=RGB(0x52687e), HEAD=RGB(0xdceafa), DIM=RGB(0x5c7185), GREY=RGB(0xabb9ca),
    OFF=RGB(0x101b29), DIV=RGB(0x39516c), TRACK=RGB(0x203c60),
    LEFT=0, CENTRE=1, RIGHT=2, LARGE=4
};
typedef struct { uint16_t band, dark, glow, bar; } PbxTone;
static const PbxTone pf_tones[] = {
    {RGB(0x1468cf),RGB(0x0b4fa7),RGB(0x68b5ff),RGB(0x318cff)},
    {RGB(0x09764d),RGB(0x005337),RGB(0x6ce8b1),RGB(0x30c889)},
    {RGB(0xad4800),RGB(0x793200),RGB(0xffbf77),RGB(0xff9435)},
    {RGB(0xbd2c3d),RGB(0x87192f),RGB(0xff94a1),RGB(0xff6277)}
};
static const uint16_t pf_colour[10] = {
    RGB(0xc6c8ca),RGB(0x9638ba),RGB(0xb42b46),RGB(0xb48234),RGB(0x775126),
    RGB(0xc5a575),RGB(0x278d9e),RGB(0xb32b71),RGB(0x236bc2),RGB(0x6540be)
};
static const char *pf_module(unsigned b) {
    static const char *const id[] = {"NR","PRE","DST","AMP","CAB","EQ","MOD","DLY","RVB","N>S"};
    return b < 10 ? id[b] : "?";
}
static const char *pf_scene(unsigned scene) {
    return scene == 0 ? "BASE" : scene == 1 ? "SC1" : scene == 2 ? "SC2" : "---";
}
static const PbxTone *pf_style(const gp50_pbx_ui *u) {
    return &pf_tones[u->theme & 3u];
}
static int pf_len(const char *s) {
    int i = 0;
    while (i < 26 && s[i]) ++i;
    return i;
}
static const char *pf_number(char buf[4], unsigned n, unsigned pad) {
    if (n > 999) return "--";
    buf[3] = 0;
    buf[2] = (char)('0' + n%10);
    buf[1] = (char)('0' + n/10%10);
    buf[0] = (char)('0' + n/100);
    return buf + (n >= 100 ? 0 : n >= 10 || pad ? 1 : 2);
}
static void pf_fill(PbxRect *c, int x, int y, int w, int h, uint16_t colour) {
    int x1 = x + w, y1 = y + h;
    if (x1 > c->r) x1 = c->r;
    if (y1 > c->b) y1 = c->b;
    if (x < c->l) x = c->l;
    if (y < c->t) y = c->t;
    if (x >= x1 || y >= y1) return;
    int stride = c->r - c->l;
    for (; y < y1; ++y) {
        uint16_t *row = c->px + (y-c->t)*stride + (x-c->l);
        for (int i = 0; i < x1-x; ++i) row[i] = colour;
    }
}
static void pf_box(PbxRect *c, int x, int y, int w, int h, uint16_t colour, int r) {
    pf_fill(c,x,y+r,w,h-2*r,colour);
    for (int j = 0; j < r; ++j) {
        int k = r-j;
        pf_fill(c,x+k,y+j,w-2*k,1,colour);
        pf_fill(c,x+k,y+h-1-j,w-2*k,1,colour);
    }
}
#include "ink.h"
/* Host and firmware both run this clipped leaf. The five narrow letters
 * in Master are indexed separately, keeping the original four-dot width. */
static __attribute__((noinline)) void pf_glyph(PbxRect *c,int x,int y,unsigned ch,
                                              uint16_t colour,int z,int width) {
    int w=width*z;
    int h=7*z;
    if (x>=c->r || x+w<=c->l || y>=c->b || y+h<=c->t) return;
    if (ch<32 || ch>126) ch='?';
    unsigned id=ch-32;
    const uint8_t *table;
    if (z==2) table=id<48 ? soft_upper[id] : soft_lower[id-48];
    else if (width==4) table=soft_narrow[ch>='a' && ch<='t'?ch-'a':0];
    else table=soft_small[id];
    int left=x<c->l?c->l-x:0;
    if (x+w>c->r) w=c->r-x;
    if (y+h>c->b) h=c->b-y;
    for (int j=y<c->t?c->t-y:0;j<h;j++) {
        unsigned mask;
        if (z==2) {
            const uint8_t *r=table+3*j;
            mask=r[0]|((unsigned)r[1]<<8)|((unsigned)r[2]<<16);
        } else mask=width==4?table[j]:soft_row(table,(unsigned)j);
        mask>>=2*left;
        uint16_t *q=c->px+(y+j-c->t)*(c->r-c->l)+(x+left-c->l);
        for (int i=left;i<w;i++,q++,mask>>=2) {
            unsigned a=mask&3u;
            if (a) ink(q,colour,a);
        }
    }
}
static void pf_text(PbxRect *c, int x, int y, const char *s, uint16_t colour, int mode) {
    int z = (mode & LARGE) ? 2 : 1;
    if (y >= c->b || y+7*z <= c->t) return;
    int n = pf_len(s), w = z*(6*n-1);
    if (mode & CENTRE) x -= w/2;
    if (mode & RIGHT) x -= w;
    for (int i = 0; i < n; ++i) pf_glyph(c,x+6*z*i,y,(uint8_t)s[i],colour,z,5);
}
static void pf_print(PbxRect *c, int x, int y, unsigned n, uint16_t col, int mode) {
    char buf[4]; pf_text(c,x,y,pf_number(buf,n,0),col,mode);
}
static void pf_header(PbxRect *c, const gp50_pbx_ui *u, const char *title, const char *right) {
    pf_fill(c,0,0,160,17,pf_style(u)->dark);
    pf_text(c,5,5,title,ICE,LEFT);
    pf_text(c,155,5,right,PALE,RIGHT);
}
static int pf_abs(int n) { return n < 0 ? -n : n; }
static int pf_left(int n, int k) {
    return n == 1 ? 69 : n == 6 ? 1+27*k : 4+(130*k+(n-1)/2)/(n-1);
}
static void pf_tile(PbxRect *c, const gp50_pbx_ui *u, int i, int x, int y) {
    const PbxPath *p = &u->path;
    if (i<0 || i>=P_MAX || i>=p->n) return;
    unsigned b = p->tag[i] & 15u;
    if (b >= 10) return;
    unsigned active = (p->on >> i) & 1u;
    uint16_t ink = active ? (b == 0 || b == 3 || b == 5 || b == 6 ? INK : 0xffffu) : GREY;
    pf_box(c,x,y,22,19,active ? pf_colour[b] : DIM,2);
    if (!active) pf_box(c,x+1,y+1,20,17,OFF,1);
    pf_text(c,x+11,y+6,pf_module(b),ink,CENTRE);
}
static void pf_chain(PbxRect *c, const gp50_pbx_ui *u) {
    int n = u->path.n;
    if (n < 1 || n > P_MAX) { pf_fill(c,0,68,160,1,WIRE); return; }
    int first = (n+1)/2, top=53, last=83;
    for (int r = 0; r < 2; ++r) {
        int y = n == 1 ? (top+last)/2 : r ? last : top, count = r ? n-first : first;
        if (!count || y-10 >= c->b || y+11 <= c->t) continue;
        pf_fill(c,0,y,count == 6 ? 159 : 158,1,WIRE);
        for (int k = 1; k < count; ++k) {
            int x = (pf_left(count,k-1)+21+pf_left(count,k))/2;
            for (int j=-2; j<=2; ++j) pf_fill(c,x+(r?-1:1)*(1-pf_abs(j)),y+j,1,1,HEAD);
        }
        for (int j = 0; j < count; ++j) pf_tile(c,u,r ? first+j : j,pf_left(count,r ? count-1-j : j),y-9);
    }
    if (n == 1) return;
    int mid = (top+last)/2, bend = first == 6 ? top+10 : top;
    if (bend > top) {
        pf_fill(c,159,top,1,10,WIRE); pf_fill(c,158,bend,1,1,WIRE);
        bend++;
    }
    pf_fill(c,157,bend,1,last-bend+1,WIRE);
    for (int j=-2; j<=2; ++j) pf_fill(c,157+j,mid+1-pf_abs(j),1,1,HEAD);
}

static void pf_icons(PbxRect *c, const gp50_pbx_ui *u) {
    /* 12x9 masks for an expression pedal, drum and Bluetooth. */
    static const uint16_t marks[3][9] = {
        {0x006,0x01e,0x078,0x1e0,0x780,0xe08,0x410,0x7f8,0},
        {0x1f8,0x606,0x7fe,0x492,0x492,0x492,0x7fe,0x3fc,0},
        {0x080,0x0c0,0x4a0,0x2c0,0x180,0x2c0,0x4a0,0x0c0,0x080}
    };
    for (int i = 0; i < 3; ++i) {
        if (i == 2 && (u->flags & P_SEARCH) && !(u->flags & P_BT)) continue;
        uint16_t colour = (u->flags & (P_EXP << i)) ? ICE : MUTED;
        for (int j = 0; j < 9; ++j)
            for (int k = 0; k < 12; ++k)
                if ((marks[i][j] >> (11-k)) & 1u) pf_fill(c,94+13*i+k,3+j,1,1,colour);
    }
    if (u->flags & P_DRUM) for (int j=-2; j<=2; ++j) pf_fill(c,108,7+j,5-pf_abs(j),1,ICE);
    if (u->flags & P_CHARGE) {
        /* A clear, static 7 x 9 flash with a dark moat. Reserve the
         * side cells for the same four live charge levels as Home. */
        static const uint8_t bolt[9]={0x0e,0x1c,0x38,0x70,0x7f,0x07,0x0e,0x1c,0x18};
        const uint16_t yellow=RGB(0xffdf40);
        pf_box(c,137,2,19,11,yellow,1);
        pf_fill(c,138,3,17,9,INK); pf_fill(c,156,5,2,5,yellow);
        for (int j=0;j<9;j++)
            for (int i=0;i<7;i++)
                if (bolt[j] & (64u>>i)) pf_fill(c,143+i,3+j,1,1,yellow);
        for (int i=0;i<4 && i<u->battery;++i)
            pf_fill(c,138+i*2+(i>=2?9:0),5,1,5,ICE);
        return;
    }
    uint16_t col = u->battery ? ICE : RGB(0xff364d);
    pf_box(c,137,3,19,9,col,1); pf_fill(c,138,4,17,7,pf_style(u)->dark);
    pf_fill(c,156,5,2,5,col);
    for (int i = 0; i < 4 && i < u->battery; ++i) pf_fill(c,139+4*i,5,3,5,col);
}
static void pf_footer(PbxRect *c, const gp50_pbx_ui *u) {
    static const char *const names[3] = {"Master","BPM","P-VOL"};
    pf_fill(c,0,104,160,24,NAVY); pf_fill(c,0,104,160,1,DIV);
    for (int j=0; j<3; ++j) {
        int x = j == 2 ? 107 : j*53, w = j == 1 ? 54 : 53;
        unsigned value = j == 0 ? u->master : j == 1 ? u->bpm : u->volume;
        unsigned max = j == 1 ? 220u : 100u;
        unsigned level = j == 1 ? (value > 40u ? value-40u : 0u) : value;
        if (level > max) level = max;
        if (j) pf_fill(c,x,107,1,15,DIV);
        if ((u->assigned>>j)&1u) {
            pf_text(c,x+26,106,u->control[j],PALE,CENTRE);
            pf_text(c,x+26,116,u->reading[j],ICE,CENTRE);
            pf_fill(c,x,125,w,3,TRACK);
            pf_fill(c,x,125,(int)((u->level[j]*w+50)/100),3,pf_style(u)->bar);
            continue;
        }
        const char *name = names[j];
        int px = x+3;
        for (int k = 0; name[k]; ++k) {
            int width = j == 0 && k ? 4 : 5;
            pf_glyph(c,px,111,(uint8_t)name[k],PALE,1,width); px += width+1;
        }
        pf_print(c,x+w-2,111,value,ICE,RIGHT);
        pf_fill(c,x,125,w,3,TRACK);
        pf_fill(c,x,125,(int)((level*w+max/2)/max),3,pf_style(u)->bar);
    }
}
static void pf_home(PbxRect *c, const gp50_pbx_ui *u) {
    const PbxTone *tone = pf_style(u);
    if (c->t < 33) {
        int edge = 19;
        char n[4];
        pf_fill(c,0,0,160,33,tone->dark);
        pf_fill(c,edge,15,160-edge,18,tone->band);
        pf_text(c,3,4,pf_scene(u->active),ICE,LEFT);
        if (u->flags & P_DIRTY) pf_text(c,28,4,"*",GOLD,LEFT);
        pf_icons(c,u);
        pf_text(c,edge/2,21,pf_number(n,u->number,1),ICE,CENTRE);
        pf_text(c,edge+4,17,u->name,ICE,LARGE);
    }
    if (c->b > 33 && c->t < 104) pf_chain(c,u);
    if (c->b > 104) pf_footer(c,u);
}
static const char *pf_notice(unsigned msg) {
    static const char *const messages[PX_LIMIT] = {
        [PX_NO_SCENE]="EMPTY SCENE",[PX_BAD]="CHECK SCENE DATA",[PX_CONFLICT]="CHECK MODEL / EXP",
        [PX_CPU]="CPU LIMIT",[PX_VERIFY]="NOT CONFIRMED",[PX_PARTIAL]="CHECK PRESET",
        [PX_BUSY]="BUSY",[PX_INVALID]="INVALID VALUE",[PX_FULL]="SCENE FULL",
        [PX_EXP]="EXP ASSIGNED",[PX_INDEX]="CC104 OUT OF RANGE",[PX_NEED_BASE]="SCENE PROTECTED",
        [PX_UNAVAILABLE]="UNAVAILABLE",[PX_CHANGED]="PRESET CHANGED"
    };
    return msg<PX_LIMIT && messages[msg]?messages[msg]:"CHECK PRESET";
}
static void pf_list_row(PbxRect *c, const gp50_pbx_ui *u, int row, unsigned index, const char *s, unsigned colour) {
    int y = 19+18*row;
    if (y >= c->b || y+17 <= c->t) return;
    int sel = index == u->selection;
    if (sel) pf_box(c,2,y,156,17,pf_style(u)->band,1);
    if (colour) pf_box(c,7,y+4,9,9,(uint16_t)colour,1);
    pf_text(c,colour ? 22 : 8,y+5,s,sel ? ICE : PALE,LEFT);
    if (sel) pf_text(c,152,y+5,">",ICE,RIGHT);
}
/* A single K1 selection. The filled box tracks the chosen editor
 * destination. ACTIVE is always under the confirmed scene, independent
 * of the preview. The title and number come from the real Home. */
static inline __attribute__((always_inline)) void pf_menu(PbxRect *c,const gp50_pbx_ui *u) {
    const PbxTone *tone=pf_style(u);
    char number[4];
    pf_header(c,u,pf_number(number,u->number,1),u->flags&P_DIRTY?"*":"");
    pf_text(c,26,5,u->name,ICE,LEFT);
    pf_list_row(c,u,0,0,"EDIT CHAIN",0);
    pf_list_row(c,u,1,1,"SETTINGS",0);
    pf_text(c,6,63,"K1",ICE,LEFT);
    pf_text(c,26,63,"SCENE",PALE,LEFT);
    if (u->active>=3) pf_text(c,154,63,"CHECK",WARNING,RIGHT);
    else if (!(u->slots&(1u<<u->scene))) pf_text(c,154,63,"NEW",GOLD,RIGHT);
    pf_fill(c,4,75,152,1,DIV);
    for (unsigned j=0;j<3;++j) {
        int x=27+53*(int)j;
        unsigned active=u->active==j,choice=u->scene==j && u->active<3;
        pf_box(c,x-25,81,51,26,choice?tone->band:NAVY,2);
        pf_text(c,x,87,pf_scene(j),choice?ICE:PALE,CENTRE|LARGE);
        if (active) {
            pf_text(c,x,113,"ACTIVE",ICE,CENTRE);
            pf_fill(c,x-20,124,41,3,tone->bar);
        }
    }
}
#define P_CLOCK P_MIDI
#ifdef W_HOST
#define B_SECTION(name)
#else
#define B_SECTION(name) section(name),
#endif
/* The names follow the ordered set in both GP-50 locale tables. The
 * number remains visible. ACTIVE always denotes readback, never focus. */
#define B_LABEL __attribute__((B_SECTION(".clock_strings") aligned(1)))
static const char clock_title[] B_LABEL="CLOCK SOURCE";
static const char clock_labels[5][11] B_LABEL={
    "0 INTERNAL","1 TRS ONLY","2 USB ONLY","3 EXTERNAL","4 MIXED"
};
static const char clock_active[] B_LABEL="ACTIVE";
static const char clock_bad[] B_LABEL="UNAVAILABLE";
static const char clock_stale[] B_LABEL="CHANGED";
static const char clock_open[] B_LABEL="K2 OPEN";
static const char clock_locked[] B_LABEL="K2 LOCKED";
static const char clock_assigned[] B_LABEL="K2 ASSIGNED";
static __attribute__((B_SECTION(".clock_draw") noinline))
void clock_draw(PbxRect *c,const gp50_pbx_ui *u) {
    if (u->origin>4 || u->status>4 || u->selection>4) {
        pf_text(c,80,60,clock_bad,WARNING,CENTRE);
        return;
    }
    for (unsigned i=0;i<5;++i) {
        int y=19+(int)i*18;
        if (y>=c->b || y+17<=c->t) continue;
        if (i==u->selection) pf_box(c,2,y,156,17,pf_style(u)->band,1);
        pf_text(c,8,y+5,clock_labels[i],i==u->selection?ICE:PALE,LEFT);
        if (i==u->status) pf_text(c,150,y+5,clock_active,ICE,RIGHT);
    }
    /* The footer describes the highlighted candidate. An assigned middle
     * knob keeps its Stomp role, even if the underlying BPM gate is open. */
    unsigned locked=u->selection>=1 && u->selection<=3;
    unsigned changed=u->status!=u->origin;
    const char *hint=changed?clock_stale:u->focus?clock_assigned:locked?clock_locked:clock_open;
    pf_text(c,80,115,hint,changed||(!u->focus && locked)?WARNING:PALE,CENTRE);
}

static void pf_page(PbxRect *c,const gp50_pbx_ui *u) {
    switch(u->page) {
        case P_HOME: pf_home(c,u); return;
        case P_CONFIRM:
            pf_header(c,u,"DELETE SCENE?","");
            pf_text(c,80,42,pf_scene(u->scene),ICE,CENTRE|LARGE);
            pf_text(c,80,96,"PARA DELETE",WARNING,CENTRE);
            return;
        case P_TOOLS: pf_menu(c,u); return;
        case P_CLOCK: pf_header(c,u,clock_title,"");clock_draw(c,u);return;
        case P_OPTIONS:
            pf_header(c,u,"SETTINGS",pf_scene(u->scene));
            pf_list_row(c,u,0,0,"RESOURCES",0);
            pf_list_row(c,u,1,1,clock_title,0);
            if (u->scene && u->active<3 && u->scene!=u->active && (u->slots&(1u<<u->scene)))
                pf_list_row(c,u,2,2,u->scene==1?"DELETE SC1":"DELETE SC2",0);
            return;
        case P_PERF: break;
        default: return;
    }
    pf_header(c,u,"RESOURCES","");
    for (int j = 0; j < 3; ++j) {
        unsigned n = j == 0 ? u->cpu : j == 1 ? u->arm : u->monitor;
        int y = 21+12*j;
        pf_text(c,7,y,j == 0 ? "CPU" : j == 1 ? "ARM" : "DSP",ICE,LEFT);
        pf_fill(c,34,y,80,7,TRACK);
        if (n <= 100) {
            pf_fill(c,34,y,(int)(n*4/5),7,n < 90 ? pf_style(u)->bar : WARNING);
            pf_print(c,145,y,n,ICE,RIGHT); pf_text(c,148,y,"%",PALE,LEFT);
        } else pf_text(c,151,y,"--",MUTED,RIGHT);
    }
    unsigned locked=u->status>=1 && u->status<=3;
    pf_fill(c,4,57,152,1,DIV);
    pf_text(c,6,63,"K2 BPM",PALE,LEFT);
    pf_text(c,132,63,u->status>4?"?":locked?"LOCKED":"OPEN",locked?WARNING:ICE,RIGHT);
    pf_print(c,152,63,u->status,ICE,RIGHT);
    pf_text(c,6,76,"K2 HOME",PALE,LEFT);
    pf_text(c,152,76,u->focus?u->control[1]:"BPM",ICE,RIGHT);
    pf_text(c,6,89,"LIVE BPM",PALE,LEFT);
    pf_print(c,152,89,u->bpm,ICE,RIGHT);
}
uint32_t pbxf_draw(const gp50_pbx_ui *u, uint16_t *pixels, uint32_t x1, uint32_t x2, uint32_t y1, uint32_t y2) {
    if (!u || !pixels || ((uintptr_t)pixels & 1u) || x1>x2 || y1>y2 || x2>=P_LCD_W || y2>=P_LCD_H ||
        (x2-x1+1)*(y2-y1+1)>P_LCD_PIXELS || (u->page==P_OPTIONS && u->selection>=3) || (u->page==P_TOOLS && u->selection>=2) || u->page>=P_LIMIT || u->path.n>P_MAX ||
        u->scene >= 3 || u->external || !u->valid) return 0;
    PbxRect area = {pixels,(int16_t)x1,(int16_t)y1,(int16_t)(x2+1),(int16_t)(y2+1)};
    pf_fill(&area,0,0,160,128,NIGHT);
    pf_page(&area,u);
    if (u->message) {
        unsigned x = u->message;
        int bad = (x >= PX_NO_SCENE && x <= PX_FULL) || x == PX_INDEX || x == PX_UNAVAILABLE ||
                  x == PX_ABSENT || x == PX_EXP || x == PX_ALREADY || x == PX_CHANGED;
        /* Keep all three scene names and ACTIVE visible on a refusal. */
        int y = u->page == P_HOME ? 61 : u->page == P_TOOLS ? 55 : 89;
        pf_box(&area,2,y,156,20,bad ? WARNING : pf_style(u)->glow,2);
        pf_box(&area,3,y+1,154,18,NAVY,1);
        pf_text(&area,80,y+7,pf_notice(x),bad ? WARNING : ICE,CENTRE);
    }
    return 1;
}

/* A Stomp reassignment changes what the real knob does. Retain its live
 * label and value instead of suggesting it still controls volume or BPM. */
void pbxf_assigned(gp50_pbx_ui *u,uint32_t k,const char *name,const char *value,uint32_t pct) {
    if (!u || k>=3 || u->page!=P_HOME || u->global) return;
    if (!name || !value) {
        if (u->assigned & (1u<<k)) u->painted=0;
        u->assigned &= (uint8_t)~(1u<<k);
        return;
    }
    unsigned changed=!(u->assigned & (1u<<k));
    for (unsigned i=0;i<2;++i) {
        char *dst=i ? u->reading[k] : u->control[k];
        const char *src=i ? value : name;
        unsigned n=i ? 5u : 8u;
        for (unsigned j=0;j<=n;++j) {
            char ch=j==n ? 0 : src[j];
            if (dst[j]!=ch) { changed=1; dst[j]=ch; }
            if (!ch) break;
        }
    }
    uint8_t v=(uint8_t)(pct>100?100:pct);
    if (u->level[k]!=v) { u->level[k]=v; changed=1; }
    u->assigned|=(uint8_t)(1u<<k);
    if (changed) u->painted=0;
}
