
uint8_t wf_record[426],wf_number[2],wf_name[11]="Synthetic ";
volatile uint8_t wf_changed1,wf_changed2;
static uint32_t gate,stage_error,attempts;
unsigned gp50_pbx_dispatch(unsigned);
uint32_t wf_claim(const gp50_feature_entry *p,unsigned n){
 assert(n==1); if(p==WF){assert(!held);held=1;*WF->gate=2;}return 1;
}
uint32_t wf_crc32(const uint8_t *p,uint32_t n){
 unsigned crc=~0u;
 for(unsigned i=0;i<n;++i){crc^=p[i];for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
 return ~crc;
}
uint32_t wf_digit(uint8_t *w,uint8_t *e){(void)w;(void)e;assert(0);return 0;}
uint32_t auto_wah_save(const gp50_ctx *c,uint8_t *p,unsigned n){(void)c;(void)p;(void)n;return 0;}
uint32_t pbx_layout_save(const gp50_ctx *c,uint8_t *p,unsigned n){(void)c;(void)p;(void)n;return 0;}
void wf_notify(unsigned a,unsigned b,unsigned c){assert(a==5 && b==slot && c==0);}
uint32_t wf_original_handler(uint8_t *h){return w_submit(w_dest(h),wf_name);}
#define S body.first
struct Preset { unsigned model,vol,m;float params[10][5]; unsigned n;uint8_t record[176]; };
static struct Preset disk;
uint32_t wf_store(unsigned target,uint8_t *b) {
 assert(target==slot && b==wf_record && wp()->n==ram.save_records[1] && ram.save_used==12u+wp()->n);
 assert(memcmp(ram.save_records+2,"pbx_scenes",10)==0);
 ++attempts;if(stage_error)return 1;
 ++stores;disk.model=models[7];disk.vol=volume;disk.m=mask;
 memcpy(disk.params,param,sizeof param);
 disk.n=wp()->n;memcpy(disk.record,ram.save_records+12,disk.n);return 0;
}
static void reboot(void){
 memset(&body,0,sizeof body);memset(&ram,0,sizeof ram);
 models[7]=disk.model;volume=disk.vol;mask=disk.m;memcpy(param,disk.params,sizeof param);
 ram.save_owner=slot+1;dirty=0;load_record(disk.record,disk.n);tick();assert(S.active<3);
}
static unsigned raw_guard;
static unsigned save(unsigned idx){
 uint8_t w[100]={0},right[8]={0};w[28]=21;w[92]=slot;right[4]=1;
 window=5;wp()->phase=0;pbx_put16(wf_number,slot);ram.save_owner=slot+1;
 unsigned last=stores; w_save(w);assert(wp()->phase==W_PICK && wp()->choice==S.active);
 for(unsigned k=0;k<3 && wp()->choice!=idx;k++) w_turn(w,right);
 assert(wp()->choice==idx && stores==last);wp()->sizes=15;/* LCD paint acknowledgement only */
 if(raw_guard){
  WUndo keep;wp()->phase=W_CHECK;
  if(w_apply(w,&keep)){wf_original_handler(w);w_finish(&keep);}
 }else w_save(w);
 window=3;assert(!held && !guarded);
 if(stores==last){if(!raw_guard){assert(wp()->phase==W_IDLE && wp()->notice==WM_TOAST);return 0;}assert(wp()->phase==W_REFUSED && (wp()->notice==WM_CONFLICT || wp()->notice==WM_DLY || wp()->notice==WM_REFUSED || wp()->notice==WM_FULL));return 0;}
 assert(stores==last+1 && wp()->phase==W_IDLE && idx==S.active);return 1;
}
static void init(int diff){
 memset(&body,0,sizeof body); memset(&ram,0,sizeof ram);
 WF->ctx=ctx;WF->gate=&gate;gate=1;ram.save_owner=slot+1;window=3;dirty=0;
 mask=132;models[7]=0xb000000;volume=45;
 param[2][0]=32;param[7][0]=19;param[7][1]=250;param[7][2]=22;param[7][3]=0;param[7][4]=1;
 load_record(0,0);assert(command(PBX_CAPTURE,0)==0);
 volume=53;param[2][0]=54;if(diff)param[7][0]=30;
 assert(!command(PBX_CAPTURE,1));
 tick();assert(S.active==1 && !S.opaque_n && S.seedtoken[7]);
 assert(save(1));reboot();assert(S.active==1);
}

static unsigned binding,deny_model,selects;
unsigned dl_assigned(void){return binding;}
uint32_t gp50_block_select(uint32_t b,uint32_t id){
 assert(b==7 && (id>>24)==11);
 ++selects;
 if(deny_model){--deny_model;return GP50_REFUSED;}
 models[7]=id;param[7][0]=50;param[7][1]=id==0xb000005?150:375;param[7][2]=34;param[7][3]=0;param[7][4]=0;
 return GP50_OK;
}
static void edit(unsigned model,unsigned time,unsigned mix,unsigned gain,unsigned level,unsigned bypass){
 models[7]=0xb000000+model;param[7][0]=mix;param[7][1]=time;param[7][2]=mix+10;param[7][4]=mix&1;
 param[2][0]=gain;volume=level;mask=bypass?4:132;dirty=1;
}
static void trio(void){
 init(1);edit(1,1350,41,77,66,1);assert(save(1));reboot();
 press();key(P_K1,1);back();assert(S.active==2 && models[7]==0xb000001);
 edit(2,630,36,74,59,0);assert(save(2));reboot();assert(S.active==2);
}
static void check_trio(unsigned i){
 unsigned ms[]={250,1350,630},mix[]={19,41,36},fb[]={22,51,46},gain[]={32,77,74},pv[]={45,66,59};
 assert(S.active==i && models[7]==0xb000000+i && volume==pv[i] && param[2][0]==gain[i]);
 assert(param[7][0]==mix[i] && param[7][1]==ms[i] && param[7][2]==fb[i] && !param[7][3] && param[7][4]==(mix[i]&1) && mask==(i==1?4:132));
}
static void checks(void){
 trio();check_trio(2);
 unsigned n=stores;
 for(unsigned i=0;i<24;i++){assert(!gp50_pbx_dispatch(i%3));check_trio(i%3);}
 assert(stores==n);
 for(unsigned i=0;i<3;i++){
  reboot();assert(!gp50_pbx_dispatch(i));check_trio(i);
  edit((i+1)%3,311,37,71,55,0);assert(save(i));reboot();
  assert(S.active==i && models[7]==0xb000000+(i+1)%3 && param[7][1]==311);
  for(unsigned j=0;j<3;j++)if(j!=i){assert(!gp50_pbx_dispatch(j));check_trio(j);}
  trio();
 }
 for(unsigned i=0;i<3;i++){
  assert(!gp50_pbx_dispatch(i));edit((i+1)%3,387,44,69,64,0);
  unsigned dest=(i+2)%3;assert(save(dest));reboot();
  assert(S.active==dest && models[7]==0xb000000+(i+1)%3 && param[7][1]==387);
  for(unsigned j=0;j<3;j++)if(j!=dest){assert(!gp50_pbx_dispatch(j));check_trio(j);}
  trio();
 }
 puts("PASS Pure / Analog / Tape: K1 new slot, CC104 x24, bypass, trail, gain, P-VOL, SAVE from each scene to same / other, cold load");
 for(unsigned v3=0;v3<2;++v3){
  if(v3)trio();else init(1);
  struct Preset keep=disk;
  unsigned count=attempts;uint8_t before[176],after[176];
  unsigned size=dl_encode(&S.bank,0,S.active,before,176);
  edit(v3?1:2,555,40,39,66,1);
  binding=1;assert(!save(0));binding=0;
  exp_state.enabled=1;exp_state.block=7;assert(!save(0));exp_state.enabled=0;
  param[7][3]=1;assert(!save(0));param[7][3]=0;
  unsigned id=models[7];models[7]=0xb000006;assert(!save(0));models[7]=id;
  assert(attempts==count);
  stage_error=1;assert(!save(0));stage_error=0;
  assert(attempts==count+1 && !memcmp(&keep,&disk,sizeof disk));
  assert(dl_encode(&S.bank,0,S.active,after,176)==size && !memcmp(before,after,size));
  assert(dirty && !S.recovery && S.chain[7]==keep.model);
  assert(save(0));reboot();assert(S.active==0 && param[7][1]==555);
 }
 puts("PASS V2 and V3: Sync on, incompatible, DLY EXP / mapping, store refusal, rollback, single retry");
 trio();n=stores;
 binding=1;assert(gp50_pbx_dispatch(0));binding=0;check_trio(2);
 param[7][3]=1;assert(gp50_pbx_dispatch(1));param[7][3]=0;check_trio(2);
 deny_model=1;assert(gp50_pbx_dispatch(1));check_trio(2);
 reject_param=1;assert(gp50_pbx_dispatch(1));check_trio(2);
 assert(!gp50_pbx_dispatch(1));check_trio(1);
 refusal=7;assert(gp50_pbx_dispatch(0));refusal=100;check_trio(1);
 param[7][0]=33;dirty=1;assert(!gp50_pbx_dispatch(1) && param[7][0]==33);
 assert(!gp50_pbx_dispatch(2) && !gp50_pbx_dispatch(1) && param[7][0]==33);
 assert(stores==n);reboot();check_trio(2);
 reject_param=2;assert(gp50_pbx_dispatch(1));assert(S.recovery && S.active==GP50_NONE);
 reboot();check_trio(2);
 assert(!w_request(&S,PBX_CLEAR,1,0,0,0));assert(!dl_get(&ctx,wf_record,176));
 assert(dl_set(&ctx,wf_record,0)==GP50_REFUSED);
 assert(save(2));reboot();assert(!(S.bank.flags&2) && gp50_pbx_dispatch(1));
 assert(!gp50_pbx_dispatch(0));check_trio(0);
 puts("PASS CPU/model/param/rollback failures, quarantine, unsaved drafts, CLEAR and missing slot");
}
static void stress(void){
 trio();
 PbxState s=S, t;
 PbxBank *b=&s.bank;memset(b,0,sizeof *b);
 b->flags=7|PBX_AUTO|PBX_PVOL|16;b->volume[0]=45;b->volume[1]=53;b->volume[2]=66;
 b->mask[0]=4;b->mask[1]=132;b->mask[2]=128;
 const unsigned ids[10]={0x1b,0x1000015,0x300007c,0x700002f,0,0x100003a,0x4000028,0,0xc000041,0};
 for(unsigned j=0;j<10;j++)if(ids[j]){
  unsigned token=pbx_token(j,ids[j]);assert(token);
  for(unsigned p=0;p<8;p++)if(pbx_scale(token,p)->bits){
   PbxBinding *l=&b->link[b->count++];l->token=token;l->param=p;
   l->value[0]=0;l->value[1]=1;l->value[2]=1;
  }
 }
 assert(b->count==35 && pbx_size(b)==144);
 uint8_t r[176],copy[176];
 unsigned n=dl_encode(b,0,2,r,176);
 assert(n==162 && !pbx_decode(&t.bank,r,n) && dl_decode(&t.bank,r,n));
 assert(dl_encode(&t.bank,0,2,copy,176)==n && !memcmp(copy,r,n));
 for(unsigned k=0;k<n;k++){assert(!dl_decode(&t.bank,r,k));assert(!dl_encode(b,0,2,copy,k));}
 for(unsigned k=0;k<n*8;k++){
  r[k/8]^=1u<<(k%8);assert(!dl_decode(&t.bank,r,n));r[k/8]^=1u<<(k%8);
 }
 for(unsigned k=0;k<4;k++){
  memcpy(copy,r,n);unsigned idx[]={145,146,149,148};copy[idx[k]]=255;
  pbx_put16(copy+n-2,pbx_crc(copy,n-2));assert(!dl_decode(&t.bank,copy,n));
 }
 r[145]=5;pbx_put16(r+n-2,pbx_crc(r,n-2));
 load_record(r,n);assert(S.opaque_n==n && !memcmp(S.opaque,r,n));
 assert(dl_save(&ctx,copy,176)==n && !memcmp(r,copy,n));
 reboot();check_trio(2);
 models[7]=0xb000000;load_record(disk.record,disk.n);
 assert(S.recovery && S.active==GP50_NONE);
 reboot();check_trio(2);
 puts("PASS 35 rows, 162/176, 1296 flips, 162 truncations, 162 short buffers, bad fields, opaque quarantine, wrong stock model");
}
static void recovery(void){
 /* V2 never has to select the same model. Existing Sync and mappings
  * must not block bypass, volume and gain edits on unprotected fields. */
 init(0);param[7][3]=1;assert(save(1)==0); /* seed was unsynced */
 disk.params[7][3]=1;reboot();binding=1;
 exp_state=(gp50_expression){.enabled=1,.block=7,.param=2};
 unsigned before=selects;
 param[7][2]=62;param[7][0]=29;dirty=1;
 assert(save(2) && disk.record[0]==2);
 reboot();param[7][2]=78;
 assert(!gp50_pbx_dispatch(0) && param[7][2]==78 && param[7][0]==19);
 assert(!gp50_pbx_dispatch(2) && param[7][2]==78 && param[7][0]==29);
 assert(selects==before && param[7][3]==1);
 binding=0;exp_state.enabled=0;
 for(unsigned k=0;k<3;k++){
  init(1);edit(1,1350,41,77,66,1);
  struct Preset old=disk;
  if(k==1){stage_error=1;assert(!save(1));stage_error=0;}
  unsigned n=attempts;
  if(k==2){
   deny_model=1;assert(gp50_pbx_dispatch(0));
   assert(models[7]==0xb000001 && S.chain[7]==0xb000000 && S.seedtoken[7]);
   assert(S.active==1 && dirty && !S.recovery && param[7][1]==1350);
  }
  press();key(P_K1,-1);back();check_trio(0);
  assert(!gp50_pbx_dispatch(1));check_trio(1);
  assert(attempts==n && !memcmp(&disk,&old,sizeof old));
  assert(save(1) && disk.record[0]==3);reboot();check_trio(1);
 }
 /* A historical V3 with a common ID remains usable before SAVE even
  * when mapped. Make a valid Analog BASE from the original 250 ms row. */
 struct Preset separate=disk;
 assert(disk.record[disk.n-17]==0 && disk.record[disk.n-12]==1);
 disk.record[disk.n-17]=1;
 pbx_put16(disk.record+disk.n-2,pbx_crc(disk.record,disk.n-2));
 binding=1;before=selects;unsigned n=attempts;
 reboot();assert(S.seedtoken[7] && !gp50_pbx_dispatch(0));
 assert(param[7][1]==250 && models[7]==0xb000001);
 assert(!gp50_pbx_dispatch(1));check_trio(1);
 assert(attempts==n && selects==before);binding=0;
 disk=separate;reboot();
 /* Returning to a single common model preserves the other columns,
  * including time, Trail, bypass and unrelated edits. */
 edit(0,375,27,71,55,1);stage_error=1;
 assert(!save(1));stage_error=0;
 assert(S.chain[7]==0xb000001 && !S.seedtoken[7] && disk.record[0]==3);
 assert(save(1) && disk.record[0]==2);reboot();
 binding=1;before=selects;
 assert(!gp50_pbx_dispatch(0));check_trio(0);
 assert(!gp50_pbx_dispatch(1) && param[7][0]==27 && param[7][1]==375);
 assert(param[7][2]==37 && param[7][4]==1 && param[2][0]==71 && volume==55 && mask==4);
 assert(before==selects);binding=0;
 /* No adoption of a draft which cannot be represented safely. */
 init(1);edit(1,1350,41,77,66,1);binding=1;
 before=attempts;
 assert(!save(1) && wp()->notice==WM_DLY && gp50_pbx_dispatch(0));
 assert(S.active==1 && dirty && models[7]==0xb000001 && attempts==before);
 edit(0,250,30,77,66,1);assert(!gp50_pbx_dispatch(0));check_trio(0);
 assert(attempts==before);binding=0;
 puts("PASS V2 shared Sync/EXP, K1 and CC104 draft recovery, refusal, convergence and rollback");
}
/* The hardware reload boundary is stubbed here. The private image tests
 * separately execute the NDS32 same-slot reload and real window dispatch. */
static unsigned reloads;
uint32_t wf_home(void){window=3;return 0;}
uint32_t wf_escape(uint8_t *w){(void)w;window=3;return 0;}
uint32_t wf_character(uint8_t *w,uint8_t *e){(void)w;(void)e;assert(0);return 0;}
uint32_t wf_erase(uint8_t *w,uint8_t *e){(void)w;(void)e;assert(0);return 0;}
void dl_reload_slot(unsigned id){
 assert(id==slot && !held && !guarded && gate==1 && wp()->phase==W_IDLE);
 ++reloads;reboot();
}
static void rescue_cases(void){
 for(unsigned reason=1;reason<=DR_READ;++reason){
  init(1);
  if(reason==DR_SEED){disk.params[7][3]=1;reboot();}
  struct Preset keep=disk;
  unsigned n=attempts,r=reloads;
  edit(1,1350,41,77,66,1);
  if(reason<=DR_OWNER)binding=reason;
  if(reason==DR_EXP)exp_state=(gp50_expression){.enabled=1,.block=7,.param=1};
  if(reason==DR_TARGET)models[7]=0xb000009;
  if(reason==DR_SOURCE)S.chain[7]=0xb000006;
  if(reason==DR_ROWS)S.seedtoken[7]=0;
  if(reason==DR_SYNC)param[7][3]=1;
  if(reason==DR_READ)param[7][0]=110;
  assert(!save(1) && reloads==r+1 && window==3);
  assert(n==attempts && !memcmp(&disk,&keep,sizeof keep));
  assert(S.active==1 && models[7]==keep.model && !dirty);
  assert(!gp50_pbx_dispatch(0) && S.active==0 && attempts==n);
  binding=0;exp_state.enabled=0;
 }
 init(1);edit(1,1350,41,77,66,1);
 stage_error=1;unsigned r=reloads;assert(!save(1)&&reloads==r+1);stage_error=0;
 assert(!gp50_pbx_dispatch(0));
 for(unsigned base=0;base<2;base++)for(unsigned id=0;id<3;id++)for(unsigned n=0;n<11;n++){
  init(1);
  if(base){disk.params[7][3]=1;disk.params[7][1]=n;reboot();}
  edit(id,base?322:n,41,77,66,1);param[7][3]=!base;
  assert(save(1)&&disk.record[0]==4);reboot();
  for(unsigned i=0;i<4;i++){
   unsigned sc=i%2;
   if(i<2)assert(!gp50_pbx_dispatch(sc));
   else {press();key(P_K1,sc?1:-1);back();}
   assert(S.active==sc && models[7]==0xb000000+(sc?id:0));
   assert(param[7][3]==(sc?!base:base) && param[7][1]==(sc?(base?322:n):(base?n:250)));
   assert(param[7][0]==(sc?41:19) && param[7][2]==(sc?51:22));
  }
  disk.record[0]=3;pbx_put16(disk.record+disk.n-2,pbx_crc(disk.record,disk.n-2));
  assert(!dl_decode(&S.bank,disk.record,disk.n));
 }
 puts("PASS automatic refusal recovery, 66 V4 cold boots, 11 divisions, K1/CC104, V3 isolation");
}
/* Public service slots. Slapback exposes no Sync. V2 cannot express its
 * Trail slot. Exercise real SAVE, re-open, and return in both directions. */
static void slap_cases(void){
 for(unsigned from=0;from<3;from++)for(unsigned to=0;to<3;to++)
 for(unsigned tail=0;tail<2;tail++)for(unsigned end=0;end<2;end++){
  init(0);
  unsigned ids[]={0xb000005,0xb000002,0xb000002};
  unsigned time[]={150,500,8};
  disk.model=ids[from];disk.params[7][1]=time[from];
  disk.params[7][3]=from?from==2:tail;disk.params[7][4]=from?tail:99;
  reboot();
  models[7]=ids[to];param[7][1]=time[to];param[7][3]=to?to==2:end;param[7][4]=to?end:99;
  dirty=1;assert(save(1));
  if((!from || !to) && (from!=to || tail!=end))assert(disk.record[0]==5);
  reboot();
  for(unsigned step=0;step<4;step++){
   unsigned sc=step%2,model=sc?to:from;
   if(step<2)assert(!gp50_pbx_dispatch(sc));
   else {press();key(P_K1,sc?1:-1);back();}
   assert(S.active==sc && models[7]==ids[model] && param[7][1]==time[model]);
   assert(param[7][model?4:3]==(sc?end:tail));
   if(model)assert(param[7][3]==(model==2));
  }
  if(disk.record[0]==5){
   unsigned off=disk.n-17+(from?5:0);
   disk.record[off+4]|=128;disk.record[off+2]=2;disk.record[off+3]=0;
   pbx_put16(disk.record+disk.n-2,pbx_crc(disk.record,disk.n-2));
   assert(!dl_decode(&S.bank,disk.record,disk.n));
  }
 }
 puts("PASS Slapback / Tape free / Tape Sync, Trail both ways, 36 reboots, invalid Sync");
}
int main(void){
 slap_cases();
 rescue_cases();
 raw_guard=1; /* Retain the original lower-level undo tests before automatic recovery. */
 recovery();
 stress();
 checks();
 for(unsigned dest=1;dest<=2;++dest)for(unsigned div=0;div<2;++div){
  init(div);assert(disk.record[0]==2);
  edit(1,1350,41,77,66,1);assert(save(dest));assert(disk.record[0]==3);
  printf("V3 %u, %u, record %u\n",dest,div,disk.n);
  reboot();assert(S.active==dest);
  unsigned n=stores;
  press();for(unsigned i=dest;i>0;--i){key(P_K1,-1);assert(S.active==i-1);}
  back();assert(S.active==0 && param[2][0]==32 && volume==45 && models[7]==0xb000000 && param[7][0]==19 && param[7][1]==250 && mask==132);
  assert(!gp50_pbx_dispatch(1) && S.active==1 && param[2][0]==(dest==1?77:54) && volume==(dest==1?66:53));
  if(dest==2)assert(param[7][0]==(div?30:19));
  assert(!gp50_pbx_dispatch(dest) && param[2][0]==77 && volume==66 && stores==n && mask==4 && param[7][1]==1350);
 }
 return 0;
}
