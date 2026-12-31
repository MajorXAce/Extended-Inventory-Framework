#ifndef EIF_UNIT_PACKET_OWNER_INC
#define EIF_UNIT_PACKET_OWNER_INC
/* R150's injectable cand_now_fn exists only in the owning HOST fixture.
 * Production uses that owner's existing CAND_NOW macro; no new OS/provider route. */
#ifndef USS_INVENTORY_CANDIDATE_TEST
static uint64_t unit_production_now(void){return CAND_NOW();}
static uint64_t (*unit_owner_now)(void)=unit_production_now;
#define cand_now_fn unit_owner_now
#endif
#include "unit_target_owner.inc"
#ifndef USS_INVENTORY_CANDIDATE_TEST
#undef cand_now_fn
#endif
#include "unit_packet_api.h"
static UtRequest unit_requests; /* resident for entire loaded lifetime: no reset/rearm */
static UtSource unit_bound;static HfApi unit_bound_api;
unsigned eif_unit_target_packet(unsigned ticket,const char* run,UtPacket* out){unsigned ok=0;
#ifdef EIF_UNIT_TARGET_MAILBOX
 UtSource first;HfApi api={0};
 if(!out||!ro_owner_thread()||unit_requests.busy)return 0;
 if(!ut_owner_source(&first)||!uss_sdk_compatible(first.api))return 0;
 api.version=first.api->version;api.size=first.api->size;api.read=first.api->read;api.module_base=first.api->module_base;api.session=first.api->session;api.game_state=first.api->game_state;api.build_id=first.api->build_id;
 unit_requests.enabled=1; /* only explicit command7 dispatch reaches this entry */
 __try{__try{ok=(unsigned)ut_owner_frame(&unit_requests,ticket,run,out);
  if(ok&&ut_owner_valid(&first)&&ut_api_equal(first.api,&api)){unit_bound=first;unit_bound_api=api;}else ok=0;}
 __except(EXCEPTION_EXECUTE_HANDLER){ok=0;}}
 __finally{unit_requests.busy=0;}
#else
 (void)ticket;(void)run;(void)out;
#endif
 return ok;
}
unsigned eif_unit_target_current(const UtPacket* p){
 return p&&unit_bound.valid&&ut_owner_valid(&unit_bound)&&ut_api_equal(unit_bound.api,&unit_bound_api)&&unit_bound.epoch==p->epoch&&unit_bound.owner_thread==p->owner_thread&&unit_bound.game==p->game&&unit_bound.game_size==p->game_size&&unit_bound.exe==p->exe&&unit_bound.exe_size==p->exe_size;
}
#endif
