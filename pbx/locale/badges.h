/* A corner label occupies just the top edge and the free space above.
 * Draw it after the chain so partially clipped rows never erase it. */
static __attribute__((noinline)) void stomp_badges(PbxRect *c, const gp50_pbx_ui *u) {
    /* Three steps, one bright marker. Only Scene Nav adds this glyph. */
    if (c->t<15 && u->detail[1]==3) {
        for(int i=0;i<3;++i)
            pf_box(c,44+i*8,4,6,7,u->active==i?GOLD:MUTED,1);
    }
    if (c->b<=33) return;
    int n=u->path.n, first=(n+1)/2;
    for (int i=0;i<n;++i) {
        unsigned flags=u->path.tag[i]>>4;
        if (!flags) continue;
        int x=(i<first ? pf_left(first,i) : pf_left(n-first,n-1-i))+14;
        int y=(n==1 ? 68 : i<first ? 53 : 83)-15;
        for (unsigned k=0;k<2;++k) if (flags&(1u<<k)) {
            int left=x-(!k && flags==3 ? 9 : 0);
            /* 3 x 5 digits, most significant row first. */
            unsigned digit=k ? 071747u : 026227u;
            for (int j=0;j<9;++j) {
                int v=y+j;
                if (v<c->t || v>=c->b) continue;
                for (int a=0;a<9;++a) {
                    int h=left+a;
                    if (h<c->l || h>=c->r) continue;
                    unsigned lit=j>=2 && j<=6 && a>=3 && a<=5 &&
                        (digit >> ((6-j)*3+5-a) & 1u);
                    c->px[(v-c->t)*(c->r-c->l)+h-c->l]=
                        (!a || a==8 || !j || j==8 || lit) ? INK : k ? GOLD : RGB(0x55e2ff);
                }
            }
        }
    }
}
