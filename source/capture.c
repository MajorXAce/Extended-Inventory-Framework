/* Private finite entry observer. No actor/weapon dereference or native action. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <intrin.h>
#include "hellforge_mod.h"
#include "capture_pins.h"
#include "eif_diagnostic.h"
#include "radial_native_provider.h"
#include "radial_forwarding_pilot.h"
#include "consumer_snapshot.h"
#include "unit_packet_api.h"
typedef struct Frame {unsigned char shadow[32];uint64_t gpr[15];unsigned char pad[104],fx[512],extended[3264];uint64_t flags;} Frame;
_Static_assert(offsetof(Frame,flags)==0xfc0,"bridge layout");
typedef struct Row {uint64_t seq,rcx,rdx,r8,caller,thread,frame,ms,r9,tag,epoch,reserved;} Row;
_Static_assert(sizeof(Row)==96,"raw record");
typedef struct Header {uint64_t words[24];char run[32],operator_name[32];unsigned char raw_pre[2][32],raw_post[2][32];} Header;
_Static_assert(sizeof(Header)==384,"context outside rows");
typedef struct Block {Header header;Row rows[2048];} Block;
/* Init config: the enable switch only. Run identity is never read at init (a future PID cannot be known before launch). */
typedef struct Config {unsigned enabled;char run[33],operator_name[32];} Config;
/* Raw control text as read from the control file. Buffers are larger than the accepted maximum on purpose, so an
   over-long value is seen as over-long instead of being silently truncated to a valid-looking one. */
typedef struct ControlText {char pid[16],birth[24],run[64],operator_name[64];} ControlText;
typedef struct Control {DWORD pid;uint64_t birth;char run[33],operator_name[32];} Control;
typedef struct Host {
 uint64_t (*clock)(void);DWORD (*thread)(void);int (*process)(DWORD*,uint64_t*);
 int (*query)(uintptr_t,MEMORY_BASIC_INFORMATION*);int (*config)(const char*,Config*);
 int (*key)(void);int (*focus)(void);
 HANDLE (*create)(const char*);int (*write)(HANDLE,const void*,DWORD);int (*close)(HANDLE);
 int (*control)(const char*,ControlText*);int (*run_unused)(const char*,const char*);
} Host;
static uint64_t win_clock(void){return GetTickCount64();}
static DWORD win_thread(void){return GetCurrentThreadId();}
static int win_process(DWORD* pid,uint64_t* born){FILETIME a,b,c,d;*pid=GetCurrentProcessId();if(!GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d))return 0;*born=((uint64_t)a.dwHighDateTime<<32)|a.dwLowDateTime;return 1;}
static int win_query(uintptr_t p,MEMORY_BASIC_INFORMATION* out){return VirtualQuery((void*)p,out,sizeof *out)==sizeof *out;}
static int win_config(const char* folder,Config* c){char path[MAX_PATH];if(snprintf(path,sizeof path,"%s\\drop-capture.ini",folder)<0)return 0;
 c->enabled=GetPrivateProfileIntA("capture","enabled",0,path);return 1;}
/* One control read: four profile-string queries on drop-control.ini. Called only from an explicit F11 edge. The control file
   is expected to be published atomically (write a temporary file in the same folder, then replace). */
static int win_control(const char* folder,ControlText* c){char path[MAX_PATH];if(snprintf(path,sizeof path,"%s\\drop-control.ini",folder)<0)return 0;
 GetPrivateProfileStringA("control","pid","",c->pid,sizeof c->pid,path);GetPrivateProfileStringA("control","birth","",c->birth,sizeof c->birth,path);
 GetPrivateProfileStringA("control","run_id","",c->run,sizeof c->run,path);GetPrivateProfileStringA("control","operator","",c->operator_name,sizeof c->operator_name,path);return 1;}
/* A run ID is unused only when none of its three possible output files exists (file-not-found, not path-not-found). */
static int win_run_unused(const char* folder,const char* run){unsigned w;for(w=1;w<=3;++w){char path[MAX_PATH];
 if(snprintf(path,sizeof path,"%s\\drop-%.32s-%u.bin",folder,run,w)<0)return 0;
 if(GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES||GetLastError()!=ERROR_FILE_NOT_FOUND)return 0;}return 1;}
static int win_key(void){return (GetAsyncKeyState(VK_F11)&0x8000)!=0;}
static int win_focus(void){DWORD pid=0;HWND h=GetForegroundWindow();GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId();}
static HANDLE win_create(const char* p){return CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);}
static int win_write(HANDLE h,const void* p,DWORD n){DWORD done=0;return WriteFile(h,p,n,&done,NULL)&&done==n;}
static int win_close(HANDLE h){return CloseHandle(h)!=0;}
static Host host={win_clock,win_thread,win_process,win_query,win_config,win_key,win_focus,win_create,win_write,win_close,win_control,win_run_unused};
/* 167: current-run permission record. Zero-initialized, so every process starts ABSENT; this unit is its only granting writer. Same clock as the component. */
#define ERP_INTERNAL_GRANT
#define ERP_CLOCK() ((uint64_t)host.clock())
#include "removal_permission.h"
ErpPermit eif_removal_permit;
__declspec(align(8)) void* drop_original_1;__declspec(align(8)) void* drop_original_2;
uint64_t drop_xstate_mask;
extern void drop_bridge_1(void),drop_bridge_2(void);
static const uintptr_t targets[2]={0xa95f30,0x9af090};
typedef struct State {
 const HfApi* api;HfMod* mod;Config config;char folder[192];DWORD pid,bound_thread;uint64_t born,base,size,ready_ms,wait_ms,start_ms,last_ms,deadline,first_ms;
 volatile LONG access,published,ended,loaded,contended,foreign_calls;volatile LONG64 epoch;
 unsigned initialized,ready,window,records,attempts,exports,poisoned,pending,updates,start_update,first_update,key_seen,key_old,hook_calls;
 unsigned setup_reads,setup_bytes,native_reads,native_bytes,pages,metadata,config_calls,process_calls,module_calls,build_calls,registrations,input_calls,focus_calls,log_calls,log_bytes,create_calls,write_calls,close_calls,export_bytes,native_meta;
 unsigned reason,xstate_bytes,normal_changed,raw_changed,chain_observed;
 UtPacket unit_packet;unsigned unit_valid,unit_rows,unit_bytes;char unit_run[33];
 unsigned waiting,bound,bind_attempts,bind_refusals,bind_reason,control_calls,bind_process_calls,run_checks,permit_attempts;
 volatile LONG64 diag;volatile LONG request_calls,status_calls,diag_ready;unsigned commands_run;char consumer_run[33];unsigned char raw_pre[2][32],raw_post[2][32];
 Row rows[3][2048];Block output;
} State;
/* Operator windows. Each is a ten-minute finite preparation/protocol limit at the 60 Hz tick the earlier limits assumed; the
   5-second / 300-tick per-action sampling window is unchanged. Metadata pool covers 72000 ticks at <=3 reservations plus
   <=36000 focus edges plus the native sample bound, with headroom. */
enum {PERMIT_MS=600000,PERMIT_ATTEMPTS=4,WAIT_MS=600000,WAIT_TICKS=36000,PROTOCOL_MS=600000,PROTOCOL_TICKS=36000,META_POOL=300000,BIND_ATTEMPTS=8,LOG_REQUESTS=32,LOG_BYTES=8192};
static State s;
static volatile LONG finish_requests;
static void sat(volatile LONG* v){LONG n=InterlockedCompareExchange(v,0,0);if(n<MAXLONG)InterlockedCompareExchange(v,n+1,n);}
static int enter(void){
#ifndef OMIT_SERIAL
 if(InterlockedCompareExchange(&s.access,1,0)==0)return 1;sat(&s.contended);return 0;
#else
 InterlockedExchange(&s.access,1);return 1;
#endif
}
static void leave(void){InterlockedExchange(&s.access,0);}
/* ---- Scalar diagnostic mailbox and status. One 64-bit atomic word is both: the pending command (one outstanding request,
   BUSY otherwise) and the status published for the exports. Any thread may enqueue; only the SDK callback executes. ---- */
static LONG64 dg_get(void){return InterlockedCompareExchange64(&s.diag,0,0);}
static unsigned dg_field(LONG64 w,unsigned shift,unsigned bits){return EIF_DIAG_FIELD((uint64_t)w,shift,bits);}
static LONG64 dg_with(LONG64 w,unsigned shift,unsigned bits,unsigned value){LONG64 mask=(LONG64)(((1ull<<bits)-1ull)<<shift);return (w&~mask)|(((LONG64)value<<shift)&mask);}
static unsigned dg_phase(void){if(!s.diag_ready)return EIF_DIAG_PHASE_OFF;
 if(s.ended)return s.reason==35?EIF_DIAG_PHASE_STOPPED:EIF_DIAG_PHASE_ENDED;
 if(s.ready)return s.published?EIF_DIAG_PHASE_ARMED:EIF_DIAG_PHASE_READY;
 return s.waiting?EIF_DIAG_PHASE_WAITING_BIND:EIF_DIAG_PHASE_IDLE;}
/* Recompute the owner-derived fields (phase, windows, exports, terminal reason). Never touches the mailbox fields. */
static LONG64 dg_refresh(LONG64 w){w=dg_with(w,EIF_DIAG_SH_PHASE,4,dg_phase());w=dg_with(w,EIF_DIAG_SH_WINDOWS,2,s.window>3?3:s.window);
 w=dg_with(w,EIF_DIAG_SH_EXPORTS,2,s.exports>3?3:s.exports);w=dg_with(w,EIF_DIAG_SH_PERMIT,3,erp_state());return dg_with(w,EIF_DIAG_SH_TERMINAL,6,s.ended&&s.reason<64?s.reason:0);}
static LONG64 dg_complete(LONG64 w,unsigned result,unsigned reason){w=dg_with(w,EIF_DIAG_SH_TICKET_DONE,7,dg_field(w,EIF_DIAG_SH_TICKETS_ISSUED,7));
 w=dg_with(w,EIF_DIAG_SH_LAST_RESULT,2,result);w=dg_with(w,EIF_DIAG_SH_LAST_REASON,6,reason);w=dg_with(w,EIF_DIAG_SH_PENDING_CMD,3,0);return dg_with(w,EIF_DIAG_SH_EXECUTING,1,0);}
/* Bounded lock-free update: at most 16 attempts, then the snapshot is simply left stale for the next publication. */
static void dg_publish(void){unsigned i;for(i=0;i<16;++i){LONG64 old=dg_get(),next=dg_refresh(old);if(next==old||InterlockedCompareExchange64(&s.diag,next,old)==old)return;}}
/* A terminal event completes a queued-but-not-executing request as refused; an executing one is completed by its executor. */
static void dg_on_terminal(unsigned reason){unsigned i;for(i=0;i<16;++i){LONG64 old=dg_get(),next=dg_refresh(old);
 if(dg_field(old,EIF_DIAG_SH_PENDING_CMD,3)&&!dg_field(old,EIF_DIAG_SH_EXECUTING,1))next=dg_complete(next,EIF_DIAG_RESULT_REFUSED,reason);
 if(next==old||InterlockedCompareExchange64(&s.diag,next,old)==old)return;}}
static void terminal(unsigned why){erp_revoke();InterlockedExchange(&s.published,0);InterlockedExchange(&s.ended,1);InterlockedIncrement64(&s.epoch);s.reason=why;dg_on_terminal(why==35?EIF_DIAG_REASON_NONE:EIF_DIAG_REASON_TERMINAL);}
static int meta(unsigned n){if(n>META_POOL-s.metadata){terminal(20);return 0;}s.metadata+=n;return 1;}
static void note(const char* word){if(s.log_calls>=LOG_REQUESTS||strlen(word)>LOG_BYTES-s.log_bytes)return;++s.log_calls;s.log_bytes+=(unsigned)strlen(word);s.api->log(s.mod,"%s",word);}
/* At most two VirtualQuery requests per span/pass. No pointer is followed by this checker. */
static int pages(uintptr_t at,size_t n,int code){unsigned i;uintptr_t end;
 if(!n||at>UINTPTR_MAX-n)return 0;end=at+n;
 for(i=0;i<2&&at<end;++i){MEMORY_BASIC_INFORMATION p={0};uintptr_t stop;unsigned protection;
  if(s.pages==24656)return 0;++s.pages;if(!host.query(at,&p)||p.State!=MEM_COMMIT)return 0;
  protection=p.Protect&0xff;if((p.Protect&PAGE_GUARD)||protection==PAGE_NOACCESS||!protection)return 0;
  if(code&&(uintptr_t)p.AllocationBase!=s.base)return 0;
  if((uintptr_t)p.BaseAddress>at||p.RegionSize>UINTPTR_MAX-(uintptr_t)p.BaseAddress)return 0;
  stop=(uintptr_t)p.BaseAddress+p.RegionSize;if(stop<=at)return 0;at=stop<end?stop:end;
 }return at==end;
}
static int read_span(uintptr_t at,void* out,size_t n,int normalized,int setup){int result;
 if(setup){if(s.setup_reads==20||n>904-s.setup_bytes)return 0;++s.setup_reads;s.setup_bytes+=(unsigned)n;}
 else {if(s.native_reads==6144||n>49152-s.native_bytes)return 0;++s.native_reads;s.native_bytes+=(unsigned)n;}
 if(!pages(at,n,setup&&at>=s.base&&at-s.base<s.size))return 0;
 result=normalized?s.api->read_code(at,out,n):s.api->read(at,out,n);
 return result==0&&pages(at,n,setup&&at>=s.base&&at-s.base<s.size);
}
static int xstate(void){int cp[4];uint64_t mask;drop_xstate_mask=0;s.xstate_bytes=512;__cpuidex(cp,1,0);
 if(!(cp[2]&(1<<26))||!(cp[2]&(1<<27)))return 1;
 mask=_xgetbv(0);__cpuidex(cp,13,0);if((mask!=3&&mask!=7)||cp[1]<512||cp[1]>3072||mask&~((uint64_t)(uint32_t)cp[0]|((uint64_t)(uint32_t)cp[3]<<32)))return 0;
 drop_xstate_mask=mask;s.xstate_bytes=(unsigned)cp[1];return 1;}
static int process_matches(void){DWORD pid;uint64_t born;if(!meta(1)||s.process_calls==4)return 0;++s.process_calls;
 return host.process(&pid,&born)&&pid==s.pid&&born==s.born;}
static int modules(int initial){size_t size=0;uintptr_t base;const char* build;
 if(!meta(2)||s.module_calls==4||s.build_calls==4)return 0;++s.module_calls;base=s.api->module_base("game.dll",&size);++s.build_calls;build=s.api->build_id();
 if(!build||strcmp(build,"25480438")||!base||size!=74727424||base>UINTPTR_MAX-size)return 0;
 if(initial){s.base=base;s.size=size;}return s.base==base&&s.size==size;}
static int raw_shape(const unsigned char* p){return p[0]==0xe9||(p[0]==0xff&&p[1]==0x25);}
static int verify_entries(int before_install){unsigned i;unsigned char normal[32],raw[32];
 for(i=0;i<2;++i){if(!read_span(s.base+targets[i],normal,32,1,1)||memcmp(normal,pins[i],32))return 0;
  if(!read_span(s.base+targets[i],raw,32,0,1))return 0;
  if(before_install){memcpy(s.raw_pre[i],raw,32);if(memcmp(raw,pins[i],32)){if(!raw_shape(raw))return 0;++s.chain_observed;}}
  else if(memcmp(raw,s.raw_post[i],32))return 0;
 }return 1;}
/* Strict control parsing. pid: 1..10 decimal digits, no leading zero, fits 32 bits. birth: exactly 16 lower-case hex digits,
   nonzero (the full process-creation FILETIME). run: exactly 32 lower-case hex digits. operator: 1..31 printable ASCII. */
static int parse_control(const ControlText* t,Control* c){size_t n,i;unsigned long long pid=0;uint64_t birth=0;
 n=strnlen(t->pid,sizeof t->pid);if(n<1||n>10||n==sizeof t->pid||t->pid[0]=='0')return 0;
 for(i=0;i<n;++i){if(t->pid[i]<'0'||t->pid[i]>'9')return 0;pid=pid*10+(unsigned)(t->pid[i]-'0');}if(pid>0xffffffffull)return 0;
 n=strnlen(t->birth,sizeof t->birth);if(n!=16)return 0;
 for(i=0;i<16;++i){char ch=t->birth[i];unsigned v;if(ch>='0'&&ch<='9')v=(unsigned)(ch-'0');else if(ch>='a'&&ch<='f')v=(unsigned)(ch-'a'+10);else return 0;birth=(birth<<4)|v;}if(!birth)return 0;
 n=strnlen(t->run,sizeof t->run);if(n!=32)return 0;for(i=0;i<32;++i)if(!((t->run[i]>='0'&&t->run[i]<='9')||(t->run[i]>='a'&&t->run[i]<='f')))return 0;
 n=strnlen(t->operator_name,sizeof t->operator_name);if(n<1||n>31)return 0;for(i=0;i<n;++i)if((unsigned char)t->operator_name[i]<32||(unsigned char)t->operator_name[i]>126)return 0;
 memset(c,0,sizeof *c);c->pid=(DWORD)pid;c->birth=birth;memcpy(c->run,t->run,32);memcpy(c->operator_name,t->operator_name,n);return 1;}
static int refuse_bind(unsigned why){char text[64];++s.bind_refusals;s.bind_reason=why;
 snprintf(text,sizeof text,"DROP BIND REFUSED reason=%u attempts=%u no_hooks",why,s.bind_attempts);note(text);
 if(s.bind_attempts>=BIND_ATTEMPTS){terminal(34);}return 0;}
/* Called only from a focused F11 edge before the run is bound. One control read per edge, at most BIND_ATTEMPTS per process.
   A refusal leaves the diagnostic waiting (nothing installed) so a fresher control file can be published and F11 pressed again. */
/* The ONE current-process control validation, shared by the recorder bind and the removal permission (167). Output: the validated control and the
   process identity it was matched against; on refusal *why is the bind reason (1 unreadable, 2 malformed, 3 process metadata, 4 PID, 5 birth, 6 run ID used). */
static int control_check(Control* c,unsigned* why,DWORD* pid,uint64_t* born){ControlText text;
 ++s.control_calls;memset(&text,0,sizeof text);if(!host.control(s.folder,&text)){*why=1;return 0;}
 if(!parse_control(&text,c)){*why=2;return 0;}
 ++s.bind_process_calls;if(!host.process(pid,born)){*why=3;return 0;}
#ifndef OMIT_PID_CHECK
 if(*pid!=c->pid){*why=4;return 0;}if(*born!=c->birth){*why=5;return 0;}
#endif
 ++s.run_checks;if(!host.run_unused(s.folder,c->run)){*why=6;return 0;}
 return 1;}
static int bind_control(void){Control c;DWORD pid;uint64_t born;unsigned why=0;
 if(s.bound)return 1;++s.bind_attempts;if(!meta(3))return 0;
 if(!control_check(&c,&why,&pid,&born))return refuse_bind(why);
 s.pid=pid;s.born=born;memcpy(s.config.run,c.run,sizeof c.run);memcpy(s.config.operator_name,c.operator_name,sizeof c.operator_name);s.bound=1;
 note("DROP BOUND current_run_control_validated hooks_next");return 1;}
static int prepare(void){unsigned char dos[64],nt[264];uint32_t pe,stamp,image;unsigned i;
 if(!modules(1)||!xstate())return 0;
 if(!read_span(s.base,dos,64,0,1)||dos[0]!='M'||dos[1]!='Z')return 0;memcpy(&pe,dos+60,4);
 if(pe>4096||pe>s.size-sizeof nt||!read_span(s.base+pe,nt,sizeof nt,0,1)||memcmp(nt,"PE\0\0",4)||nt[4]!=0x64||nt[5]!=0x86||nt[24]!=11||nt[25]!=2)return 0;
 memcpy(&stamp,nt+8,4);memcpy(&image,nt+80,4);if(stamp!=0x6ab3b43f||image!=s.size||!verify_entries(1))return 0;
 for(i=0;i<2;++i){void** slot=i?&drop_original_2:&drop_original_1;void* bridge=i?(void*)drop_bridge_2:(void*)drop_bridge_1;
  if(s.ended)return 0;++s.hook_calls;if(s.api->hook(s.mod,s.base+targets[i],bridge,slot)||!*slot||s.ended)return 0;
  if(!read_span(s.base+targets[i],s.raw_post[i],32,0,1)||(!raw_shape(s.raw_post[i])&&memcmp(s.raw_post[i],pins[i],32)))return 0;
 }if(s.ended)return 0;s.ready=1;if(!meta(1))return 0;s.ready_ms=host.clock();note("DROP READY disabled_until_F11 raw_chain_observed_not_atomic hook_provider_opaque");return 1;}
static void observe(const Frame* f,uintptr_t caller_sp,unsigned tag){uint64_t caller,now;DWORD tid;LONG64 epoch;
 if(!InterlockedCompareExchange(&s.published,0,0)||!enter())return;
 __try{__try{
  if(!s.published||s.ended)__leave;
  if(s.native_meta>18441-2||!meta(2)){terminal(21);__leave;}s.native_meta+=2;tid=host.thread();now=host.clock();
  if(tid!=s.bound_thread)sat(&s.foreign_calls);
  if(now<s.last_ms){terminal(22);__leave;}s.last_ms=now;
  if(now>=s.deadline||s.updates-s.start_update>=300||s.attempts==2048){s.pending=1;InterlockedExchange(&s.published,0);__leave;}
  epoch=InterlockedCompareExchange64(&s.epoch,0,0);++s.attempts;
  if(!read_span(caller_sp,&caller,8,0,0))__leave;
#ifndef OMIT_REVOKE
  if(s.ended||!s.published||epoch!=InterlockedCompareExchange64(&s.epoch,0,0))__leave;
#endif
  s.rows[s.window-1][s.records]=(Row){s.records,f->gpr[1],f->gpr[2],f->gpr[7],caller,tid,s.updates,now,f->gpr[8],tag,(uint64_t)epoch,0};++s.records;
  if(s.attempts==2048){InterlockedExchange(&s.published,0);s.pending=1;}
 }__except(EXCEPTION_EXECUTE_HANDLER){terminal(23);}}__finally{leave();}
}
void drop_observe_1(const Frame* f,uintptr_t sp){observe(f,sp,1);}
void drop_observe_2(const Frame* f,uintptr_t sp){observe(f,sp,2);}
/* Caller already owns exclusive state. Export never touches a BUSY/incomplete capture. */
static int export_rows(void){Header* h=&s.output.header;char path[MAX_PATH];HANDLE file;DWORD bytes;int ok;
 if(s.ended||s.poisoned||s.published||!s.pending||s.exports>=s.window)return 0;
 memset(h,0,sizeof *h);h->words[0]=0x3150414344503248ull;h->words[1]=1;h->words[2]=96;h->words[3]=s.records;h->words[4]=(uint64_t)s.epoch;
 h->words[5]=s.base;h->words[6]=s.size;h->words[7]=0x6ab3b43f;h->words[8]=s.pid;h->words[9]=s.born;h->words[10]=s.start_ms;h->words[11]=s.last_ms;h->words[12]=s.attempts;h->words[13]=s.native_reads;h->words[14]=s.native_bytes;h->words[15]=(targets[0]<<32)|targets[1];h->words[16]=s.window;h->words[17]=s.start_update;h->words[18]=s.updates;h->words[19]=s.chain_observed;
 h->words[20]=(uintptr_t)InterlockedCompareExchangePointer((PVOID volatile*)&drop_original_1,NULL,NULL);h->words[21]=(uintptr_t)InterlockedCompareExchangePointer((PVOID volatile*)&drop_original_2,NULL,NULL);h->words[22]=((uint64_t)s.api->version<<32)|s.api->size;h->words[23]=drop_xstate_mask;
 memcpy(h->raw_pre,s.raw_pre,sizeof h->raw_pre);memcpy(h->raw_post,s.raw_post,sizeof h->raw_post);memcpy(h->run,s.config.run,32);memcpy(h->operator_name,s.config.operator_name,32);memcpy(s.output.rows,s.rows[s.window-1],s.records*sizeof(Row));
 bytes=(DWORD)(sizeof *h+s.records*sizeof(Row));if(bytes>590976-s.export_bytes||s.create_calls==3||s.write_calls==3||s.close_calls==3)return 0;
 if(snprintf(path,sizeof path,"%s\\drop-%.32s-%u.bin",s.folder,s.config.run,s.window)<0)return 0;
 ++s.create_calls;file=host.create(path);if(file==INVALID_HANDLE_VALUE){terminal(24);return 0;}
 ++s.write_calls;s.export_bytes+=bytes;ok=host.write(file,&s.output,bytes);++s.close_calls;if(!host.close(file))ok=0;
 if(!ok||s.ended){terminal(25);return 0;}++s.exports;s.pending=0;note("DROP COMPLETE raw_rows_require_current_context_not_gameplay_acceptance");return 1;
}
/* Single control thread. A BUSY finish revokes and poisons; it never exports partial rows. */
__declspec(dllexport) int drop_capture_finish(void){LONG n=InterlockedCompareExchange(&finish_requests,0,0);if(n>=16||InterlockedCompareExchange(&finish_requests,n+1,n)!=n)return 0;
 if(!s.ready||!s.window||s.exports==s.window||host.thread()!=s.bound_thread)return 0;
 InterlockedExchange(&s.published,0);if(!enter()){InterlockedExchange(&s.ended,1);InterlockedIncrement64(&s.epoch);return 0;}
 __try{int ok;if(s.ended)return 0;s.pending=1;ok=export_rows();dg_publish();return ok;}__finally{leave();}}
static int arm_locked(void);
static int export_rows(void);
static int dg_budget(volatile LONG* counter,LONG cap){unsigned i;for(i=0;i<8;++i){LONG n=InterlockedCompareExchange(counter,0,0);if(n>=cap)return 0;if(InterlockedCompareExchange(counter,n+1,n)==n)return 1;}return 0;}
static int dg_identity(uint32_t pid,uint64_t birth){DWORD now_pid;uint64_t now_birth;return host.process(&now_pid,&now_birth)&&now_pid==pid&&now_birth==birth;}
static uint32_t dg_refuse(unsigned reason){unsigned i;for(i=0;i<8;++i){LONG64 old=dg_get(),next=dg_with(dg_with(old,EIF_DIAG_SH_LAST_RESULT,2,EIF_DIAG_RESULT_REFUSED),EIF_DIAG_SH_LAST_REASON,6,reason);
 if(InterlockedCompareExchange64(&s.diag,next,old)==old)break;}return 0;}
/* Any thread. Validates scalars and this process's identity, then enqueues at most one command; never waits, never touches the SDK,
   the game, hooks, native fields or files. A positive result is a ticket for a queued request, not proof it was applied. */
static uint32_t drop_request(uint32_t module,uint32_t command,uint32_t expected_pid,uint64_t expected_birth){unsigned i;
 if(!InterlockedCompareExchange(&s.diag_ready,0,0)||!dg_budget(&s.request_calls,EIF_DIAG_MAX_REQUEST_CALLS))return 0;
 if(module!=EIF_DIAG_MODULE_DROP)return dg_refuse(EIF_DIAG_REASON_BAD_MODULE);
 if(command<EIF_DIAG_CMD_SETUP||command>EIF_DIAG_CMD_UNIT_TARGETS)return dg_refuse(EIF_DIAG_REASON_BAD_COMMAND);
#ifndef EIF_UNIT_TARGET_MAILBOX
 if(command==EIF_DIAG_CMD_UNIT_TARGETS)return dg_refuse(EIF_DIAG_REASON_BAD_COMMAND);
#endif
#ifndef OMIT_EXPORT_IDENTITY
 if(!dg_identity(expected_pid,expected_birth))return dg_refuse(EIF_DIAG_REASON_BAD_IDENTITY);

#else
 (void)expected_pid;(void)expected_birth;
#endif
 for(i=0;i<8;++i){LONG64 old=dg_get(),next;unsigned issued=dg_field(old,EIF_DIAG_SH_TICKETS_ISSUED,7);
  if(InterlockedCompareExchange(&s.ended,0,0))return dg_refuse(EIF_DIAG_REASON_TERMINAL);
#ifndef OMIT_BUSY
  if(dg_field(old,EIF_DIAG_SH_PENDING_CMD,3))return dg_refuse(EIF_DIAG_REASON_BUSY);
#endif
#ifndef OMIT_TICKET_LIMIT
  if(issued>=EIF_DIAG_MAX_TICKETS)return dg_refuse(EIF_DIAG_REASON_TICKETS_EXHAUSTED);
#endif
  next=dg_with(dg_with(old,EIF_DIAG_SH_PENDING_CMD,3,command),EIF_DIAG_SH_TICKETS_ISSUED,7,issued+1);
  if(InterlockedCompareExchange64(&s.diag,next,old)==old)return issued+1;}
 return dg_refuse(EIF_DIAG_REASON_BUSY);}
/* Any thread. Read-only: returns the atomically published word; no native read, no SDK call. */
static uint64_t drop_status(uint32_t module,uint32_t expected_pid,uint64_t expected_birth){
 if(!dg_budget(&s.status_calls,EIF_DIAG_MAX_STATUS_CALLS)||module!=EIF_DIAG_MODULE_DROP||!dg_identity(expected_pid,expected_birth))return 0;
 return (uint64_t)dg_with(dg_get(),EIF_DIAG_SH_PERMIT,3,erp_state())|EIF_DIAG_ABI_VERSION;}   /* the permit field is read live: a revoke/expiry/consume outside the tick shows at once */
static void begin_waiting(uint64_t now){if(s.waiting)return;s.waiting=1;s.wait_ms=now;s.last_ms=now;note("DROP WAITING_BIND no_hooks_no_capture_until_control");}
/* SDK callback only (owner thread, exclusive state). Executes the one pending command exactly once; there is no replay. */
static int unit_deadline(uint64_t start){uint64_t now=host.clock();return now>=start&&now-start<=5000;}
static int dg_execute(uint64_t now){LONG64 old,next;unsigned cmd,result=EIF_DIAG_RESULT_REFUSED,reason=EIF_DIAG_REASON_NONE,i;int took=0;
 for(i=0;i<16;++i){old=dg_get();cmd=dg_field(old,EIF_DIAG_SH_PENDING_CMD,3);if(!cmd||dg_field(old,EIF_DIAG_SH_EXECUTING,1))return 0;
  next=dg_with(old,EIF_DIAG_SH_EXECUTING,1,1);if(InterlockedCompareExchange64(&s.diag,next,old)==old){took=1;break;}}
 if(!took)return 0;++s.commands_run;
 if(!meta(1)){reason=EIF_DIAG_REASON_TERMINAL;}
 else if(s.ended)reason=EIF_DIAG_REASON_TERMINAL;
 else switch(cmd){
  case EIF_DIAG_CMD_SETUP:
   if(!s.loaded)reason=EIF_DIAG_REASON_NOT_LOADED;
   else if(s.ready||s.bound)reason=EIF_DIAG_REASON_PHASE;
   else{begin_waiting(now);
    if(!bind_control())reason=s.ended?EIF_DIAG_REASON_TERMINAL:EIF_DIAG_REASON_BIND_BASE+(s.bind_reason<16?s.bind_reason:0);
    else if(!prepare()){terminal(27);note("DROP REFUSED setup no_capture partial_hooks_resident");reason=EIF_DIAG_REASON_SETUP_FAILED;}
    else result=EIF_DIAG_RESULT_APPLIED;}
   break;
  case EIF_DIAG_CMD_ARM:
   if(!s.ready||s.published)reason=EIF_DIAG_REASON_PHASE;
   else if(arm_locked())result=EIF_DIAG_RESULT_APPLIED;
   else{terminal(30);note("DROP REFUSED arm identity_or_window");reason=EIF_DIAG_REASON_ARM_REFUSED;}
   break;
  case EIF_DIAG_CMD_FINISH:
   if(!s.ready||(!s.published&&!s.pending))reason=EIF_DIAG_REASON_PHASE;
   else{if(s.published){InterlockedExchange(&s.published,0);s.pending=1;}
    if(export_rows())result=EIF_DIAG_RESULT_APPLIED;else{terminal(29);reason=EIF_DIAG_REASON_FINISH_FAILED;}}
   break;
  case EIF_DIAG_CMD_REMOVAL_PERMIT:{   /* 167: permission only. Never begins the wait, binds the recorder run, installs hooks, arms or reads native memory. */
   Control c;DWORD pid;uint64_t born;unsigned why=0;
   if(!s.loaded)reason=EIF_DIAG_REASON_NOT_LOADED;
   else if(erp_state()!=ERP_ABSENT)reason=EIF_DIAG_REASON_PERMIT_STATE;
   else if(s.permit_attempts>=PERMIT_ATTEMPTS)reason=EIF_DIAG_REASON_PERMIT_ATTEMPTS;
   else{++s.permit_attempts;
    if(!meta(3))reason=EIF_DIAG_REASON_TERMINAL;
    else if(!control_check(&c,&why,&pid,&born))reason=EIF_DIAG_REASON_BIND_BASE+(why<16?why:0);
    else if(!erp_grant(now,PERMIT_MS))reason=EIF_DIAG_REASON_PERMIT_STATE;
    else{note("DROP PERMIT current_run_control_validated removal_experiment_once no_hooks_no_capture");result=EIF_DIAG_RESULT_APPLIED;}}
   break;}
  case EIF_DIAG_CMD_CONSUMER_SNAPSHOT:{
   ControlText text={0};Control control;DWORD pid;uint64_t born;unsigned observation;
   if(!s.loaded){reason=EIF_DIAG_REASON_NOT_LOADED;break;}
   /* Read-only control validation: no unused-run reservation/output file, setup or permission. */
   ++s.control_calls;
   if(!host.control(s.folder,&text)){reason=EIF_DIAG_REASON_BIND_BASE+1;break;}
   if(!parse_control(&text,&control)){reason=EIF_DIAG_REASON_BIND_BASE+2;break;}
   ++s.bind_process_calls;
   if(!host.process(&pid,&born)){reason=EIF_DIAG_REASON_BIND_BASE+3;break;}
   if(pid!=control.pid){reason=EIF_DIAG_REASON_BIND_BASE+4;break;}
   if(born!=control.birth){reason=EIF_DIAG_REASON_BIND_BASE+5;break;}
   if((s.bound&&memcmp(control.run,s.config.run,33))||(s.consumer_run[0]&&memcmp(control.run,s.consumer_run,33))){reason=EIF_DIAG_REASON_BIND_BASE+6;break;}
   memcpy(s.consumer_run,control.run,33);
   observation=eif_consumer_snapshot(dg_field(old,EIF_DIAG_SH_TICKETS_ISSUED,7),control.run);
   reason=observation==ECD_OK?EIF_DIAG_REASON_NONE:observation==ECD_CAPTURE_FAILED?EIF_DIAG_REASON_CONSUMER_CAPTURE:observation==ECD_CHANGED?EIF_DIAG_REASON_CONSUMER_CHANGED:EIF_DIAG_REASON_CONSUMER_OWNER;
   if(observation!=ECD_REFUSED)result=EIF_DIAG_RESULT_APPLIED;
   break;}
  case EIF_DIAG_CMD_UNIT_TARGETS:{
   s.unit_valid=0;
#ifndef EIF_UNIT_TARGET_MAILBOX
   reason=EIF_DIAG_REASON_BAD_COMMAND;break;
#else
   ControlText text={0};Control c;DWORD pid;uint64_t born;char line[512];int n;unsigned ticket=dg_field(old,EIF_DIAG_SH_TICKETS_ISSUED,7);
   const HfApi* log_api=s.api;HfMod* log_mod=s.mod;HfApi emitter={0};emitter.log=log_api->log;
   if(!s.loaded){reason=EIF_DIAG_REASON_NOT_LOADED;break;}
   if(s.waiting||s.ready||s.bound||s.published||s.pending||s.config.enabled){reason=EIF_DIAG_REASON_PHASE;break;}
   /* Separate selection: no consumer capture, permission, recorder bind, hooks or autostart. */
   ++s.control_calls;
   if(!unit_deadline(now)){reason=39;break;}
   if(!host.control(s.folder,&text)){reason=EIF_DIAG_REASON_BIND_BASE+1;break;}
   if(!unit_deadline(now)){reason=39;break;}
   if(!parse_control(&text,&c)){reason=EIF_DIAG_REASON_BIND_BASE+2;break;}
   ++s.bind_process_calls;
   if(!unit_deadline(now)){reason=39;break;}
   if(!host.process(&pid,&born)){reason=EIF_DIAG_REASON_BIND_BASE+3;break;}
   if(!unit_deadline(now)){reason=39;break;}
   if((s.bound&&(pid!=s.pid||born!=s.born))||pid!=c.pid||born!=c.birth){reason=EIF_DIAG_REASON_BAD_IDENTITY;break;}
   if((s.bound&&memcmp(c.run,s.config.run,33))||(s.consumer_run[0]&&memcmp(c.run,s.consumer_run,33))||(s.unit_run[0]&&memcmp(c.run,s.unit_run,33))){reason=EIF_DIAG_REASON_BIND_BASE+6;break;}
   memcpy(s.unit_run,c.run,33);
   if(!unit_deadline(now)){reason=39;break;}
   if(!eif_unit_target_packet(ticket,c.run,&s.unit_packet)){reason=37;break;}
   if(!unit_deadline(now)){reason=39;break;}
   n=snprintf(line,sizeof line,"EIF UNIT schema=1 ticket=%u run=%.32s game=%016llx gs=%016llx exe=%016llx es=%016llx epoch=%016llx root=%016llx table=%016llx t0=%016llx t1=%016llx thread=%u m0=%u m1=%u reads=%u bytes=%u meta=%u END=1",ticket,c.run,
    (unsigned long long)s.unit_packet.game,(unsigned long long)s.unit_packet.game_size,(unsigned long long)s.unit_packet.exe,(unsigned long long)s.unit_packet.exe_size,(unsigned long long)s.unit_packet.epoch,(unsigned long long)s.unit_packet.root,(unsigned long long)s.unit_packet.table,(unsigned long long)s.unit_packet.target[0],(unsigned long long)s.unit_packet.target[1],s.unit_packet.owner_thread,s.unit_packet.module[0],s.unit_packet.module[1],s.unit_packet.reads,s.unit_packet.bytes,s.unit_packet.metadata);
   if(n<0||(size_t)n>=sizeof line||!eif_unit_target_current(&s.unit_packet)||s.ended){reason=38;break;}
   if(!unit_deadline(now)){reason=39;break;}
   /* Deferred SDK log export on owning tick, AFTER reads. A void log return proves emission only. */
   ++s.unit_rows;s.unit_bytes+=(unsigned)n;emitter.log(log_mod,"%s",line);
   if(!unit_deadline(now)){reason=39;break;}
   if(s.api!=log_api||s.mod!=log_mod||log_api->log!=emitter.log||!eif_unit_target_current(&s.unit_packet)||s.ended){reason=38;break;}
   s.unit_valid=1;result=EIF_DIAG_RESULT_APPLIED;reason=EIF_DIAG_REASON_NONE;break;
#endif
  }

  case EIF_DIAG_CMD_STOP:
   terminal(35);note("DROP STOPPED by_request forwarding_retained");result=EIF_DIAG_RESULT_APPLIED;
   break;
  default:reason=EIF_DIAG_REASON_BAD_COMMAND;}
 for(i=0;i<16;++i){old=dg_get();next=dg_refresh(dg_complete(old,result,reason));if(InterlockedCompareExchange64(&s.diag,next,old)==old)break;}
 return 1;}
static int arm_locked(void){uint64_t now;LONG64 generation=InterlockedCompareExchange64(&s.epoch,0,0),published_epoch;
 if(s.ended||!s.ready||s.window==3||s.exports!=s.window||s.pending||s.published||!process_matches()||!modules(0)||!verify_entries(0))return 0;
 if(!meta(1))return 0;now=host.clock();if(now<s.last_ms||now>UINT64_MAX-5000)return 0;
 if(s.ended||generation!=InterlockedCompareExchange64(&s.epoch,0,0))return 0;
 if(!s.window){s.first_ms=now;s.first_update=s.updates;}
 ++s.window;s.records=s.attempts=0;s.start_ms=s.last_ms=now;s.deadline=now+5000;s.start_update=s.updates;published_epoch=InterlockedIncrement64(&s.epoch);InterlockedExchange(&s.published,1);if(s.ended||published_epoch!=InterlockedCompareExchange64(&s.epoch,0,0)){InterlockedExchange(&s.published,0);return 0;}note("DROP ARM F11 current_operator_annotation_only max_attempts2048 ms5000 frames300");return 1;}
#include "raw_radial_control.inc"
uint32_t eif_diagnostic_request(uint32_t module,uint32_t command,uint32_t pid,uint64_t birth){if(module==2)return raw_request(command,pid,birth);return drop_request(module,command,pid,birth);}
uint64_t eif_diagnostic_status(uint32_t module,uint32_t pid,uint64_t birth){if(module==2)return raw_status(pid,birth);return drop_status(module,pid,birth);}
static void event(HfMod* mod,HfEvent ev,void* user){raw_event(ev);(void)mod;(void)user;
 if(ev==HF_EVENT_GAME_LOADED)InterlockedExchange(&s.loaded,1);
 else {erp_revoke();InterlockedExchange(&s.ended,1);InterlockedExchange(&s.published,0);InterlockedIncrement64(&s.epoch);if(!s.reason)s.reason=36;
#ifndef OMIT_EVENT_COMPLETE
dg_on_terminal(EIF_DIAG_REASON_SESSION_END);
#endif
}}
static void drop_tick(HfMod* mod,float delta,void* user){DWORD tid;uint64_t now;int key;(void)mod;(void)delta;(void)user;
 int acted=0;
 /* Idle fast path: one plain flag read and one atomic read, then return. No input poll, clock, thread, SDK, native, file or log query. */
 if(s.ended)return;
#ifndef OMIT_IDLE_FASTPATH
 if(!s.waiting&&!s.config.enabled&&!dg_field(dg_get(),EIF_DIAG_SH_PENDING_CMD,3))return;
#endif
 if(!enter())return;
 __try{__try{
  if(s.ended)__leave;
  if(!s.loaded&&!dg_field(dg_get(),EIF_DIAG_SH_PENDING_CMD,3))__leave;
  if(!meta(2)){terminal(20);__leave;}tid=host.thread();now=host.clock();
  if(s.bound_thread&&tid!=s.bound_thread){terminal(26);__leave;}s.bound_thread=tid;
  if(!s.waiting&&s.config.enabled&&s.loaded)begin_waiting(now);   /* legacy autostart (INI enabled=1); LTM SETUP starts it explicitly */
  if(!s.waiting){if(dg_execute(now)){acted=1;dg_publish();}if(!s.waiting)__leave;}   /* idle: only SETUP can leave this state */
  if(now<s.ready_ms)now=s.ready_ms;if(now<s.last_ms){terminal(22);__leave;}s.last_ms=now;++s.updates;
#ifdef OMIT_WAIT_LIMIT
  if(0){}
#else
  if((!s.window&&(now-s.wait_ms>=WAIT_MS||s.updates>=WAIT_TICKS))||(s.window&&(now-s.first_ms>=PROTOCOL_MS||s.updates-s.first_update>=PROTOCOL_TICKS))){terminal(28);__leave;}
#endif
  if(s.published&&(now>=s.deadline||s.updates-s.start_update>=300)){InterlockedExchange(&s.published,0);s.pending=1;}
  if(s.pending&&!export_rows()){terminal(29);__leave;}
  if(!acted&&dg_execute(now))acted=1;   /* a command and an F11 edge never act in the same tick: the edge is consumed */
  if(s.ended)__leave;
  if(!meta(1)){terminal(20);__leave;}++s.input_calls;key=host.key();
  if(!s.key_seen){s.key_seen=1;s.key_old=(unsigned)key;__leave;}
#ifndef OMIT_EDGE_CONSUME
  if(acted){s.key_old=(unsigned)key;__leave;}
#endif
  if(key&&!s.key_old){if(!meta(1)){terminal(20);__leave;}++s.focus_calls;if(host.focus()){
   if(!s.ready){if(bind_control()&&!prepare()){terminal(27);note("DROP REFUSED setup no_capture partial_hooks_resident");}}
   else if(s.published){InterlockedExchange(&s.published,0);s.pending=1;if(!export_rows())terminal(29);}
   else if(!arm_locked()){terminal(30);note("DROP REFUSED arm identity_or_window");}
  }}s.key_old=(unsigned)key;
 }__except(EXCEPTION_EXECUTE_HANDLER){terminal(31);}}__finally{dg_publish();leave();}
}
static void tick(HfMod* mod,float delta,void* user){raw_tick();drop_tick(mod,delta,user);}
int eif_drop_capture_init(const HfApi* api,HfMod* mod){const char* folder;const char* id;unsigned i;
 if(s.initialized||!api||api->version<16||api->size<offsetof(HfApi,read_code)+sizeof api->read_code||!api->read||!api->read_code||!api->hook||!api->module_base||!api->build_id||!api->mod_folder||!api->mod_id||!api->on||!api->on_game_thread||!api->log)return 1;
 s.initialized=1;s.api=api;s.mod=mod;if(!meta(1))return 1;id=api->mod_id(mod);if(!id||strcmp(id,"majorxace.inventory-observer"))return 1;if(!meta(1))return 1;folder=api->mod_folder(mod);if(!folder||strnlen(folder,181)>180)return 1;for(i=0;folder[i];++i)if((unsigned char)folder[i]>127)return 1;strcpy_s(s.folder,sizeof s.folder,folder);
 ++s.config_calls;if(!host.config(folder,&s.config)||s.config.enabled>1)return 1; if(!raw_init(api,mod))return 1;for(i=0;i<3;++i){HfEvent ev=i==0?HF_EVENT_GAME_LOADED:i==1?HF_EVENT_SESSION_END:HF_EVENT_MODS_CHANGED;++s.registrations;if(api->on(mod,ev,event,NULL)){terminal(32);return 1;}}
 ++s.registrations;if(!api->on_game_thread(mod,tick,NULL)){terminal(33);return 1;}
 InterlockedExchange(&s.diag_ready,1);dg_publish();
 note(s.config.enabled?"DROP IDLE legacy_autostart_enabled control_callbacks_registered no_hooks_until_control":"DROP OFF_IDLE control_callbacks_registered no_hooks_no_capture_no_polling_until_request");return 0;
}
