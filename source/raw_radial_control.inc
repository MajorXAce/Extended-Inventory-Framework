/* Module2 uses the existing Host, strict control_check, export names and SDK
 * callback. No second scheduler/transport; independent bounded scalar mailbox. */
typedef struct RawBinding {Control control;uint64_t epoch,setup_nonce,protocol_nonce;} RawBinding;
typedef struct RawControl {
 volatile LONG64 diag;volatile LONG requests,statuses,initialized,ended,loaded,access;
 DWORD owner;unsigned bound,attempted,armed,quiet,finish_pending,exports,write_attempted,reason,ticks,commands;
 RawBinding binding;unsigned char output[6400];
} RawControl;
static RawControl raw;
static LONG64 raw_get(void){return InterlockedCompareExchange64(&raw.diag,0,0);}
static void raw_publish(void){unsigned i;RfpStats p;radial_forwarding_pilot_stats(&p);
 for(i=0;i<16;++i){LONG64 old=raw_get(),next=old;unsigned phase=!raw.initialized?0:raw.ended?(raw.reason==35?6:7):raw.armed&&p.published?4:raw.bound?3:1;
  next=dg_with(next,EIF_DIAG_SH_PHASE,4,phase);next=dg_with(next,EIF_DIAG_SH_WINDOWS,2,raw.armed?1:0);next=dg_with(next,EIF_DIAG_SH_EXPORTS,2,raw.exports);next=dg_with(next,EIF_DIAG_SH_TERMINAL,6,raw.reason);
  if(InterlockedCompareExchange64(&raw.diag,next,old)==old)break;}
}
static unsigned raw_refuse(unsigned reason){unsigned i;for(i=0;i<8;++i){LONG64 old=raw_get(),next=dg_with(dg_with(old,EIF_DIAG_SH_LAST_RESULT,2,2),EIF_DIAG_SH_LAST_REASON,6,reason);if(InterlockedCompareExchange64(&raw.diag,next,old)==old)break;}return 0;}
static void raw_end(unsigned reason){InterlockedExchange(&raw.ended,1);raw.reason=reason;radial_native_provider_withdraw();raw_publish();}
static uint32_t raw_request(uint32_t command,uint32_t pid,uint64_t birth){unsigned i;
 if(!s.diag_ready||!raw.initialized||!dg_budget(&raw.requests,64))return 0;
 if(command<1||command>4)return raw_refuse(EIF_DIAG_REASON_BAD_COMMAND);
 if(!dg_identity(pid,birth))return raw_refuse(EIF_DIAG_REASON_BAD_IDENTITY);
 for(i=0;i<8;++i){LONG64 old=raw_get(),next;unsigned n=dg_field(old,EIF_DIAG_SH_TICKETS_ISSUED,7);
  if(raw.ended)return raw_refuse(EIF_DIAG_REASON_TERMINAL);
  if(dg_field(old,EIF_DIAG_SH_PENDING_CMD,3))return raw_refuse(EIF_DIAG_REASON_BUSY);
  if(n>=64)return raw_refuse(EIF_DIAG_REASON_TICKETS_EXHAUSTED);
  next=dg_with(dg_with(old,EIF_DIAG_SH_PENDING_CMD,3,command),EIF_DIAG_SH_TICKETS_ISSUED,7,n+1);
  if(InterlockedCompareExchange64(&raw.diag,next,old)==old)return n+1;
 }return raw_refuse(EIF_DIAG_REASON_BUSY);
}
static uint64_t raw_status(uint32_t pid,uint64_t birth){if(!dg_budget(&raw.statuses,4096)||!dg_identity(pid,birth))return 0;return s.diag_ready?((uint64_t)raw_get()|1u):1u;}
static void raw_complete(unsigned result,unsigned reason){unsigned i;for(i=0;i<16;++i){LONG64 old=raw_get(),next=dg_complete(old,result,reason);if(InterlockedCompareExchange64(&raw.diag,next,old)==old)break;}raw_publish();}
static int raw_derive(const Control* c,RawBinding* b){unsigned i;uint64_t halves[2]={0,0};
 for(i=0;i<32;++i){unsigned char ch=(unsigned char)c->run[i];unsigned v;if(ch>='0'&&ch<='9')v=ch-'0';else if(ch>='a'&&ch<='f')v=ch-'a'+10;else return 0;halves[i/16]=(halves[i/16]<<4)|v;}
 if(c->run[32]||!halves[0]||!halves[1])return 0;
 memset(b,0,sizeof *b);b->control=*c;b->epoch=halves[0];b->setup_nonce=halves[1];b->protocol_nonce=halves[1]^0x8000000000000000ull;
 return b->protocol_nonce&&b->protocol_nonce!=b->setup_nonce;
}
static int raw_control_matches(void){Control c;DWORD pid;uint64_t birth;unsigned why=0;
 if(!control_check(&c,&why,&pid,&birth))return 0;
 return c.pid==raw.binding.control.pid&&c.birth==raw.binding.control.birth&&!strcmp(c.run,raw.binding.control.run)&&!strcmp(c.operator_name,raw.binding.control.operator_name);
}
static void put_u32(unsigned char* p,unsigned x){unsigned j;for(j=0;j<4;++j)p[j]=(unsigned char)(x>>(j*8));}
static void put_u64(unsigned char* p,uint64_t x){unsigned j;for(j=0;j<8;++j)p[j]=(unsigned char)(x>>(j*8));}
/* Fixed little-endian header256 plus <=6144 payload. No structure padding leaks. */
static int raw_finish(void){size_t used=0;unsigned rows=0,meta_rows=0,j;char path[MAX_PATH];HANDLE file;int ok,closed;
 if(!raw.armed||raw.exports||raw.write_attempted)return 9;
 raw.finish_pending=1;radial_lifecycle_component_disable();
 if(!raw_control_matches()||raw.ended||!radial_native_provider_check_identity()){raw_end(39);return 3;}
 if(radial_lifecycle_component_copy_capture(raw.output+256,6144,&used,&rows,&meta_rows)!=RLC_DISABLED)return 4;
 if(raw.ended)return 14;
 if(rows>64||meta_rows||used!=(size_t)rows*96||used>6144){raw_end(40);return 13;}
 for(j=0;j<rows;++j){unsigned char* p=raw.output+256+j*96;if(p[92]||p[93]||p[94]||p[95]){raw_end(40);return 13;}}
 memset(raw.output,0,256);memcpy(raw.output,"HD2RFP01",8);memcpy(raw.output+8,"RAW_UNQUALIFIED_V1",18);
 put_u32(raw.output+40,1);put_u32(raw.output+44,256);put_u32(raw.output+48,96);put_u32(raw.output+52,rows);put_u32(raw.output+56,0);put_u32(raw.output+60,(unsigned)used);
 put_u64(raw.output+64,raw.binding.epoch);put_u64(raw.output+72,raw.binding.setup_nonce);put_u64(raw.output+80,raw.binding.protocol_nonce);put_u32(raw.output+88,raw.binding.control.pid);put_u64(raw.output+96,raw.binding.control.birth);put_u32(raw.output+104,1);
 memcpy(raw.output+112,raw.binding.control.run,32);memcpy(raw.output+144,raw.binding.control.operator_name,32);
 raw.write_attempted=1;
 if(snprintf(path,sizeof path,"%s\\radial-raw-%.32s.bin",s.folder,raw.binding.control.run)<0){raw_end(38);return 13;}
 file=host.create(path);if(file==INVALID_HANDLE_VALUE){raw_end(38);return 13;}
 ok=host.write(file,raw.output,(DWORD)(256+used));closed=host.close(file);
 if(!ok||!closed||raw.ended){raw_end(38);return 13;}
 raw.exports=1;raw_end(37);return 0;
}
static void raw_execute(void){LONG64 old;unsigned cmd,result=2,reason=9,i;int took=0;
 for(i=0;i<16;++i){LONG64 next;old=raw_get();cmd=dg_field(old,EIF_DIAG_SH_PENDING_CMD,3);if(!cmd||dg_field(old,EIF_DIAG_SH_EXECUTING,1))return;next=dg_with(old,EIF_DIAG_SH_EXECUTING,1,1);if(InterlockedCompareExchange64(&raw.diag,next,old)==old){took=1;break;}}
 if(!took)return;++raw.commands;
 if(raw.ended){raw_complete(2,6);return;}
 if(cmd==4){raw_end(35);reason=0;result=1;}
 else if(!s.loaded)reason=10;
 else if(cmd==1){Control c;RawBinding b;DWORD pid;uint64_t birth;unsigned why=0;RnpStats p;
  if(raw.attempted||raw.bound)reason=9;
  else if(!control_check(&c,&why,&pid,&birth))reason=16+(why<16?why:0);
  else if(raw.ended){reason=14;}
  else if(!raw_derive(&c,&b))reason=12;
  else{raw.binding=b;raw.bound=1;raw.attempted=1;
   if(radial_native_provider_tick(b.epoch,raw.ticks)!=RNP_DISABLED){raw_end(39);reason=11;}
   else{int r;if(raw.ended){reason=14;raw_complete(2,reason);return;}r=radial_native_provider_prepare(b.epoch,b.setup_nonce);radial_native_provider_stats(&p);
    if(raw.ended||r!=RNP_HELD_PHASE||!p.ready||p.installed_mask!=15){raw_end(41);reason=11;}
    else{reason=0;result=1;}}}
 }else if(cmd==2){
  if(!raw.bound||!raw.attempted||raw.armed)reason=9;
  else if(!raw_control_matches()||!radial_native_provider_check_identity()){raw_end(39);reason=3;}
  else if(raw.ended||radial_native_provider_arm_metadata(raw.binding.epoch,raw.binding.protocol_nonce)!=RFP_OK){raw_end(42);reason=12;}
  else{raw.armed=1;raw.quiet=0;if(raw.ended){radial_lifecycle_component_disable();reason=14;}else{result=1;reason=0;}}
 }else if(cmd==3){reason=(unsigned)raw_finish();if(!reason)result=1;}
 raw_complete(result,reason);
}
static void raw_event(HfEvent ev){if(ev==HF_EVENT_GAME_LOADED)return;if(!raw.initialized)return;raw_end(36);if(dg_field(raw_get(),EIF_DIAG_SH_PENDING_CMD,3)&&!dg_field(raw_get(),EIF_DIAG_SH_EXECUTING,1))raw_complete(2,14);}
static void raw_tick(void){DWORD tid;RfpStats p;
 if(!raw.initialized||raw.ended||(!dg_field(raw_get(),EIF_DIAG_SH_PENDING_CMD,3)&&(!raw.armed||raw.quiet)))return;
 if(InterlockedCompareExchange(&raw.access,1,0))return;
 __try{__try{
  tid=host.thread();if(!raw.owner)raw.owner=tid;if(tid!=raw.owner){raw_end(43);if(dg_field(raw_get(),EIF_DIAG_SH_PENDING_CMD,3))raw_complete(2,3);__leave;}
  ++raw.ticks;
  if(raw.bound){radial_native_provider_tick(raw.binding.epoch,raw.ticks);radial_forwarding_pilot_stats(&p);if(raw.armed&&!p.published){raw.quiet=1;if(!raw.reason&&!raw.finish_pending)raw.reason=p.unresolved?45:28;}}
  raw_execute();raw_publish();
 }__except(EXCEPTION_EXECUTE_HANDLER){raw_end(44);if(dg_field(raw_get(),EIF_DIAG_SH_PENDING_CMD,3))raw_complete(2,13);}}
 __finally{InterlockedExchange(&raw.access,0);}
}
static int raw_init(const HfApi* a,HfMod* m){int r=radial_lifecycle_native_component_init(a,m);if(r!=RNP_DISABLED)return 0;InterlockedExchange(&raw.initialized,1);raw_publish();return 1;}

