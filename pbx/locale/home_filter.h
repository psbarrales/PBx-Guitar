static inline void home_filter(gp50_pbx_ui *u){
    /* Filter the LCD snapshot only, after resolving both stomp owners.
     * The editor and signal path retain the original ten slots. */
    PbxPath *p=&u->path;
    unsigned n=0,on=0;
    for(unsigned j=0;j<p->n;j++){
        unsigned tag=p->tag[j], enabled=(p->on>>j)&1u;
        if(!enabled && !(tag&48u))continue;
        on|=enabled<<n;
        p->tag[n++]=tag;
    }
    for(unsigned j=n;j<p->n;j++)p->tag[j]=0;
    p->n=n;p->on=on;
}
