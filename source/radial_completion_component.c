#include "radial_forwarding_pilot.h"
#include "radial_completion_contract.h"
RlcOriginal rlc_originals[4];uint64_t rlc_mask;
static const HfApi* sdk;static HfMod* mod;
static volatile LONG initialized,writer,published,callbacks,inflight,unresolved,rows,scopes,metadata_calls,faults,refused;
static volatile LONG64 current_tick;
static uint64_t epoch,nonce,start_ms,start_tick;
static RlcHost host;
_Static_assert(sizeof(RfpRow)==96,"64 raw rows fit the existing 6528-byte export ceiling");
static RfpRow records[64];
typedef struct Scope {uint64_t token;unsigned kind;LONG finished;RfpRow pre;} Scope;
static Scope resident[32];
static unsigned per_kind[4]; /* Eight updates cannot consume other seams. */
#ifdef RLC_OWNED_FIXTURE
static unsigned injected;
void radial_lifecycle_fixture_fault(unsigned n){injected=n;}
void radial_lifecycle_fixture_writer(int n){InterlockedExchange(&writer,n);}
#define FAIL(n) do{if(injected==(n))RaiseException(0xE0421600u+(n),0,0,NULL);}while(0)
#else
#define FAIL(n) ((void)0)
#endif
static int lock(void){return !InterlockedCompareExchange(&writer,1,0);}
static void unlock(void){InterlockedExchange(&writer,0);}
static void stop(void){InterlockedExchange(&published,0);}
static int expired(uint64_t now,uint64_t tick){return now<start_ms||now-start_ms>=120000||tick<start_tick||tick-start_tick>=36000;}
/* UI022: independent pinned raw tuples. No retained child/parent or native field read.
 * Classification uses the unchanged provider and its existing finite64 module-query budget; this component spends at most48.
 * Foreign candidates consume provenance attempts, never a raw row/per-kind scope.
 * Exhaustion is diagnostic incompleteness, not native absence. */
uint64_t rlc_pre(unsigned kind,unsigned char* saved,uintptr_t entry){
 uint64_t token=0;Scope* q=NULL;RloFrame f;int valid=0;
 InterlockedIncrement(&callbacks);
 __try{__try{
  if(kind>=2||!InterlockedCompareExchange(&published,0,0))__leave;
  if(InterlockedIncrement(&metadata_calls)>48){stop();__leave;}
  if(expired(GetTickCount64(),(uint64_t)InterlockedCompareExchange64(&current_tick,0,0))){stop();__leave;}
  /* Kind0 mode0 only. These are adapter-owned saved registers, not object fields. */
  if(kind==0&&(uint32_t)*(uint64_t*)(saved+0x80)!=0)__leave;
  memset(&f,0,sizeof f);
  __try{FAIL(1);valid=host.metadata(host.user,kind,RLO_PRE,entry,&f);}
  __except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);}
  if(!valid||f.caller_rva!=(kind==0?0x12E9FC1u:0x12E9FD0u))__leave;
  if(!lock()){InterlockedIncrement(&refused);__leave;}
  if(!published||scopes>=16){unlock();stop();__leave;}
  if(per_kind[kind]>=8){InterlockedIncrement(&refused);unlock();__leave;}
  ++per_kind[kind];q=&resident[scopes++];q->token=(uint64_t)scopes;q->kind=kind;token=q->token;
  memset(&q->pre,0,sizeof q->pre);q->pre.token=token;q->pre.epoch=epoch;q->pre.nonce=nonce;q->pre.kind=kind;q->pre.phase=RFP_PRE;
  q->pre.rcx=*(uint64_t*)(saved+0x48);q->pre.rdx=*(uint64_t*)(saved+0x50);q->pre.r8=*(uint64_t*)(saved+0x78);q->pre.r9=*(uint64_t*)(saved+0x80);
  q->pre.caller_rva=f.caller_rva;q->pre.provenance=1;
  q->pre.time_ms=GetTickCount64();q->pre.tick=(uint64_t)InterlockedCompareExchange64(&current_tick,0,0);q->pre.thread=GetCurrentThreadId();
  InterlockedIncrement(&inflight);records[rows++]=q->pre;if(scopes==16)stop();unlock();
 }__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);stop();if(token)InterlockedExchange(&unresolved,1);}}
 __finally{InterlockedDecrement(&callbacks);}return token;
}
static void finish(uint64_t token,unsigned kind,unsigned phase){
 Scope* q;RfpRow r;
 if(!token||token>32){InterlockedExchange(&unresolved,1);stop();return;}
 q=&resident[token-1];if(q->token!=token||q->kind!=kind){InterlockedExchange(&unresolved,1);stop();return;}
 if(!lock()){InterlockedExchange(&unresolved,1);stop();return;}
 if(q->finished){InterlockedExchange(&unresolved,1);stop();unlock();return;}
 q->finished=1;r=q->pre;r.phase=phase;r.time_ms=GetTickCount64();r.tick=(uint64_t)InterlockedCompareExchange64(&current_tick,0,0);r.thread=GetCurrentThreadId();
 records[rows++]=r;InterlockedDecrement(&inflight);unlock();
}
void rlc_post(unsigned kind,unsigned char* saved,uint64_t token){
 (void)saved;InterlockedIncrement(&callbacks);
 __try{__try{FAIL(3);finish(token,kind,RFP_RETURN);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);InterlockedExchange(&unresolved,1);stop();}}
 __finally{InterlockedDecrement(&callbacks);}
}
void rlc_unwind_abandon(uint64_t token){
 InterlockedIncrement(&callbacks);
 __try{__try{FAIL(4);if(token&&token<=32)finish(token,resident[token-1].kind,RFP_ABANDON);else{InterlockedExchange(&unresolved,1);stop();}}
 __except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);InterlockedExchange(&unresolved,1);stop();}}
 __finally{InterlockedDecrement(&callbacks);}
}
int radial_forwarding_pilot_arm(const RlcHost* h,uint64_t e,uint64_t n,uint64_t now,uint64_t tick){
 int result=RFP_REFUSED;if(!h||!h->metadata||h->fields.read||!e||!n||!lock())return result;
 if(!nonce&&!callbacks&&!inflight&&!unresolved&&!published){host=*h;epoch=e;nonce=n;start_ms=now;start_tick=tick;InterlockedExchange64(&current_tick,(LONG64)tick);InterlockedExchange(&published,1);result=RFP_OK;}unlock();return result;
}
const char* radial_lifecycle_component_name(void){return "RADIAL-FORWARDING-UNQUALIFIED";}
int radial_lifecycle_component_init(const HfApi* a,HfMod* m){if(InterlockedCompareExchange(&initialized,1,0)||!a||!m||a->version<13||a->size<offsetof(HfApi,read_code)+sizeof a->read_code)return RLC_BAD_INIT;sdk=a;mod=m;return RLC_DISABLED;}
int radial_lifecycle_component_enable(const RloBinding* b){(void)b;return sdk&&mod?RLC_HELD_NATIVE:RLC_BAD_INIT;}
void radial_lifecycle_component_disable(void){stop();}
int radial_lifecycle_component_is_enabled(void){return InterlockedCompareExchange(&published,0,0)!=0;}
void radial_lifecycle_component_tick(uint64_t e,uint64_t now,uint64_t tick){InterlockedExchange64(&current_tick,(LONG64)tick);if(nonce&&(e!=epoch||expired(now,tick)))stop();}
int radial_lifecycle_component_copy_capture(void* out,size_t cap,size_t* used,unsigned* count,unsigned* meta){
 int result=RLC_NOT_DRAINED;if(!out||!used||!count||!meta||!lock())return result;
 if(nonce&&!published&&!callbacks&&!inflight&&!unresolved&&cap>=(size_t)rows*sizeof records[0]){memcpy(out,records,(size_t)rows*sizeof records[0]);*used=(size_t)rows*sizeof records[0];*count=(unsigned)rows;*meta=0; /* Raw row schema has no separate RloMeta payload. */result=RLC_DISABLED;}unlock();return result;
}
void radial_forwarding_pilot_stats(RfpStats* s){if(!s)return;s->published=InterlockedCompareExchange(&published,0,0);s->callbacks=InterlockedCompareExchange(&callbacks,0,0);s->inflight=InterlockedCompareExchange(&inflight,0,0);s->unresolved=InterlockedCompareExchange(&unresolved,0,0);s->rows=InterlockedCompareExchange(&rows,0,0);s->scopes=InterlockedCompareExchange(&scopes,0,0);s->metadata_calls=InterlockedCompareExchange(&metadata_calls,0,0);s->faults=InterlockedCompareExchange(&faults,0,0);s->refused=InterlockedCompareExchange(&refused,0,0);s->nonce=nonce;}
void radial_lifecycle_component_diagnostics(RlcDiagnostics* d){if(!d)return;d->callbacks=InterlockedCompareExchange(&callbacks,0,0);d->unresolved=InterlockedCompareExchange(&unresolved,0,0);d->faults=InterlockedCompareExchange(&faults,0,0);d->metadata_calls=InterlockedCompareExchange(&metadata_calls,0,0);d->last_token=(uint64_t)InterlockedCompareExchange(&scopes,0,0);}


