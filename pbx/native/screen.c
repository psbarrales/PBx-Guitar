/* Window 5 is already in controller coordinates. PBx scene rows arrive
 * via V's draw branch. Paint exactly one half-turn in either case, never
 * rotate the original pixels underneath. All labels fit the physical LCD. */
#include "flow.h"
extern const uint8_t wf_font[95][7];
#define RGB565(v) ((((v)>>8)&0xf800u)|(((v)>>5)&0x7e0u)|(((v)>>3)&31u))
#define PIX(v) ((uint16_t)((RGB565(v)<<8)|(RGB565(v)>>8)))
enum { INK=PIX(0x030e19),BOX=PIX(0x102339),ICE=PIX(0xf7fbff),PALE=PIX(0xbed0e3),
       AMBER=PIX(0xffd56b),RED=PIX(0xff9481),GREEN=PIX(0x6ce8b1) };
static const uint16_t accent[4]={PIX(0x1468cf),PIX(0x09764d),PIX(0xad4800),PIX(0xbd2c3d)};
static const char *const names[4]={"BASE","SC1","SC2","WHOLE PRESET"};
typedef struct { uint16_t *p; int x,y,a,b,width; } Canvas;
#include "ink.h"
static void band(Canvas *c,int y,int h,uint16_t v) {
    int last=y+h;
    if (y<c->y)y=c->y;
    if (last>c->b+1)last=c->b+1;
    while(y<last) {
        uint16_t *p=c->p+(c->b-y)*c->width;
        for(int i=0;i<c->width;i++)p[i]=v;
        ++y;
    }
}
static unsigned len(const char *s) { unsigned i=0; while(i<26 && s[i])++i; return i; }
/* Window 5 already has a hardware-oriented clip. This retains the
 * half-turn and the original 26-character and 6-dot advance limits. */
#ifdef W_HOST
#define SOFT_LABEL
#else
#define SOFT_LABEL __attribute__((section(".ui.say"),noinline))
#endif
static SOFT_LABEL void say(Canvas *c,int x,int y,const char *s,uint16_t colour) {
    if (y+6<c->y || y>c->b) return;
    if (x<0) x=(161-(int)len(s)*6)/2;
    for (unsigned k=0;k<26 && s[k];++k,x+=6) {
        if (x>c->a || x+4<c->x) continue;
        unsigned ch=(uint8_t)s[k];
        if(ch<32 || ch>126)ch='?';
        for(int j=0;j<7;j++) {
            if (y+j<c->y || y+j>c->b) continue;
            unsigned mask=soft_row(soft_small[ch-32],(unsigned)j);
            for(int i=0;i<5;i++,mask>>=2) {
                unsigned a=mask&3u;
                if (a && x+i>=c->x && x+i<=c->a)
                    ink(c->p+(c->b-y-j)*c->width+(c->a-x-i),colour,a);
            }
        }
    }
}
static void digits(Canvas *c,int x,int y,unsigned n) {
    char a[3]={(char)('0'+n/10),(char)('0'+n%10),0};
    if(n<100)say(c,x,y,a,AMBER);
}
static void bottom(Canvas *c,const char *left,const char *right) {
    band(c,113,15,BOX); say(c,4,117,left,PALE);
    say(c,157-(int)len(right)*6,117,right,ICE);
}
static const char *problem(unsigned n) {
    switch(n) {
        case WM_BUSY: return "BUSY";
        case WM_CHANGED: return "PRESET CHANGED";
        case WM_LOCKED: return "CHECK SCENES";
        case WM_FULL: return "SCENE FULL";
        case WM_CONFLICT: return "CHECK MODEL / EXP";
        case WM_UNKNOWN: return "CHECK PRESET";
        default: return "SAVE REFUSED";
    }
}
static unsigned covers(const Canvas *c,int x,int y) {
    return x>=c->x && x<=c->a && y>=c->y && y<=c->b;
}
static void save_view(Canvas *c,WPrompt *v,uint16_t col) {
    band(c,0,16,col);
    if (v->phase==W_PICK && v->choice<=W_ALL) {
        char label[11];
        for(unsigned i=0;i<10;i++) {
            uint8_t ch=wf_name[i];
            label[i]=ch?(ch>=32 && ch<=126?(char)ch:'?'):0;
        }
        label[10]=0;
        say(c,5,5,"SAVE TO",ICE); digits(c,69,5,v->dest); say(c,94,5,label,ICE);
        for(unsigned i=0;i<4;i++) {
            int y=19+18*(int)i;
            if (i==v->choice) band(c,y,17,col);
            say(c,8,y+5,names[i],ICE);
            if (i<3) {
                if (i==v->active) say(c,109,y+5,"ACTIVE",ICE);
                else if (!(v->slots&(1u<<i))) say(c,127,y+5,"NEW",PALE);
            }
            if (i==v->choice) say(c,151,y+5,">",ICE);
        }
        if (v->dest!=v->owner) say(c,-1,97,"REPLACES DESTINATION",RED);
        else if (v->notice) say(c,-1,97,problem(v->notice),AMBER);
        bottom(c,"EXIT",v->notice?"LOCKED":"SAVE");
        /* These are logical LCD positions after the one rotation.
         * Count only a valid, visible render in PICK, never a tick. */
        v->sizes|=(uint8_t)(covers(c,71,8) | (covers(c,12,27+18*v->choice)<<1) |
                            (covers(c,79,100)<<2) | (covers(c,145,120)<<3));
    } else if (v->phase==W_REFUSED || v->phase==W_UNCERTAIN) {
        unsigned uncertain=v->phase==W_UNCERTAIN;
        say(c,5,5,uncertain?"VERIFY":"NOT SAVED",ICE);
        say(c,-1,54,problem(v->notice),RED);
        if (uncertain) say(c,-1,75,"DO NOT RETRY",PALE);
        bottom(c,"EXIT",uncertain || v->notice==WM_CHANGED?"":"SAVE");
    } else say(c,-1,59,"SAVING",ICE);
}
uint32_t w_transfer(uint32_t a,uint32_t b,uint32_t d,uint32_t e,uint16_t *p) {
    WPrompt *v=wp();
    if (p && !((uintptr_t)p&1u) && b<160 && e<128 && b>=a && e>=d &&
        (b+1-a)*(e+1-d)<=1600 && v->phase && v->phase<=W_UNCERTAIN &&
        (wf_window()&255u)==W_SAVE && v->panel && wf_above(v->panel)) {
        Canvas c={p,159-(int)b,127-(int)e,159-(int)a,127-(int)d,(int)(b+1-a)};
        band(&c,0,128,INK);
        save_view(&c,v,accent[WRAM->pbx_ui.theme&3u]);
    }
    return wf_transfer(a,b,d,e,p);
}
