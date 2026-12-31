#include "ads_arm_diagnostic.h"
#include "ads_point_auxiliary.h"
#include "ads_view_auxiliary.h"
#include "rendered_view_code_qualification.h"
#include "ads_view_expected.h"
/* Private finite observation only; current lookup gameplay remains authoritative. */
#include "ads_correlated_sdk.h"
#include "ads_consumer_code_pin.h"
#include "constructor_observation_unwind_gate.h"
#include "ads_entry_phase_pins.h"
#define APC_DECLARE(prefix) \
 extern void prefix##_observation_bridge(void),prefix##_observe_pre_thunk(void),prefix##_observe_post_thunk(void); \
 void* prefix##_original
APC_DECLARE(ads_ordinary);APC_DECLARE(ads_scoped);APC_DECLARE(ads_dispatcher);APC_DECLARE(ads_consumer);
typedef struct ApcWindow {AdsArmDetail arm;unsigned journal_arm;DcrSdk recorder;ConstructorSdkObservation scope;AdsViewAux view;AdsPointAux point[APA_PHASES];unsigned attempted,drained,done,good,saw_scoped,refused;} ApcWindow;
static struct {
 const HfApi* api;HfApi proxy;HfMod* mod;HfTickCallback base_tick;void* base_user;
 volatile LONG thread,enabled,blocked,init_attempted;unsigned attempted,ready,partial,window,key,setup_logged;
 ApcWindow windows[2];
} apc={.key=1};
static void apc_guard(void){InterlockedExchange(&apc.enabled,0);InterlockedExchange(&apc.blocked,1);}
static int apc_reference_complete(void){return apc.windows[0].done&&apc.windows[0].good&&!apc.windows[0].refused;}
static uint32_t apc_thread(void* unused){(void)unused;return GetCurrentThreadId();}
static uint64_t apc_observe(unsigned kind,unsigned stage,const ConstructorCall* call,const ConstructorContext* frame,uint64_t token)
{
 ApcWindow* window;uint64_t result;
 if((DWORD)InterlockedCompareExchange(&apc.thread,0,0)!=GetCurrentThreadId() ||
    !InterlockedCompareExchange(&apc.enabled,0,0)||hic_pending_holds())return 0;
 window=&apc.windows[apc.window];
 if(InterlockedCompareExchange(&apc.blocked,0,0)){dcr_stop(&window->recorder.journal,DCR_CONTEXT_LOST);return 0;}
 result=dcr_sdk_observe(&window->recorder,kind,stage,call,frame,token,GetTickCount64());
 if(kind==DCR_CONSUMER&&call&&call->caller==window->recorder.journal.io.immediate_caller){
  if(!stage&&result)(void)ads_point_auxiliary_capture(&window->recorder,APA_ENTRY,result,&window->point[APA_ENTRY]);
  else if(stage&&token)(void)ads_point_auxiliary_capture(&window->recorder,APA_RETURN,token,&window->point[APA_RETURN]);
 }
 if(kind==ACT_SCOPED&&!stage&&result){window->saw_scoped=1;(void)ads_view_auxiliary_capture(&window->recorder,result,&window->view);}
 return result;
}
uint64_t ads_ordinary_observe(unsigned stage,const ConstructorCall* call,const ConstructorContext* frame,uint64_t token)
{return apc_observe(DCR_ORDINARY,stage,call,frame,token);}
uint64_t ads_scoped_observe(unsigned stage,const ConstructorCall* call,const ConstructorContext* frame,uint64_t token)
{return apc_observe(DCR_SCOPED,stage,call,frame,token);}
uint64_t ads_dispatcher_observe(unsigned stage,const ConstructorCall* call,const ConstructorContext* frame,uint64_t token)
{return apc_observe(DCR_DISPATCH,stage,call,frame,token);}
uint64_t ads_consumer_observe(unsigned stage,const ConstructorCall* call,const ConstructorContext* frame,uint64_t token)
{return apc_observe(DCR_CONSUMER,stage,call,frame,token);}
static RvqResult apc_view_code_result;
static int apc_view_code_read(void* unused,uint64_t at,void* out,unsigned bytes)
{(void)unused;return apc.api->read_code((uintptr_t)at,out,bytes)==0;}
static int apc_qualify(void)
{
 memset(&apc_view_code_result,0,sizeof apc_view_code_result);
 uintptr_t functions[4][3]={
 {(uintptr_t)ads_ordinary_observation_bridge,(uintptr_t)ads_ordinary_observe_pre_thunk,(uintptr_t)ads_ordinary_observe_post_thunk},
 {(uintptr_t)ads_scoped_observation_bridge,(uintptr_t)ads_scoped_observe_pre_thunk,(uintptr_t)ads_scoped_observe_post_thunk},
 {(uintptr_t)ads_dispatcher_observation_bridge,(uintptr_t)ads_dispatcher_observe_pre_thunk,(uintptr_t)ads_dispatcher_observe_post_thunk},
 {(uintptr_t)ads_consumer_observation_bridge,(uintptr_t)ads_consumer_observe_pre_thunk,(uintptr_t)ads_consumer_observe_post_thunk}};
 HMODULE image=NULL;unsigned i,offset;unsigned char current[64];
 if(!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCSTR)functions[0][0],&image))return 0;
 for(i=0;i<4;++i){
  if(!constructor_unwind_registered((uintptr_t)image,functions[i]) ||
     apc_targets[i].rva>=cand_session.runtime.platform.game_size ||
     apc_targets[i].bytes_count>cand_session.runtime.platform.game_size-apc_targets[i].rva)return 0;
  if(i==3){
   if(!acp_qualify(&cand_active,&cand_active_setup,apc.api,cand_session.runtime.platform.game,apc_targets[i].bytes,apc_targets[i].bytes_count))return 0;
   continue;
  }
  for(offset=0;offset<apc_targets[i].bytes_count;offset+=sizeof current){
   unsigned bytes=apc_targets[i].bytes_count-offset;if(bytes>sizeof current)bytes=sizeof current;
   if(apc.api->read_code(cand_session.runtime.platform.game+apc_targets[i].rva+offset,current,bytes)!=0 ||
      memcmp(current,apc_targets[i].bytes+offset,bytes))return 0;
  }
 }
 {RvqIo io={NULL,apc_view_code_read};return rendered_view_code_qualify(&io,1,cand_session.runtime.platform.exe,cand_session.runtime.platform.exe_size,avp_expected,&apc_view_code_result);}

}
static void apc_install(void)
{
 void (*targets[4])(void)={ads_ordinary_observation_bridge,ads_scoped_observation_bridge,ads_dispatcher_observation_bridge,ads_consumer_observation_bridge};
 void** originals[4]={&ads_ordinary_original,&ads_scoped_original,&ads_dispatcher_original,&ads_consumer_original};unsigned i;
 if(apc.attempted)return;apc.attempted=1;
 if(!apc_qualify())return;
 for(i=0;i<4;++i){
  if(apc.api->hook(apc.mod,cand_session.runtime.platform.game+apc_targets[i].rva,(void*)targets[i],originals[i])!=0 || !*originals[i])return;
  ++apc.partial;
 }
 apc.ready=1;
}
static int apc_selected(ConstructorSdkObservation* observation,uint32_t* selector,uint32_t* member)
{
 ConstructorSdkScope* scope;ConstructorReadIo io;ConstructorReadBudget budget={0};ConstructorScope current={0};
 BoundSnapshot owner={0};EntityInstance registered_member={0};uint64_t manager=0,registry=0,registration=0;uint32_t selected=0,picked=0;
 if(!observation||!selector||!member)return 0;
 scope=&observation->scope;io=(ConstructorReadIo){scope,scope->game,constructor_sdk_read,NULL};budget.io=&io;
 if(!scope->api||!scope->api->session||!scope->mod)return 0;
 scope->api->session(scope->mod,&scope->armed_session);
 if(!constructor_sdk_scope(scope,&budget,&current)||
    !constructor_read(&budget,scope->game+0x3326738,&manager,8)||
    !constructor_read(&budget,scope->exe+0x1b135b8,&registry,8)||
    !bound_snapshot_capture(constructor_budget_read,&budget,current.epoch,registry,manager,current.actor,&owner))return 0;
 selected=binding_u32(owner.row+28);
 if(selected==3){picked=binding_u32(owner.row+8);if(!picked||picked==UINT32_MAX)return 0;}
 else if(selected==EIF163_EXTRA_SELECTOR&&!cand.stopped&&ro_owner_thread()&&CAND_SLOT.phase==EXTRA_BOUND&&CAND_SLOT.active&&!CAND_ENTRY.active&&CAND_SLOT.registration){picked=CAND_SLOT.evidence.member.entity;registration=CAND_SLOT.registration;registered_member=CAND_SLOT.evidence.member;}
 else return 0;
 if(!constructor_sdk_observation_final(scope,&budget,current.epoch,current.thread)||budget.failed)return 0;
 /* Final reads still borrow current consumer state. Do not publish a stale
  * extra selection if those existing guards changed during that callback. */
 if(selected==EIF163_EXTRA_SELECTOR&&(cand.stopped||!ro_owner_thread()||CAND_SLOT.phase!=EXTRA_BOUND||!CAND_SLOT.active||CAND_ENTRY.active||
    CAND_SLOT.registration!=registration||!entity_instance_same_lifetime(&CAND_SLOT.evidence.member,&registered_member)))return 0;
 *selector=selected;*member=picked;return 1;
}

static void apc_control(unsigned foreground,unsigned down,uint64_t now)
{
 uint32_t selector=0,member=0;unsigned index;ApcWindow* window;const uint64_t* witness;
 if(!foreground){apc.key=1;return;}if(!down){apc.key=0;return;}if(apc.key)return;apc.key=1;
 if(!apc.ready||InterlockedCompareExchange(&apc.blocked,0,0)||InterlockedCompareExchange(&apc.enabled,0,0))return;
 if(apc.windows[0].attempted&&apc.windows[1].attempted)return;
 if(cand.stopped||CAND_ENTRY.active||!apc_selected(&apc.windows[apc.window].scope,&selector,&member))return;
 index=selector==3?0:1;window=&apc.windows[index];if(window->attempted || (index&&!apc_reference_complete()))return;
 apc.window=index;window->attempted=1;
 witness=index?&CAND_SLOT.registration:&cand_session.epoch_cell;
 if(ads_constructor_arm_detail(&window->scope,member,UINT64_C(0xfc13460592ca79aa),selector,now,&window->arm)&&
    (window->journal_arm=(unsigned)dcr_sdk_arm(&window->recorder,&window->scope,witness,now))&&
    ads_point_auxiliary_capture(&window->recorder,APA_ARM,0,&window->point[APA_ARM])){
  if(index)nsx_arm(now);
  InterlockedExchange(&apc.enabled,1);cand_log("ADS-CORRELATED ARMED window=%u selector=%u actor=%08x member=%08x game=%llu epoch=%llu duration_ms=3000 constructor_cap=2 consumer_cap=2 dispatcher_cap=1 exact_request=1",index,selector,window->scope.record.expected.actor,member,window->scope.scope.game,window->scope.record.expected.epoch);
 }else{window->refused=1;window->done=1;cand_log("ADS-CORRELATED ARM_REFUSED window=%u one_attempt=1",index);}
 cand_log("ADS-ARM RESULT window=%u scope_stage=%u scope_ok=%u scope_reads=%u scope_bytes=%u scope_failed=%u scope_detail=%u journal_attempted=%u journal_ok=%u journal_reason=%u point_attempted=%u point_reason=%u point_reads=%u point_bytes=%u point_payload_reason=%u",index,window->arm.stage,window->arm.ok,window->arm.calls,window->arm.bytes,window->arm.read_failed,window->arm.detail,window->recorder.journal.attempted,window->journal_arm,window->recorder.journal.reason,window->point[APA_ARM].attempted,window->point[APA_ARM].reason,window->point[APA_ARM].calls,window->point[APA_ARM].bytes,window->point[APA_ARM].payload_result.reason);
 if(window->point[APA_ARM].attempted){AdsPointAux* a=&window->point[APA_ARM];unsigned hi;
  cand_log("ADS-LAYOUT RESULT window=%u payload_reads=%u payload_bytes=%u observed_reads=%u roots=%u last_address=%llu last_bytes=%u last_ok=%u",index,a->payload_result.calls,a->payload_result.bytes,a->layout.calls,a->layout.roots,a->layout.last_address,a->layout.last_bytes,a->layout.last_ok);
  for(hi=0;hi<2;++hi){AplHeader* h=&a->layout.headers[hi];if(h->seen)cand_log("ADS-LAYOUT HEADER window=%u sample=%u seen=%u manager=%llu buckets=%llu capacity=%u count=%u empty=%08x multiplier=%u",index,hi,h->seen,h->manager,h->buckets,h->capacity,h->count,h->empty,h->multiplier);}
 }

}
static void apc_hex(char* text,const unsigned char* bytes,unsigned count)
{static const char alphabet[]="0123456789abcdef";unsigned i;for(i=0;i<count;++i){text[i*2]=alphabet[bytes[i]>>4];text[i*2+1]=alphabet[bytes[i]&15];}text[count*2]=0;}
static void apc_report(void)
{
 ApcWindow* window=&apc.windows[apc.window];DcrJournal* journal=&window->recorder.journal;unsigned i;
 if(!window->attempted||window->done)return;
 (void)dcr_sdk_expire(&window->recorder,GetTickCount64());
 for(;window->drained<journal->count;++window->drained){
  DcrEvent* event=&journal->events[window->drained];if(event->outcome==DCR_PENDING)break;
  cand_log("ADS-CORRELATED EVENT window=%u index=%u kind=%u token=%llu parent=%llu entry_order=%llu return_order=%llu caller=%llu request=%llu scalar=%08x entered=%llu returned=%llu outcome=%u pre_queue=%u/%u post_queue=%u/%u pre_reads=%u/%u post_reads=%u/%u",apc.window,window->drained,event->call.kind,event->token,event->parent,event->entry_order,event->return_order,event->call.caller,event->call.request,event->call.scalar_bits,event->entered,event->returned,event->outcome,event->before.queue.head,event->before.queue.tail,event->after.queue.head,event->after.queue.tail,event->before.calls,event->before.bytes,event->after.calls,event->after.bytes);
  for(i=0;i<2;++i){DcrEdge* edge=i?&event->after:&event->before;char first[129],second[129],orientation[33];
   apc_hex(first,edge->payload.controller_cache,64);apc_hex(second,edge->payload.basis_cache,64);apc_hex(orientation,edge->payload.request_orientation,16);
   cand_log("ADS-CORRELATED PAYLOAD window=%u index=%u stage=%u valid=%u request_valid=%u recipient=%08x first=%s second=%s orientation=%s",apc.window,window->drained,i,edge->payload.valid,edge->payload.has_request,edge->payload.recipient,first,second,orientation);
  }
 }
 if(!journal->armed&&!journal->depth){
  window->good=journal->count==DCR_EVENTS&&journal->anchored&&journal->immediate_done&&!journal->reason;window->good=window->good&&window->view.valid;for(i=0;i<APA_PHASES;++i)if(!window->point[i].valid)window->good=0;
  for(i=0;i<journal->count;++i)if(journal->events[i].outcome!=DCR_RETURNED&&journal->events[i].outcome!=DCR_APPENDED)window->good=0;
  cand_log("ADS-VIEW STATUS window=%u token=%llu valid=%u reason=%u reads=%u bytes=%u stage=%u detail=%u root_changed=%u",apc.window,window->view.token,window->view.valid,window->view.reason,window->view.calls,window->view.bytes,window->view.payload_result.stage,window->view.payload_result.detail,window->view.payload_result.root_changed);
  if(window->view.valid){AdsViewCalibration* v=&window->view.value;char pose[129],row[129];apc_hex(pose,v->rendered.pose,64);apc_hex(row,v->context.row,64);
   cand_log("ADS-VIEW WORLD window=%u world=%llu stamp=%016llx count=%u pose=%s",apc.window,v->rendered.world,v->rendered.stamp,v->rendered.world_count,pose);
   cand_log("ADS-VIEW CONTEXT window=%u context=%llu structure=%llu rows=%llu manager=%llu index=%d count=%u stamp=%016llx nonfinite=%u row=%s",apc.window,v->context.context,v->context.structure,v->context.rows,v->manager,v->context.row_index,v->context.row_count,v->context.stamp_bits,v->context.row_nonfinite_lanes,row);
  }

  for(i=0;i<APA_PHASES;++i){AdsPointAux* a=&window->point[i];unsigned k;
   cand_log("ADS-POINT STATUS window=%u phase=%u attempted=%u valid=%u reason=%u token=%llu reads=%u bytes=%u payload_reason=%u",apc.window,i,a->attempted,a->valid,a->reason,a->token,a->calls,a->bytes,a->payload_result.reason);
   if(a->valid){AdsPointSnapshot* v=&a->value;
    cand_log("ADS-POINT ID window=%u phase=%u actor=%08x member=%08x manager=%llu row=%llu index=%u count=%u request=%u point_equal=%u flags_equal=%u request_equal=%u",apc.window,i,v->actor,v->weapon,v->key.manager,v->key.row,v->key.index,v->key.count,v->has_request,v->point_equal,v->flags_equal,v->request_equal);
    for(k=0;k<2;++k){ApsValue* value=&v->samples[k];char point[25],prefix[33],fields[33];apc_hex(point,value->point,12);apc_hex(prefix,value->request_prefix,16);apc_hex(fields,value->request_fields,16);
     cand_log("ADS-POINT VALUE window=%u phase=%u sample=%u point=%s flags=%016llx nonfinite=%u prefix=%s fields=%s",apc.window,i,k,point,value->flags,value->nonfinite,prefix,fields);
    }
   }
  }
  window->done=1;InterlockedExchange(&apc.enabled,0);
  cand_log("ADS-CORRELATED COMPLETE window=%u records=%u complete=%u reason=%u stopped=%u ignored_consumers=%u exact_request=1",apc.window,journal->count,window->good,journal->reason,window->recorder.stopped,journal->ignored_consumers);
 }
}
static void apc_tick(HfMod* mod,float dt,void* unused)
{
 LONG startup=InterlockedCompareExchange(&cand_startup_state,0,0);(void)unused;
 if(startup==0||startup==3||hic_pending_holds())return;
 if((DWORD)InterlockedCompareExchange(&apc.thread,0,0)==GetCurrentThreadId()&&
    InterlockedCompareExchange(&apc.enabled,0,0)&&apc.api->game_state(mod)!=HF_STATE_MISSION)apc_guard();
 if(apc.base_tick)apc.base_tick(mod,dt,apc.base_user);
 if(!hic_pending_holds())nsx_tick();
 if(hic_pending_holds()||InterlockedCompareExchange(&cand_startup_state,0,0)!=1||!dpr_owner(&cand_session.runtime))return;
 if(cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0))apc_guard();
 if(InterlockedCompareExchange(&apc.blocked,0,0)){
  if((DWORD)InterlockedCompareExchange(&apc.thread,0,0)==GetCurrentThreadId()&&apc.windows[apc.window].attempted){dcr_stop(&apc.windows[apc.window].recorder.journal,DCR_CONTEXT_LOST);apc_report();}
  return;
 }
 if(!apc.attempted){
  if(!cand_hooks_due(mod))return;
  ConstructorSdkScope* scope=&apc.windows[0].scope.scope;
  if(!ael.startup_ok)return;
  scope->api=apc.api;scope->mod=mod;scope->game=cand_session.runtime.platform.game;scope->game_size=cand_session.runtime.platform.game_size;
  scope->exe=cand_session.runtime.platform.exe;scope->exe_size=cand_session.runtime.platform.exe_size;scope->epoch=&cand_session.epoch_cell;
  scope->thread=GetCurrentThreadId();scope->thread_id=apc_thread;apc.windows[1].scope.scope=*scope;
  InterlockedExchange(&apc.thread,(LONG)scope->thread);apc_install();
 }
 if((DWORD)InterlockedCompareExchange(&apc.thread,0,0)!=GetCurrentThreadId())return;
 if(!apc.setup_logged){apc.setup_logged=1;cand_log("ADS-POINT SETUP schema=1 phases=3 reads_max=%u bytes_max=%u arm=0 entry=1 return=2 no_new_hooks=1",APA_READS,APA_BYTES);cand_log("ADS-VIEW SETUP code=%u reads=%u bytes=%u reason=%u window=%u offset=%u auxiliary_reads_max=%u auxiliary_bytes_max=%u",apc_view_code_result.reason==RVQ_OK,apc_view_code_result.calls,apc_view_code_result.bytes,apc_view_code_result.reason,apc_view_code_result.window,apc_view_code_result.offset,AVX_READS,AVX_BYTES);cand_log("ADS-CORRELATED SETUP ready=%u confirmed_chains=%u hooks_session_long=1 key=F9 windows=2 lookup_preserved=1",apc.ready,apc.partial);}
 apc_report();apc_control(CAND_FOREGROUND(),CAND_KEY(VK_F9),GetTickCount64());apc_report();
}
static int apc_on_tick(HfMod* mod,HfTickCallback callback,void* user)
{apc.base_tick=callback;apc.base_user=user;return apc.api->on_game_thread(mod,apc_tick,NULL);}
int eif_framework_init(const HfApi* api,HfMod* mod)
{
 size_t bytes;if(InterlockedCompareExchange(&apc.init_attempted,1,0))return 1;
 if(!uss_sdk_has_read_code(api)||!api->read||!api->hook||!api->on_game_thread||!api->session||!api->module_base||!api->game_state||!api->log)return 1;
#ifdef EIF_163_PAIR_PICKUP
#ifdef EIF_SPLIT_PROVIDER
 if(!split_provider_boot(api,mod)){api->log(mod,"EIF-SPLIT PROVIDER refused: not a boot load of this provider");return 1;}
 api->log(mod,"SLOTS open: waiting for mods to register");
#endif
 if(!eif_pair_supply()){
#ifdef EIF_SPLIT_PROVIDER
  api->log(mod,"EIF-SPLIT PROVIDER refused: profile supply declined");
#endif
  return 1;}
#ifdef EIF_SPLIT_PROVIDER
 api->log(mod,"EIF-SPLIT PROVIDER profile supplied");
#endif
#endif
 apc.api=api;apc.mod=mod;nsx.api=api;nsx.mod=mod;bytes=api->size<sizeof apc.proxy?api->size:sizeof apc.proxy;memcpy(&apc.proxy,api,bytes);apc.proxy.size=(uint32_t)bytes;apc.proxy.on_game_thread=apc_on_tick;
 return apc_lookup_init(&apc.proxy,mod);
}
