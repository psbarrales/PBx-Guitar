/* Paint only the exact LVGL rectangle being transferred. The raster is also
 * used unchanged in the native navigation test, including the RGB byte order. */
#include "panel.h"
#include "font.inc"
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
    return &pf_tones[(u->page == P_THEME ? u->selection : u->theme) & 3u];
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
static void pf_glyph(PbxRect *c, int x, int y, unsigned ch, uint16_t colour, int z, int width) {
    if (x >= c->r || x+width*z <= c->l || y >= c->b || y+7*z <= c->t) return;
    const uint8_t *g = pbxf_font[(ch < 32 || ch > 126 ? '?' : ch) - 32];
    for (int j = 0; j < 7; ++j) {
        int row = y+j*z;
        if (row + z <= c->t || row >= c->b) continue;
        for (int i = 0; i < width; ++i) {
            int k = width == 5 ? i : width == 4 ? i + (i >= 2) : i*2;
            uint32_t bit = 16u >> k;
            if (width == 4 && i == 1) bit |= 4u;
            if (width == 3 && i == 1) bit |= 10u;
            if (!(g[j] & bit)) continue;
            int col = x+i*z;
            if (z > 1) pf_fill(c,col,row,z,z,colour);
            else if (col >= c->l && col < c->r) c->px[(row-c->t)*(c->r-c->l) + col-c->l] = colour;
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
static void pf_help(PbxRect *c, const char *left, const char *right) {
    pf_fill(c,0,112,160,16,NAVY);
    pf_text(c,4,117,left,ICE,LEFT);
    pf_text(c,156,117,right,PALE,RIGHT);
}
static int pf_abs(int n) { return n < 0 ? -n : n; }
static int pf_left(int n, int k) {
    return n == 1 ? 69 : n == 6 ? 1+27*k : 4+(130*k+(n-1)/2)/(n-1);
}
static void pf_tile(PbxRect *c, const gp50_pbx_ui *u, int i, int x, int y) {
    const PbxPath *p = &u->path;
    unsigned id = p->tag[i], b = id & 15u, repeats = 0;
    if (b >= 10) return;
    for (int k = 0; k < p->n; ++k) repeats += (p->tag[k] & 15u) == b;
    unsigned active = (p->on >> i) & 1u;
    unsigned focus = u->page != P_HOME && u->focus == id;
    uint16_t ink = active ? (b == 0 || b == 3 || b == 5 || b == 6 ? INK : 0xffffu) : GREY;
    if (focus) {
        pf_box(c,x-1,y-1,24,21,u->page == P_EDIT ? pf_style(u)->glow : GOLD,2);
        pf_box(c,x,y,22,19,NIGHT,2);
    } else pf_box(c,x,y,22,19,active ? pf_colour[b] : DIM,2);
    if (focus || !active) pf_box(c,x+1,y+1,20,17,active ? pf_colour[b] : OFF,1);
    const char *label = pf_module(b);
    if (repeats < 2) pf_text(c,x+11,y+6,label,ink,CENTRE);
    else {
        int len = pf_len(label);
        int px = x + (len == 3 ? 1 : 4);
        for (int m=0; m<len; ++m) {
            int w = label[m] == 'M' ? 5 : label[m] == 'D' ? 3 : 4;
            pf_glyph(c,px,y+6,(uint8_t)label[m],ink,1,w); px += w+1;
        }
        pf_glyph(c,px,y+6,(id >> 4) < 9 ? '1'+(id >> 4) : '?',ink,1,4);
    }
}
static void pf_chain(PbxRect *c, const gp50_pbx_ui *u) {
    int n = u->path.n;
    if (n < 1 || n > P_MAX) { pf_text(c,80,u->page == P_HOME ? 65 : 39,"+ BLOQUE",PALE,CENTRE); return; }
    int first = (n+1)/2, top = u->page == P_HOME ? 53 : 31, last = u->page == P_HOME ? 83 : 57;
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
    uint16_t col = u->battery || (u->flags & P_CHARGE) ? ICE : RGB(0xff364d);
    pf_box(c,137,3,19,9,col,1); pf_fill(c,138,4,17,7,pf_style(u)->dark);
    pf_fill(c,156,5,2,5,col);
    for (int i = 0; i < 4 && i < u->battery; ++i) pf_fill(c,139+4*i,5,3,5,col);
    if (u->flags & P_CHARGE) pf_text(c,147,4,"+",GOLD,CENTRE);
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
        pf_text(c,90,4,"PARA MENU",PALE,RIGHT);
        pf_icons(c,u);
        pf_text(c,edge/2,21,pf_number(n,u->number,1),ICE,CENTRE);
        pf_text(c,edge+4,17,u->name,ICE,LARGE);
    }
    if (c->b > 33 && c->t < 104) pf_chain(c,u);
    if (c->b > 104) pf_footer(c,u);
}
static void pf_editor(PbxRect *c, const gp50_pbx_ui *u) {
    int move = u->page == P_MOVE || u->page == P_POSITION;
    const PbxTone *tone = pf_style(u);
    char n[4];
    pf_header(c,u,pf_number(n,u->number,1),"");
    pf_text(c,28,5,pf_scene(u->active),ICE,LEFT);
    if (u->flags & P_DIRTY) pf_text(c,54,5,"*",GOLD,LEFT);
    if (move) pf_text(c,155,5,u->page == P_MOVE ? "MOVER" : "INSERTAR",GOLD,RIGHT);
    else {
        pf_box(c,68,2,90,13,u->selection ? tone->glow : tone->band,1);
        unsigned last=u->param_page==(u->param_count+2u)/3u;
        pf_text(c,113,5,u->selection ? "+ BLOQUE / MAS" : last ? "PARA > MENU" : "PARA > PAGINA",
                u->selection ? INK : ICE,CENTRE);
    }
    if (c->b > 17 && c->t < 69) pf_chain(c,u);
    if (c->b < 70) return;
    unsigned b = u->focus & 15u;
    pf_fill(c,0,70,160,19,RGB(0x11283e));
    pf_fill(c,0,70,3,19,b<10 ? pf_colour[b] : GREY);
    pf_text(c,7,76,pf_module(b),ICE,LEFT);
    if (move) {
        pf_text(c,39,76,pbxf_group(b) ? "GRUPO DST-EQ" : "POSICION",PALE,LEFT);
        pf_print(c,134,76,u->position+1,GOLD,RIGHT); pf_text(c,136,76,"/6",PALE,LEFT);
        pf_text(c,80,96,"< GIRAR PARA >",ICE,CENTRE);
        pf_help(c,u->page == P_MOVE ? "PARA MOVER" : "PARA SEGUIR","EXIT ATRAS");
        return;
    }
    if (u->selection) {
        pf_text(c,92,76,"ACCIONES DEL BLOQUE",tone->glow,CENTRE);
        pf_help(c,"PARA ABRIR","EXIT ATRAS");
        pf_text(c,80,96,"MOVER / MODELO / AGREGAR",PALE,CENTRE);
        return;
    }
    if (!u->param_page) {
        int i = 0;
        while (i<u->path.n && u->path.tag[i] != u->focus) ++i;
        pf_text(c,36,76,"POS",PALE,LEFT);
        pf_text(c,61,76,pf_number(n,i+1,1),PALE,LEFT);
        pf_text(c,74,76,"/",PALE,LEFT);
        pf_text(c,82,76,pf_number(n,u->path.n,1),PALE,LEFT);
        pf_text(c,100,76,"PARA",tone->glow,LEFT);
    } else {
        char shortname[16]; int j=0;
        while (j<15 && u->detail[j]) { shortname[j] = u->detail[j]; ++j; }
        shortname[j] = 0;
        pf_text(c,33,76,shortname,ICE,LEFT);
    }
    pf_print(c,138,76,u->param_page+1,PALE,RIGHT); pf_text(c,140,76,"/",PALE,LEFT);
    pf_print(c,155,76,1u+(u->param_count+2u)/3u,PALE,RIGHT);
    pf_fill(c,0,90,160,38,NAVY);
    for (int i=0; i<3; ++i) {
        int cx = i == 0 ? 26 : i == 1 ? 80 : 133;
        if (i) pf_fill(c,cx-26,94,1,30,DIV);
        pf_text(c,cx,95,u->key[i],PALE,CENTRE);
        int large = pf_len(u->val[i]) <= 4;
        pf_text(c,cx,large ? 106 : 109,u->val[i],i == 0 && !u->param_page && u->val[0][1]=='F' ? GOLD : ICE,
                CENTRE | (large ? LARGE : 0));
    }
}

static const char *pf_notice(unsigned message) {
    static const char *const msg[] = {
        "", "CAPTURA OK / FALTA SAVE", "ESCENA CARGADA", "ESCENA VACIA",
        "DATOS NO VALIDOS", "REVISAR MODELO / EXP", "RECHAZADO / CPU", "SIN CONFIRMAR",
        "REVISAR / RECARGAR", "OCUPADO / REINTENTAR", "VALOR NO VALIDO", "ESCENA LLENA",
        "ORDEN OK / FALTA SAVE", "MOVER GRUPO DST-EQ", "EN USO / NO DUPLICABLE",
        "NO HAY OTRA INSTANCIA", "ASIGNADO A EXP", "ACTIVO EN ESTA SESION",
        "USAR EDITOR ORIGINAL", "MODELO OK / FALTA SAVE", "OCULTO / FALTA SAVE",
        "AGREGADO / FALTA SAVE", "CC104 FUERA DE RANGO", "AJUSTE OK / FALTA SAVE",
        "PRIMERO CARGA BASE", "VINCULADO / FALTA SAVE", "EDITA / LUEGO CAPTURA",
        "ACCION NO DISPONIBLE", "CAMBIO / VUELVE A ELEGIR"
    };
    _Static_assert(sizeof msg/sizeof msg[0] == PX_LIMIT, "notice count");
    return message < PX_LIMIT ? msg[message] : "REVISAR";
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
static unsigned pf_start(unsigned sel, unsigned n) {
    return sel < 3 || n <= 5 ? 0 : sel+3 >= n ? n-5 : sel-2;
}
static void pf_menu(PbxRect *c, const gp50_pbx_ui *u, const char *heading, const char *const *items, unsigned n) {
    unsigned start = pf_start(u->selection,n);
    pf_header(c,u,heading,"");
    pf_print(c,135,5,u->selection+1,ICE,RIGHT);
    pf_text(c,137,5,"/",PALE,LEFT); pf_print(c,155,5,n,PALE,RIGHT);
    for (unsigned i=start; i<n && i<start+5; ++i) pf_list_row(c,u,(int)(i-start),i,items[i],0);
    pf_help(c,"PARA ELEGIR","EXIT ATRAS");
}
static void pf_scene_page(PbxRect *c, const gp50_pbx_ui *u) {
    pf_header(c,u,"ESCENAS",u->flags & P_DIRTY ? "* SAVE" : "CC104");
    for (unsigned j=0; j<3; ++j) {
        int x = 3+52*(int)j;
        int valid = (u->slots & (1u<<j)) != 0, active = u->active == j;
        pf_box(c,x,26,50,44,j == u->selection ? ICE : DIV,2);
        pf_box(c,x+2,28,46,40,active ? pf_style(u)->band : NAVY,1);
        if (j) pf_text(c,x+25,35,pf_scene(j),valid ? ICE : MUTED,CENTRE | LARGE);
        else for (int m=0;m<4;++m) pf_glyph(c,x+6+10*m,35,(uint8_t)"BASE"[m],valid ? ICE : MUTED,2,4);
        pf_text(c,x+25,56,active ? "ACTIVA" : valid ? "LISTA" : "VACIA",active ? ICE : PALE,CENTRE);
    }
    pf_text(c,80,78,"GIRA PARA Y PULSA",ICE,CENTRE);
    pf_text(c,80,96,"CARGAR / CAPTURAR",PALE,CENTRE);
    pf_help(c,"PARA OPCIONES","EXIT ATRAS");
}
static void pf_action(PbxRect *c, const gp50_pbx_ui *u) {
    int exists = u->scene < 3 && (u->slots & (1u << u->scene));
    pf_header(c,u,pf_scene(u->scene),exists ? "ESCENA" : "VACIA");
    if (exists) pf_list_row(c,u,0,0,u->scene==u->active ? "RECARGAR ESCENA" : "CARGAR",0);
    else pf_text(c,80,25,"CREAR NUEVA ESCENA",PALE,CENTRE);
    pf_list_row(c,u,1,1,"CAPTURAR SONIDO ACTUAL",0);
    if (u->scene && exists) pf_list_row(c,u,2,2,"BORRAR ESCENA",0);
    pf_text(c,80,80,"CAPTURA EN EL PRESET",PALE,CENTRE);
    pf_text(c,80,96,"SAVE PARA CONSERVAR",GOLD,CENTRE);
    pf_help(c,"PARA ELEGIR","EXIT ATRAS");
}
static void pf_confirm(PbxRect *c, const gp50_pbx_ui *u) {
    static const char *const prompts[] = {
        "CAPTURAR EN", "BORRAR", "CAMBIAR MODELO", "APAGAR Y OCULTAR", "VINCULAR MODELO",
        "AUTO PARAMETROS", "AGREGAR", "CAMBIAR ESTADO", "CARGAR", "LIBERAR CONTROL",
        "P-VOL EN ESCENAS", "VINCULAR CONTROL"
    };
    unsigned a = u->action;
    pf_header(c,u,"CONFIRMAR",a == OP_LOAD ? "" : "* SAVE");
    if (a < sizeof prompts/sizeof prompts[0]) pf_text(c,80,27,prompts[a],PALE,CENTRE);
    const char *name = a == OP_CAPTURE || a == OP_CLEAR || a == OP_LOAD ? pf_scene(u->scene) :
                       a == OP_LEARN ? ((u->flags & P_AUTO) ? "OFF" : "ON") :
                       a == OP_VOLUME ? ((u->flags & P_PVOL) ? "OFF" : "ON") :
                       a == OP_MODEL || a == OP_INSERT || a == OP_FREE || a == OP_BIND ? u->detail : pf_module(u->family);
    pf_text(c,80,45,name,ICE,CENTRE | (pf_len(name)<=12 ? LARGE : 0));
    const char *info = a == OP_CAPTURE ? ((u->slots & (1u<<u->scene)) ? "REEMPLAZA ESTA ESCENA" : "COPIA EL SONIDO ACTUAL") :
                       a == OP_CLEAR ? "CONSERVA LAS OTRAS" :
                       a == OP_LOAD ? (u->scene==u->active ? "REPONE DATOS DE ESCENA" : "CAMBIA SIN GUARDAR") :
                       a == OP_LEARN ? "CAPTURA CAMBIOS Y P-VOL" :
                       a == OP_TOGGLE ? "N>S EXCLUYE AMP Y CAB" :
                       a == OP_FREE || (a == OP_VOLUME && (u->flags & P_PVOL)) ? "DESACTIVA AUTO PARAMS" :
                       a == OP_VOLUME ? "MASTER NO CAMBIA" :
                       a == OP_INSERT && (u->family == 3 || u->family == 4 || u->family == 9) ? "N>S EXCLUYE AMP Y CAB" :
                       a == OP_REMOVE ? "SE MUESTRA SI ESTA ON" :
                       a == OP_INSERT ? "ACTIVA ESTE BLOQUE" : "AFECTA TODAS LAS ESCENAS";
    pf_text(c,80,73,info,GOLD,CENTRE);
    const char *second = a == OP_MODEL || a == OP_REPAIR || (a == OP_INSERT && u->expected != u->next_id) ?
        "REINICIA SUS PARAMETROS" : a == OP_LOAD ? (u->scene==u->active ? "SOLO VALORES VINCULADOS" : "NO GUARDA EL PRESET") :
        a == OP_REMOVE ? "CONSERVA EL MODELO" : "DESPUES PULSA SAVE";
    pf_text(c,80,94,second,PALE,CENTRE);
    pf_help(c,"PARA OK","EXIT CANCELAR");
}
static void pf_preferences(PbxRect *c, const gp50_pbx_ui *u) {
    static const char *const themes[4] = {"AZUL","VERDE","NARANJA","ROJO"};
    static const char *const modes[2] = {"LEGACY","INDEXED"};
    int display = u->page == P_THEME;
    pf_header(c,u,display ? "GLOBAL / DISPLAY" : "GLOBAL / MIDI PBX",display ? "PBX" : "48-57");
    for (unsigned j=0; j<(display ? 4u : 2u); ++j) {
        pf_list_row(c,u,(int)j,j,display ? themes[j] : modes[j],display ? pf_tones[j].bar : 0u);
        if ((display ? u->theme : u->indexed) == j) pf_text(c,134,24+(int)j*18,"OK",ICE,RIGHT);
    }
    if (!display) {
        pf_text(c,80,60,u->selection ? "PAR OFF / IMPAR ON" : "0-63 OFF / 64-127 ON",PALE,CENTRE);
        pf_text(c,80,76,"CC104 = BASE SC1 SC2",ICE,CENTRE);
    }
    pf_text(c,80,97,display ? "PARA O K3 / SESION" : "AJUSTE DE SESION",PALE,CENTRE);
    pf_help(c,"PARA OK","EXIT CANCELAR");
}

static void pf_gallery(PbxRect *c, const gp50_pbx_ui *u) {
    if (u->page == P_ADD || u->page == P_REPAIR) {
        unsigned start = pf_start(u->selection,10);
        pf_header(c,u,u->page == P_ADD ? "+ BLOQUE" : "VINCULAR","GP-50");
        for (unsigned j=start; j<start+5; ++j) {
            unsigned b = pbxf_family(j+48u);
            int state = 0;
            for (int k=0; k<u->path.n; ++k)
                if (u->path.tag[k] == b) state = (u->path.on & (1u << k)) ? 2 : 1;
            pf_list_row(c,u,(int)(j-start),j,pf_module(b),pf_colour[b]);
            pf_text(c,135,(int)(24u+18u*(j-start)),state==2 ? "EN USO" : state==1 ? "OFF" : "LIBRE",PALE,RIGHT);
        }
        pf_help(c,"PARA ELEGIR","EXIT ATRAS");
        return;
    }
    if (u->page == P_BIND) {
        pf_header(c,u,"PARAMETROS",pf_module(u->family));
        pf_text(c,80,27,"< GIRAR PARA >",PALE,CENTRE);
        pf_text(c,80,48,u->detail,ICE,CENTRE | (pf_len(u->detail)<=12 ? LARGE : 0));
        pf_text(c,80,72,u->choice == P_NO ? "FUERA DE ESCENA" : "VINCULADO",pf_style(u)->glow,CENTRE);
        pf_text(c,80,94,u->choice == P_NO ? "VINCULAR PARAMETRO" : "LIBERAR PARAMETRO",PALE,CENTRE);
        pf_help(c,"PARA ELEGIR","EXIT ATRAS");
        return;
    }
    if (u->page == P_MODEL) {
        pf_header(c,u,"ELEGIR MODELO",pf_module(u->family));
        pf_box(c,3,27,154,38,pf_style(u)->band,2);
        pf_text(c,80,39,u->detail,ICE,CENTRE | (pf_len(u->detail)<=12 ? LARGE : 0));
        pf_print(c,73,75,u->model_index+1,PALE,RIGHT);
        pf_text(c,80,75,"/",PALE,CENTRE); pf_print(c,87,75,u->model_count,PALE,LEFT);
        pf_text(c,80,94,u->expected == u->next_id ? "< MODELO ACTUAL >" : "< GIRAR PARA >",GOLD,CENTRE);
        pf_help(c,"PARA SEGUIR","EXIT ATRAS");
        return;
    }
    pf_header(c,u,"RECURSOS","PBX");
    for (int j = 0; j < 3; ++j) {
        unsigned n = j == 0 ? u->cpu : j == 1 ? u->arm : u->monitor;
        int y = 24+22*j;
        pf_text(c,7,y,j == 0 ? "CPU" : j == 1 ? "ARM" : "DSP",ICE,LEFT);
        pf_fill(c,34,y,80,7,TRACK);
        if (n <= 100) {
            pf_fill(c,34,y,(int)(n*4/5),7,n < 90 ? pf_style(u)->bar : WARNING);
            pf_print(c,145,y,n,ICE,RIGHT); pf_text(c,148,y,"%",PALE,LEFT);
        } else pf_text(c,151,y,"--",MUTED,RIGHT);
    }
    pf_text(c,6,92,"PARAMS DE ESCENA",PALE,LEFT);
    pf_print(c,129,92,u->bindings,ICE,RIGHT); pf_text(c,131,92,"/42",PALE,LEFT);
    pf_help(c,"PBX","EXIT ATRAS");
}
static void pf_page(PbxRect *c, const gp50_pbx_ui *u) {
    static const char *const tools[] = {"ESCENAS","EDITAR CADENA","+ BLOQUE","DISPLAY","MIDI PBX",
                                        "OPCIONES ESCENA","CPU / ARM / DSP","EDITOR ORIGINAL"};
    static const char *const settings[] = {"ESCENAS","DISPLAY","MIDI PBX","OPCIONES ESCENA","CPU / ARM / DSP"};
    static const char *const context[] = {"INSERTAR DESPUES","INSERTAR ANTES","AGREGAR AL FINAL",
                                          "MOVER","CAMBIAR MODELO","APAGAR Y OCULTAR","EDITOR ORIGINAL"};
    static const char *const options[] = {"AUTO PARAMETROS","VINCULAR NUEVO MODELO","P-VOL EN ESCENAS","ELEGIR PARAMETROS"};
    switch (u->page) {
        case P_HOME: pf_home(c,u); break;
        case P_EDIT: case P_MOVE: case P_POSITION: pf_editor(c,u); break;
        case P_TOOLS: pf_menu(c,u,u->global ? "GLOBAL / PBX" : "PBX GUITAR",u->global ? settings : tools,u->global ? 5 : 8); break;
        case P_CONTEXT: pf_menu(c,u,pf_module(u->focus & 15u),context,7); break;
        case P_OPTIONS:
            pf_menu(c,u,"OPCIONES ESCENA",options,4);
            pf_text(c,137,24,(u->flags & P_AUTO) ? "ON" : "OFF",PALE,RIGHT);
            pf_text(c,137,60,(u->flags & P_PVOL) ? "ON" : "OFF",PALE,RIGHT);
            break;
        case P_SCENES: pf_scene_page(c,u); break;
        case P_ACTION: pf_action(c,u); break;
        case P_CONFIRM: pf_confirm(c,u); break;
        case P_THEME: case P_MIDI: pf_preferences(c,u); break;
        default: pf_gallery(c,u); break;
    }
}
uint32_t pbxf_draw(const gp50_pbx_ui *u, uint16_t *pixels, uint32_t x1, uint32_t x2, uint32_t y1, uint32_t y2) {
    if (!u || !pixels || ((uintptr_t)pixels & 1u) || x1>x2 || y1>y2 || x2>=P_LCD_W || y2>=P_LCD_H ||
        (x2-x1+1)*(y2-y1+1)>P_LCD_PIXELS || u->page>=P_LIMIT || u->path.n>P_MAX ||
        u->scene >= 3 || u->external || !u->valid) return 0;
    PbxRect area = {pixels,(int16_t)x1,(int16_t)y1,(int16_t)(x2+1),(int16_t)(y2+1)};
    pf_fill(&area,0,0,160,128,NIGHT);
    pf_page(&area,u);
    if (u->message) {
        unsigned x = u->message;
        int bad = (x >= PX_NO_SCENE && x <= PX_FULL) || x == PX_INDEX || x == PX_UNAVAILABLE ||
                  x == PX_ABSENT || x == PX_EXP || x == PX_ALREADY || x == PX_CHANGED;
        int y = u->page == P_HOME ? 61 : 89;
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
