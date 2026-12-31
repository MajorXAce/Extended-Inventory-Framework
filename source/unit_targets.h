/* R150 private HOST preparation; no subscriber, native getter or code read. */
#ifndef EIF_UNIT_TARGETS_H
#define EIF_UNIT_TARGETS_H
#include "actor_stock_record.h"
typedef struct UtSource UtSource;
struct UtSource {
 const HfApi* api; HfMod* mod; uintptr_t game,exe; size_t game_size,exe_size;
 const uint64_t* epoch_cell; uint64_t epoch; unsigned owner_thread;
 uint64_t (*now)(void); int (*valid)(const UtSource*);
};
typedef struct UtPacket {
 uint64_t game,game_size,exe,exe_size,epoch,root,table,target[2],ticket;
 uint32_t owner_thread,module[2],reads,bytes,metadata; char run[33];
} UtPacket;
typedef struct UtRequest {
 unsigned enabled,busy,reads,bytes,metadata,clocks; uint64_t last_ticket,start;
 char run[33];
} UtRequest;
static int ut_api_equal(const HfApi* a,const HfApi* b){return a&&b&&a->version==b->version&&a->size==b->size&&a->read==b->read&&a->module_base==b->module_base&&a->session==b->session&&a->game_state==b->game_state&&a->build_id==b->build_id;}
static int ut_gate(UtRequest* r,const UtSource* s,const HfApi* a){uint64_t t;
 if(!s->valid(s)||!ut_api_equal(s->api,a)||*s->epoch_cell!=s->epoch||r->clocks>=33)return 0;
 ++r->clocks;t=s->now();return t>=r->start&&t-r->start<=5000;
}
static int ut_read(UtRequest* r,const UtSource* s,const HfApi* a,uintptr_t at,void* p,unsigned n){int status;
 if(r->reads>=6||r->bytes+n>64||!address_ok(at,n)||!ut_gate(r,s,a))return 0;
 ++r->reads;r->bytes+=n;status=a->read(at,p,n);
 return ut_gate(r,s,a)&&status==0;
}
/* Metadata operation macros bracket each typed SDK call with source/deadline checks. */
#define UT_META(expr) do{if(r->metadata>=10||!ut_gate(r,s,&a))goto done;++r->metadata;expr;if(!ut_gate(r,s,&a))goto done;}while(0)
static int ut_capture(UtRequest* r,const UtSource* s,uint64_t ticket,const char* run,UtPacket* out){
 HfApi a={0};HfSession first={0},last={0};UtPacket p={0};uintptr_t root[2]={0},table[2]={0},targets[2][2]={{0}};
 size_t gs=0,es=0;uintptr_t gb=0,eb=0;const char* build=NULL;uint32_t state=0;unsigned i,j;int ok=0;
 if(!r||!s||!out||!run||!r->enabled||r->busy||!ticket||ticket>64||ticket<=r->last_ticket)return 0;
 for(i=0;i<32;++i)if(!((run[i]>='0'&&run[i]<='9')||(run[i]>='a'&&run[i]<='f')))return 0;
 if(run[32]||(r->run[0]&&memcmp(run,r->run,33))||!s->valid||!s->now||!s->api||!s->mod||!s->owner_thread||!s->epoch_cell||!s->epoch||*s->epoch_cell!=s->epoch||
 !uss_sdk_compatible(s->api)||!s->api->read||!s->api->module_base||!s->api->session||!s->api->game_state||!s->api->build_id||
 !address_ok(s->game,s->game_size)||s->game_size<0x3326310||!address_ok(s->exe,s->exe_size)||
 !(s->game+s->game_size<=s->exe||s->exe+s->exe_size<=s->game)||!s->valid(s))return 0;
 /* Admission consumes even failed requests; no retry, reset or automatic observation. */
 r->busy=1;r->last_ticket=ticket;memcpy(r->run,run,33);r->reads=r->bytes=r->metadata=0;r->clocks=1;r->start=s->now();
 a.version=s->api->version;a.size=s->api->size;a.read=s->api->read;a.module_base=s->api->module_base;a.session=s->api->session;a.game_state=s->api->game_state;a.build_id=s->api->build_id;
 UT_META(build=a.build_id());if(!build||strcmp(build,"25480438"))goto done;
 UT_META(gb=a.module_base("game.dll",&gs));UT_META(eb=a.module_base("helldivers2.exe",&es));
 if(gb!=s->game||gs!=s->game_size||eb!=s->exe||es!=s->exe_size)goto done;
 UT_META(state=a.game_state(s->mod));if(state!=HF_STATE_MISSION)goto done;
 UT_META(a.session(s->mod,&first));if(first.role>HF_SESSION_JOINER||!asr_session_equal(&first,&first))goto done;
 for(i=0;i<2;++i){
  if(!ut_read(r,s,&a,s->game+0x3326308,&root[i],8)||!address_ok(root[i],0x20)||
     !ut_read(r,s,&a,root[i]+0x18,&table[i],8)||!address_ok(table[i],0x6e0)||
     !ut_read(r,s,&a,table[i]+0x6d0,targets[i],16))goto done;
 }
 if(root[0]!=root[1]||table[0]!=table[1]||memcmp(targets[0],targets[1],16))goto done;
 for(j=0;j<2;++j){uintptr_t t=targets[0][j];
  if(t>=s->game&&t-s->game<s->game_size)p.module[j]=1;
  else if(t>=s->exe&&t-s->exe<s->exe_size)p.module[j]=2;else goto done;
 }
 UT_META(a.session(s->mod,&last));if(!asr_session_equal(&first,&last))goto done;
 UT_META(build=a.build_id());if(!build||strcmp(build,"25480438"))goto done;
 UT_META(state=a.game_state(s->mod));if(state!=HF_STATE_MISSION)goto done;
 UT_META(gb=a.module_base("game.dll",&gs));UT_META(eb=a.module_base("helldivers2.exe",&es));
 if(gb!=s->game||gs!=s->game_size||eb!=s->exe||es!=s->exe_size)goto done;
 p.game=s->game;p.game_size=s->game_size;p.exe=s->exe;p.exe_size=s->exe_size;p.epoch=s->epoch;p.owner_thread=s->owner_thread;
 p.root=root[0];p.table=table[0];p.target[0]=targets[0][0];p.target[1]=targets[0][1];p.ticket=ticket;memcpy(p.run,run,33);
 p.reads=r->reads;p.bytes=r->bytes;p.metadata=r->metadata;*out=p;ok=1;
done:r->busy=0;return ok;
}
#undef UT_META
#endif
