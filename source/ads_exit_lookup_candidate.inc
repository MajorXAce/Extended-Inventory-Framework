/* Private scoped-exit lookup experiment. Existing pickup/selection remain native.
 * Static storage and a terminal guard; no live unloading or resource reuse. */
#include "ads_exit_patch_provider.h"
#include "ads_exit_replay_runtime.h"
#include "ads_exit_lookup_pins.h"
_Static_assert(IMR_FIRST_EXTRA_SELECTOR==9,"replay selector boundary must match registry");
extern void aem_replay_bridge(void),aem_replay_bridge_end(void);
static struct {
 AepProvider provider;AerRuntime runtime;unsigned startup_ok,logged,bind_attempted,bind_logged;
 const HfApi* api;HfApi proxy;HfTickCallback base_tick;void* base_user;
} ael;
static uint32_t ael_thread(void* unused){(void)unused;return GetCurrentThreadId();}
static unsigned ael_pending_holds(void){return ael.provider.pause.count;}
static void ael_guard(void){aer_guard(&ael.runtime);}
static int ael_startup(void)
{
 uintptr_t game=cand_session.runtime.platform.game;size_t size=cand_session.runtime.platform.game_size;
 if(!ael_ranges_disjoint||!aer_prepare(&ael.runtime,GetCurrentThreadId(),ael_thread,NULL,game+0x12b2935)){hic_guard();return 0;}
 aep_provider_init(&ael.provider,cand_api,cand_mod,game,size,ael_pins,AEL_PIN_COUNT,
  (uintptr_t)aem_replay_bridge,(uintptr_t)aem_replay_bridge_end,aer_dormant,&ael.runtime);
 (void)aep_provider_attempt(&ael.provider,1);
 /* Never log, query SDK or enable after a retained hold/uncertain publication. */
 if(ael_pending_holds()||!aep_provider_clean(&ael.provider)||!aer_seal(&ael.runtime,&ael.provider.transaction)){hic_guard();return 0;}
 ael.startup_ok=1;return 1;
}
/* Owner-side entry for the member-specific withdrawal. Static in this owning unit like nsx_suspend_member: a caller must live here or use a separately reviewed link. */
static unsigned ael_withdraw_member(const AerWithdrawalIdentity* identity)
{return ael.startup_ok?aer_withdraw_member(&ael.runtime,identity):AER_WITHDRAW_REFUSED;}
#if defined(EIF_163_PAIR_PICKUP) && !defined(EIF_SLOT_TABLE_AIM_END)
static int ael_pair_closing_authority(void)
{
 if(pair_identity())return 1;
#ifdef EIF_SPLIT_PROVIDER
 /* A suspended owner can finish the original without turning ordinary
  * unavailability into a terminal reader fault. */
 if(!cand.stopped&&!cand_session.runtime.retired&&!InterlockedCompareExchange(&cand_session.retired,0,0)&&
    !InterlockedCompareExchange(&ael.runtime.enabled,0,0))return 0;
#endif
 /* R572 pair_identity is shared-domain identity only. Individual withdrawals
  * are checked by the selected ADS slot; they cannot mask real owner loss. */
 ael_guard();
 return 0;
}
#endif
#ifdef EIF_TEST_TEMP_AIM_LOOKUP
static uint32_t pair_tmp_aim_member(uint32_t selector, uintptr_t row);
#endif
#ifdef EIF_SLOT_TABLE_AIM_END
static uint32_t stg_aim_end(const AemReplayCapture* capture);
#endif
uint64_t aem_replay_helper(const AemReplayCapture* capture)
{
#ifdef EIF_TEST_TEMP_AIM_LOOKUP
 if(capture&&ael.startup_ok&&capture->caller==ael.runtime.caller&&capture->selector==capture->loaded_selector&&
    !cand.stopped&&!cand_session.runtime.retired&&!InterlockedCompareExchange(&cand_session.retired,0,0)){
  const uint32_t member=pair_tmp_aim_member((uint32_t)capture->selector,(uintptr_t)capture->gpr[1]); /* saved RDX is the native row */
  if(member)return AEM_REPLAY_TAG|member;
 }
#endif
#ifdef EIF_SLOT_TABLE_AIM_END
 const uint32_t member=stg_aim_end(capture);
 return member?AEM_REPLAY_TAG|member:0;
#else /* Remove this legacy lookup arm when the aim-end table switch becomes permanent. */
 if(!InterlockedCompareExchange(&ael.runtime.enabled,0,0)||GetCurrentThreadId()!=ael.runtime.thread)return 0;
 if(cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)){ael_guard();return 0;}
#ifdef EIF_163_PAIR_PICKUP
 /* Unadmitted and nested invocations preserve native fallback. In particular,
  * a stale caller does not withdraw a binding it did not borrow. */
 if(!capture||capture->caller!=ael.runtime.caller||
    capture->selector<IMR_FIRST_EXTRA_SELECTOR||capture->selector>=UINT32_MAX||ael.runtime.busy||!pair_identity())return 0;
#ifdef EIF_SPLIT_PROVIDER
 if(ael.runtime.binding.registry!=cand_registry()||ael.runtime.incarnation!=cand_registry()->incarnation)return 0;
#endif
 /* An in-flight sibling read can defer the registration callback's handoff.
  * Retry only at the actual matching native reader, never on a polling tick. */
 for(unsigned i=0;i<ael.runtime.binding.count&&i<IMR_CAPACITY;++i)
  if(ael.runtime.binding.slots[i].selector==capture->selector&&ael.runtime.withdrawn[i]){
   (void)ael_resume_pair_slot(i);break;
  }
 return aer_resolve_checked(&ael.runtime,capture,ael_pair_closing_authority);
#else
 return aer_resolve(&ael.runtime,capture);
#endif
#endif
}
#ifdef EIF_163_PAIR_PICKUP
/* A later completed pickup adds its slot to the original owner scope. All ADS resolver
 * access is on that owner thread; a reentrant tick cannot append while it reads. */
static int ael_add_pair_members(const InventorySlotHandle* pair,unsigned count,const uint32_t* selectors)
{
 AerRuntime* ads=&ael.runtime;const InventoryMembershipRegistry* registry=ads->binding.registry;
 if(!ads->bound||ads->busy||GetCurrentThreadId()!=ads->thread)return 1;
 if(count!=ads->binding.count)return 0;
 for(unsigned i=0;i<count;++i){
  const uint32_t selector=selectors[i];const InventorySlotHandle handle=pair[i];
  if(!handle.serial||ads->binding.slots[i].selector)continue;
  if(registry!=cand_registry()||registry->retired||
     ads->epoch!=cand_session.epoch_cell||ads->incarnation!=registry->incarnation)return 0;
  unsigned result=active_call_add_pair_member(registry,i,handle,ads->epoch);
  if(result==ACB_BUSY)return 1;
  if(result!=ACB_DONE)return 0;
  ads->binding.slots[i]=(AemReplaySlot){selector,handle};
 }
 return 1;
}
#endif
static void ael_owner_bind(HfMod* mod)
{
 AemReplayBinding binding={0};ConstructorSdkScope* scope=&binding.scope;
#ifdef EIF_163_PAIR_PICKUP
 InventorySlotHandle pair[IMR_CAPACITY];ActiveMemberSdk provider;
 const uint32_t* selectors=eif_pair_configured_selectors();unsigned count;
#ifdef EIF_SPLIT_PROVIDER
 const int successor=ael.runtime.bound&&(ael.runtime.binding.registry!=cand_registry()||
    ael.runtime.incarnation!=cand_registry()->incarnation);
#else
 const int successor=0;
#endif
 if(ael.bind_attempted&&ael.runtime.bound&&!successor){
  unsigned i;
  for(i=0;i<ael.runtime.binding.count;++i)if(!ael.runtime.binding.slots[i].selector)break;
  if(i==ael.runtime.binding.count
#ifdef EIF_SPLIT_PROVIDER
     &&InterlockedCompareExchange(&ael.runtime.enabled,0,0)
#endif
    )return;
 }
 if(!ael.startup_ok||cand.stopped||!cand.hooks_ok||
#ifdef EIF_SPLIT_RESIDENT_OWNER
    eif_resident_owner_unavailable||
#endif
    !InterlockedCompareExchange(&ro_ready,0,0)||!dpr_owner(&cand_session.runtime)||
    GetCurrentThreadId()!=cand_session.thread||
    InterlockedCompareExchange(&ael.runtime.blocked,0,0)||!pair_identity()||
    !(count=eif_pair_pickup_handles(pair,NULL)))return;
 if(ael.bind_attempted&&!successor){
  if(!ael_add_pair_members(pair,count,selectors)){(void)active_call_retire();ael_guard();cand_stop("PAIR_CALLBACK_BINDING_REFUSED");}
#ifdef EIF_SPLIT_PROVIDER
  else if(!ael.runtime.busy&&!InterlockedCompareExchange(&ael.runtime.enabled,0,0)&&
          active_call_arm_pair(cand_session.epoch_cell)&&
          (!active_call_pair_ready(cand_registry(),pair,count,cand_session.epoch_cell)||
           !aer_enable_owner(&ael.runtime)))(void)active_call_disable();
#endif
  return;
 }
#else
 if(ael.bind_attempted||!ael.startup_ok||cand.stopped||!cand.activation_ok||
    !InterlockedCompareExchange(&cand_presentation_initialized,0,0)||!cand_presentation.bound_once||
    !ro_owner_thread()||InterlockedCompareExchange(&ael.runtime.blocked,0,0))return;
#endif
 ael.bind_attempted=1;scope->api=ael.api;scope->mod=mod;scope->game=cand_session.runtime.platform.game;scope->game_size=cand_session.runtime.platform.game_size;
 scope->exe=cand_session.runtime.platform.exe;scope->exe_size=cand_session.runtime.platform.exe_size;scope->epoch=&cand_session.epoch_cell;
 scope->thread=GetCurrentThreadId();scope->thread_id=ael_thread;scope->thread_user=NULL;
 ael.api->session(mod,&scope->armed_session);
 binding.registry=cand_registry();binding.expected_return=ael.provider.site+5;
#ifdef EIF_163_PAIR_PICKUP
 /* Recheck the exact registrations after the SDK session callback. They
  * may have closed. Pickup order never determines replay slot order. */
 {InventorySlotHandle again[IMR_CAPACITY];
  if(eif_pair_pickup_handles(again,&scope->armed_session)!=count||
     ael.api->read!=cand_api->read||ael.api->session!=cand_api->session||
     ael.api->game_state!=cand_api->game_state||ael.api->module_base!=cand_api->module_base||
     ael.api->build_id!=cand_api->build_id){
   ael_guard();cand_stop("PAIR_CALLBACK_BINDING_REFUSED");return;
  }
  for(unsigned i=0;i<count;++i)if(!imr_handle_equal(again[i],pair[i])){
   ael_guard();cand_stop("PAIR_CALLBACK_BINDING_REFUSED");return;
  }
 }
 binding.count=count;
 for(unsigned i=0;i<count;++i)if(pair[i].serial)binding.slots[i]=(AemReplaySlot){selectors[i],pair[i]};
 provider=(ActiveMemberSdk){*scope,NULL};
#ifdef EIF_SPLIT_PROVIDER
 if(successor){
  const InventoryMembershipRegistry* prior=ael.runtime.binding.registry;
  unsigned rebound;
  if((prior&&(!prior->retired||prior->incarnation!=ael.runtime.incarnation))||
#ifndef EIF_SPLIT_RESIDENT_OWNER
     !prior||
#endif
     binding.registry->incarnation<=ael.runtime.incarnation||
     !aer_suspend_owner(&ael.runtime)||!active_call_disable())return;
  rebound=active_call_rebind_pair_owner(&provider,binding.registry,pair,selectors,count);
  if(rebound==ACB_BUSY)return;
  if(rebound!=ACB_DONE||!aer_rebind_owner(&ael.runtime,&binding)||
     !active_call_arm_pair(*scope->epoch)||!active_call_pair_ready(binding.registry,pair,count,*scope->epoch)||
     !aer_enable_owner(&ael.runtime)){
   (void)active_call_retire();ael_guard();cand_stop("PAIR_OWNER_REBIND_REFUSED");
  }
  return;
 }
#endif
 if(!active_call_bind_pair_dormant(&provider,scope->game+0xfd9d40,binding.registry,pair,selectors,count)||
    !aer_bind(&ael.runtime,&binding)||!active_call_arm_pair(*scope->epoch)||
    !active_call_pair_ready(binding.registry,pair,count,*scope->epoch)){
  (void)active_call_retire();ael_guard();cand_stop("PAIR_CALLBACK_BINDING_REFUSED");
 }
#else
 for(unsigned i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* entry=&binding.registry->entries[i];
  if(!entry->used)continue;
  binding.slots[binding.count++]=(AemReplaySlot){entry->selector,{binding.registry->session,binding.registry->incarnation,entry->serial,binding.registry->owner.binding.owner,i}};
 }
 if(!aer_bind(&ael.runtime,&binding)){ael_guard();cand_stop("ADS_EXIT_BINDING_REFUSED");}
#endif
}
static void ael_tick(HfMod* mod,float dt,void* unused)
{
 LONG startup=InterlockedCompareExchange(&cand_startup_state,0,0);(void)unused;
 if(startup==0||startup==3||hic_pending_holds())return;
 /* This outer callback still runs when the temporary-item layer bypasses the base tick. */
 if(InterlockedCompareExchange(&ael.runtime.enabled,0,0)&&GetCurrentThreadId()==ael.runtime.thread&&
    ael.api->game_state(mod)!=HF_STATE_MISSION){
#ifdef EIF_SPLIT_PROVIDER
  (void)aer_suspend_owner(&ael.runtime);
  (void)active_call_disable();
#else
  ael_guard();
#endif
 }
 if(ael.base_tick)ael.base_tick(mod,dt,ael.base_user);
 if(hic_pending_holds())return;
 if(!ael.logged){ael.logged=1;cand_log("ADS-LOOKUP STARTUP clean=%u phase=%s exception=%08lx commits=%u resumes=%u held=%u installer_thread=%u dormant=%u native_replay=1",
  ael.startup_ok,startup_phase_name(ael.provider.phase),(unsigned long)ael.provider.exception,ael.provider.commits,ael.provider.resumes,ael.provider.pause.count,ael.runtime.installer_thread,!InterlockedCompareExchange(&ael.runtime.enabled,0,0));}
 if(InterlockedCompareExchange(&cand_startup_state,0,0)!=1)return;
 ael_owner_bind(mod);
 if(ael.bind_attempted&&!ael.bind_logged){ael.bind_logged=1;cand_log("ADS-LOOKUP BIND bound=%u enabled=%ld blocked=%ld installer_thread=%u owner_thread=%u slots=%u epoch=%llu per_call_fresh_sdk=1",
  ael.runtime.bound,InterlockedCompareExchange(&ael.runtime.enabled,0,0),InterlockedCompareExchange(&ael.runtime.blocked,0,0),ael.runtime.installer_thread,ael.runtime.thread,ael.runtime.binding.count,ael.runtime.epoch);}
}
static int ael_on_tick(HfMod* mod,HfTickCallback callback,void* user)
{ael.base_tick=callback;ael.base_user=user;return ael.api->on_game_thread(mod,ael_tick,NULL);}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod)
{
 size_t n;if(!uss_sdk_has_read_code(api)||!api->on_game_thread||!api->session||!api->game_state||!api->log)return 1;
 ael.api=api;n=api->size<sizeof(ael.proxy)?api->size:sizeof(ael.proxy);memcpy(&ael.proxy,api,n);ael.proxy.size=(uint32_t)n;ael.proxy.on_game_thread=ael_on_tick;
 return ael_baseline_init(&ael.proxy,mod);
}
