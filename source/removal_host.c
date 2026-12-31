/* Owner composition linked; default dormant. No arming API is provided. */
#include "removal_host.h"
#include "removal_owner_dispatch.h"
#include "expenditure_startup_provider.h"
#include "removal_permission.h"
#include "psh_exports.h"
#include "removal_sdk_binding.c"
#include "expenditure_site_install.h"
#ifdef EIF_EQUIPMENT_WHEEL
int ewn_startup(uintptr_t image,size_t size,void* (*alloc)(uintptr_t,size_t),void (*log)(void*,const char*),void* user);
static void ern_equipment_log(void* user,const char* line){(void)user;if(sdk&&sdk->log)sdk->log(mod,"%s",line);}
#ifdef EIF_MANUAL_DROP
int mdn_startup(uintptr_t,size_t,void*(*)(uintptr_t,size_t),void(*)(void*,const char*),void*,int(*)(uintptr_t,void*,size_t));
static int ern_read_original(uintptr_t address,void* buffer,size_t size){return sdk->read_code(address,buffer,size);}
#endif
#endif
#if defined(EIF_PING_CARRIED)&&defined(EIF_EQUIPMENT_WHEEL)
int ping_startup(uintptr_t image,size_t size,void* (*alloc)(uintptr_t,size_t),void (*log)(void*,const char*),void* user);
#endif
static EcpProvider ern_startup;
static Xsi ern_sites;
extern uintptr_t psh_start_original,psh_commit_resume,psh_loop_resume; /* pair_source_handoff.asm */
extern void psh_start_site(void);
extern void psh_commit_site(void);
extern void psh_loop_site(void);
static void* ern_alloc_near(uintptr_t at,size_t bytes){return gp_alloc_near(at,bytes);}
/* Every resume/original address is published before the first branch is written.
 * psh_live stays 0 unless all five were written, so a partial or refused install
 * leaves both existing boundaries forwarding exactly as before. */
static int ern_context_read(uintptr_t address,void* buffer,size_t size){return sdk->read_code(address,buffer,size);}
/* The release CALL of the three other discard handlers. Same question as tick5 at 10A2697, without that site's lab rows.
 * _ReturnAddress() must be the game's, so no tail call and no inlining. */
#pragma optimize("",off)
static __declspec(noinline) void ern_discard_bridge(uint32_t owner,uint32_t selector,uint32_t publish){
 psh_tick5(owner,selector,publish,(uintptr_t)_ReturnAddress(),(PshFunnel)psh_funnel_original);
}
#pragma optimize("",on)
static unsigned ern_install_expenditure(uintptr_t base,size_t size){
 void* const targets[XSI_SITE_COUNT]={(void*)psh_start_site,(void*)psh_commit_site,(void*)psh_loop_site,(void*)psh_admit,(void*)psh_final,
  (void*)psh_admit,(void*)ern_discard_bridge,(void*)psh_final,(void*)psh_admit,(void*)ern_discard_bridge,(void*)psh_final,
  (void*)psh_admit,(void*)ern_discard_bridge,(void*)psh_final};
 unsigned status;
 psh_start_original=base+0x7caf40;psh_commit_resume=base+0x7cb0f7;psh_loop_resume=base+0x7c898e;
 psh_start_return=base+0x753cff;psh_flag_original=base+0x11c6870;psh_funnel_original=base+0xa95f30;
 if(sdk&&sdk->read_code)xsi_original=ern_context_read;
 status=xsi_install(&ern_sites,base,size,targets,ern_alloc_near);
 if(status==XSI_APPLIED)InterlockedExchange(&psh_live,1);
 return status;
}
static volatile LONG ern_forwarding;
/* Private laboratory states:0 dormant,1 armed,2 completed,3 session ended,4 permission ended (unentered:
 * denied, revoked or expired; forwards natively exactly like dormant and never re-arms),
 * -1 terminal refusal. There is no external arming/export/transport API. Arming (0->1) needs the
 * current-run permission (removal_permission.h) granted through the diagnostic control plane. */
static volatile LONG ern_owned_enabled;
static volatile LONG ern_arm_attempted,ern_lab_reports,ern_exception_pending,ern_mission_end_seen;
static volatile LONG ern_observation_rows;
/* At most eight entry-only rows per session. The SDK logging implementation is
 * trusted; no per-frame polling, buffers, game reads or native effects are added. */
static void ern_host_observe(uint32_t owner,uint32_t selector,uint32_t publish,uintptr_t caller){
 EifRemovalEntryObservation o={0};LONG quota_used;
 if(!sdk||!sdk->log||ern_startup.pause.count)return;
 quota_used=InterlockedCompareExchange(&ern_observation_rows,0,0);
 if(quota_used>=8||!eif_owner_removal_observe(owner,selector,publish,&o))return;
 if(InterlockedCompareExchange(&ern_observation_rows,quota_used+1,quota_used)!=quota_used)return;
 sdk->log(mod,"EIF REMOVAL_ENTRY row=%ld thread=%u sdk_thread=%u session_thread=%u owner_thread=%u owner=%u selector=%u publish=%u caller=%llx caller_rva=%llx callbacks=%u request_depth=%u hud_depth=%u history_active=%u history_open=%u history_busy=%u entry_active=%u slot_phase=%u slot_active=%u retarget=%u action_pending=%u return_pending=%u registration=%llu epoch=%llu removal_enabled=0",
 quota_used+1,o.thread,binding.owner_thread,o.session_thread,o.owner_thread,owner,selector,publish,(unsigned long long)caller,(unsigned long long)(caller>=game&&caller-game<image_size?caller-game:0),
 o.callbacks,o.request_depth,o.hud_depth,o.history_active,o.history_open,o.history_busy,o.entry_active,o.slot_phase,o.slot_active,o.retarget,o.action_pending,o.return_pending,(unsigned long long)o.registration,(unsigned long long)o.epoch);
}
/* Logging uses retained scalars only, at most four rows. No logging during
 * exception unwinding or raw startup holds. */
static void ern_lab_report(const char* stage,unsigned result){
 EifRemovalAttemptObservation o={0};LONG quota_used;int qualified;
 if(!sdk||!sdk->log||ern_startup.pause.count)return;
 quota_used=InterlockedCompareExchange(&ern_lab_reports,0,0);if(quota_used>=4||InterlockedCompareExchange(&ern_lab_reports,quota_used+1,quota_used)!=quota_used)return;
 qualified=eif_owner_removal_attempt_observe(&o);
 sdk->log(mod,"EIF REMOVAL_LAB stage=%s result=%u control=%ld thread=%u installer=%u effect=%u uncertain=%ld owner_snapshot=%u phase=%u capture=%u/%u route=%u closure=%u member=%u registration=%llu departure=%u reason=%u kind=%u pending_reason=%u closures=%u/%u/%u/%u/%u edo_stage=%u edo_sub=%u edo_asr=%u edo_phase=%u/%u edo_total=%u/%u edo_complete=%u no_retry=1",
 stage,result,InterlockedCompareExchange(&ern_owned_enabled,0,0),GetCurrentThreadId(),binding.owner_thread,ERN_EFFECT_THREAD(&binding),InterlockedCompareExchange(&binding.uncertain,0,0),qualified,o.phase,o.capture_result,o.capture_reason,o.route_result,o.closure_result,o.member,(unsigned long long)o.registration,o.departure_result,o.departure_reason,o.departure_kind,o.pending_reason,o.history,o.row,o.exit_replay,o.presenter,o.active,o.edo_stage,o.edo_sub,o.edo_asr_reason,o.edo_phase_calls,o.edo_phase_bytes,o.edo_total_calls,o.edo_total_bytes,o.edo_complete);
}
/* Exact current source CALL must still target our startup-published relay.
 * This is a bounded source check, not whole-image or hook-chain attestation. */
static int ern_owned_source_current(uintptr_t caller){
 unsigned char actual[5],wanted[5]={0xe8,0,0,0,0};int64_t delta;int32_t rel;
 if(caller!=game+0x10a269c||!ern_sdk_context()||!ern_startup.relay||!sdk->read_code)return 0;
 delta=(int64_t)ern_startup.relay-(int64_t)(game+0x10a269c);if(delta<INT32_MIN||delta>INT32_MAX)return 0;
 rel=(int32_t)delta;memcpy(wanted+1,&rel,4);
 return !sdk->read_code(game+0x10a2697,actual,5)&&!memcmp(actual,wanted,5);
}
static void ern_host_dispatch(uint32_t owner,uint32_t selector,uint32_t publish,uintptr_t caller){
 ErnFunnel original;LONG control;unsigned route,owned_entered=0,owned_returned=0;InterlockedIncrement(&ern_forwarding);
 __try{
  control=InterlockedCompareExchange(&ern_owned_enabled,0,0);
  if(control==0)ern_host_observe(owner,selector,publish,caller);
  if(control==1||control==-1){
   route=eif_owner_removal_route(owner,selector,publish);
   if(route!=EIF_OWNER_NATIVE){
    unsigned result;
    if(control==-1)__leave; /* terminal matching refusal, unrelated traffic still native */
    /* 167: an UNENTERED experiment needs a current permission at the matching entry. Otherwise it ends here, nothing entered, and this event
     * (and every later one) forwards natively exactly as in the dormant state. Entered effects are never cancelled by a revoke. */
    /* 168: ENTERED is not an unentered permission. A second matching entry while an entered effect is in flight (or already spent) is denied
     * here exactly as before, but never rewrites the control state: the entry that owns the effect owns every transition. */
    /* 169: a matching entry that finds the permission ENTERED is a NESTED claimant: the first owned removal is in flight (control 1 and ENTERED means in
     * flight, because every other way out of control 1 writes a different state). Refuse it. It must neither call the native original nor start a second
     * effect, and it never rewrites the outer effect's control or uncertainty. Unentered revoke/expiry still ends the experiment and forwards below. */
    if(!erp_current()){
     if(erp_state()==ERP_ENTERED){ern_lab_report("NESTED_REFUSED",route);__leave;}
     InterlockedExchange(&ern_owned_enabled,4);ern_lab_report("PERMISSION_DENIED",route);
    }
    else{
    if(route!=EIF_OWNER_MATCH||!ern_owned_source_current(caller)){
     erp_revoke();InterlockedExchange(&binding.uncertain,1);InterlockedExchange(&ern_owned_enabled,-1);ern_lab_report("SOURCE_REFUSED",route);__leave;
    }
    if(!erp_enter()){   /* revoked/expired between the check and the entry, or another claimant won the entry */
     if(erp_state()==ERP_ENTERED){ern_lab_report("NESTED_REFUSED",route);__leave;}   /* lost claim: same refusal, no original, no effect, control untouched */
     InterlockedExchange(&ern_owned_enabled,4);ern_lab_report("PERMISSION_DENIED",route);
    }
    else{
    owned_entered=1;result=eif_owner_removal_event(&binding,owner,selector,publish);owned_returned=1;
    if(result!=EIF_OWNER_NATIVE){
     if(result==EIF_OWNER_APPLIED&&!InterlockedCompareExchange(&binding.uncertain,0,0)){
      (void)InterlockedCompareExchange(&ern_owned_enabled,2,1);
     }else{InterlockedExchange(&binding.uncertain,1);InterlockedExchange(&ern_owned_enabled,-1);}
     ern_lab_report(InterlockedCompareExchange(&ern_owned_enabled,0,0)==2?"RETURNED":"REFUSED",result);__leave;
    }
    /* 168: the owner declined AFTER the entry (nothing released): the permission is spent without an effect. End the experiment visibly and forward this
     * event natively below, exactly as the dormant state would. The host knows this because the owner call RETURNED, not because of a scalar state. */
    (void)InterlockedCompareExchange(&ern_owned_enabled,4,1);ern_lab_report("ENTERED_NO_EFFECT",result);
    }
    }
   }
  }
  original=(ErnFunnel)InterlockedCompareExchangePointer((PVOID volatile*)&binding.funnel_original,NULL,NULL);
  if(original)psh_tick5(owner,selector,publish,caller,original);else InterlockedExchange(&binding.uncertain,1);
 }__finally{
  if(owned_entered&&!owned_returned){InterlockedExchange(&binding.uncertain,1);InterlockedExchange(&ern_owned_enabled,-1);InterlockedExchange(&ern_exception_pending,1);}
  InterlockedDecrement(&ern_forwarding);
 }
}
/* Real native ABI remains the reviewed three-scalar CALL; its caller discards
 * the result. Caller metadata comes from the real entry, never a lookup map.
 * 170: the startup provider requires an EXACT-ENTRY RUNTIME_FUNCTION for this wrapper. Under /O2 the compiler turned it into a frameless tail jump (a leaf
 * function), for which the x64 ABI emits NO unwind entry, so the optimized DLL lacked the metadata the provider's own guard requires. Optimization is
 * turned off for this one tiny function only: it then keeps a real frame (a call, not a tail jump), the compiler emits its unwind entry, and
 * _ReturnAddress() is still the return into the game CALL. The built artifact, not this comment, is the proof (tools: pe_meta.py). */
#pragma optimize("",off)
static __declspec(noinline) void ern_host_bridge(uint32_t owner,uint32_t selector,uint32_t publish){
 ern_host_dispatch(owner,selector,publish,(uintptr_t)_ReturnAddress());
}
#pragma optimize("",on)
/* Called inside raw holds: no SDK, logging, allocation or loader-lock work. */
static int ern_host_dormant(void* user,uintptr_t after){(void)user;
 return InterlockedCompareExchange(&prepared,0,0)&&after==game+0x10a269c&&GetCurrentThreadId()==binding.owner_thread&&
 !binding.scope&&!binding.capture&&!ern_active&&!InterlockedCompareExchange(&binding.inflight,0,0)&&
 !InterlockedCompareExchange(&binding.uncertain,0,0)&&!InterlockedCompareExchange(&ern_forwarding,0,0)&&
 (uintptr_t)InterlockedCompareExchangePointer((PVOID volatile*)&binding.funnel_original,NULL,NULL)==game+0xa95f30&&
 InterlockedCompareExchangePointer((PVOID volatile*)&binding.application_original,NULL,NULL)!=NULL;
}
/* 165 internal glue; NO production caller and no enable. Binds the gameplay effect thread only after startup finished dormant and before enable,
 * from the thread that is the registration's owner thread. The installer identity binding.owner_thread is never written here. */
static unsigned ern_host_bind_effect_thread(void){
 if(!InterlockedCompareExchange(&prepared,0,0)||ern_startup.phase!=STARTUP_APPLIED_DORMANT||ern_startup.pause.count||ern_startup.pause.release_failure||ern_startup.pause.lost_holds||
 InterlockedCompareExchange(&ern_owned_enabled,0,0)||InterlockedCompareExchange(&ern_forwarding,0,0)>1)return EIF_BIND_HOST;
 return eif_owner_removal_bind_effect_thread(&binding);
}
/* 170 bounded startup diagnostic (read-only; no native action, no SDK call): phase in bits 0-7, then whether the wrapper has ANY unwind entry (0x100), an
 * EXACT-entry one (0x200), a relay allocated (0x400), raw holds pending (0x800). It repeats the provider's own lookup so a refusal can be attributed. */
unsigned eif_removal_startup_detail(void){
 DWORD64 module=0;PRUNTIME_FUNCTION entry;unsigned detail=(unsigned)ern_startup.phase&0xffu;
 if(ern_startup.wrapper){entry=RtlLookupFunctionEntry(ern_startup.wrapper,&module,NULL);
  if(entry){detail|=0x100u;if(module+entry->BeginAddress==ern_startup.wrapper)detail|=0x200u;}}
 if(ern_startup.relay)detail|=0x400u;if(ern_startup.pause.count)detail|=0x800u;
 return detail;
}
int eif_removal_init(const HfApi* api,HfMod* owner){return ern_sdk_init(api,owner);}
int eif_removal_loaded(HfEvent event,uintptr_t base,size_t size){enum StartupPhase phase;
 if(event!=HF_EVENT_GAME_LOADED||ern_sdk_prepare(base,size))return EIF_REMOVAL_REFUSED;
 if(!ecp_init(&ern_startup,sdk,mod,base,size,(uintptr_t)ern_host_bridge,ern_host_dormant,NULL))return EIF_REMOVAL_REFUSED;
 phase=ecp_attempt(&ern_startup,1);
 if(ern_startup.pause.count||ern_startup.pause.release_failure||ern_startup.pause.lost_holds||phase==STARTUP_PATCH_UNCERTAIN)return EIF_REMOVAL_UNRESOLVED;
 if(phase!=STARTUP_APPLIED_DORMANT)return EIF_REMOVAL_REFUSED;
 {unsigned sites=ern_install_expenditure(base,size);
  if(ern_sites.pause.count||ern_sites.pause.release_failure||sites==XSI_UNCERTAIN)return EIF_REMOVAL_UNRESOLVED;
  if(sdk&&sdk->log)sdk->log(mod,"EIF EXPENDITURE_SITES status=%u why=%u site=%u written=%u live=%ld",
   sites,ern_sites.why,ern_sites.site,ern_sites.written,InterlockedCompareExchange(&psh_live,0,0));}
#ifdef EIF_EQUIPMENT_WHEEL
 if(!ewn_startup(base,size,ern_alloc_near,ern_equipment_log,NULL))return EIF_REMOVAL_UNRESOLVED;
#endif
#ifdef EIF_MANUAL_DROP
 if(!mdn_startup(base,size,ern_alloc_near,ern_equipment_log,NULL,ern_read_original))return EIF_REMOVAL_UNRESOLVED;
#endif
#if defined(EIF_PING_CARRIED)&&defined(EIF_EQUIPMENT_WHEEL)
 /* A refused check leaves only the ping behavior stock. */
 if(!ping_startup(base,size,ern_alloc_near,ern_equipment_log,NULL))return EIF_REMOVAL_UNRESOLVED;
#endif
 return EIF_REMOVAL_DORMANT;
}

/* Existing owner SDK tick calls this only in the explicitly compiled lab build.
 * Waiting is local metadata only; typed binding happens once, after readiness.
 * Enabling never itself calls native release or closes consumers. */
void eif_removal_owner_tick(unsigned mission){
#ifdef EIF_LAB_REMOVAL_ONCE
 unsigned ready,reason=0,result;LONG control=InterlockedCompareExchange(&ern_owned_enabled,0,0);
 if(!InterlockedCompareExchange(&prepared,0,0)||ern_startup.pause.count)return;
 if(InterlockedExchange(&ern_exception_pending,0))ern_lab_report("UNWIND",0);
 /* 168: an effect that was ENTERED belongs to the dispatch that entered it. While it is in flight (control still 1, permission ENTERED) no tick may end,
  * revoke, re-arm or re-label it: completion, uncertainty and unwind are recorded by that dispatch only. A scalar state never proves native completion. */
 if(control!=1&&InterlockedExchange(&ern_mission_end_seen,0))ern_lab_report("SESSION_ENDED_DURING_EFFECT",(unsigned)control);
 /* 169 owner-tick contract: the caller is cand_tick (request_origin_caller_base.inc), registered with on_game_thread ("called every game update on the game
  * thread"). A tick acts on an ARMED experiment only on the effect thread bound at arming, so its multi-read decision (control, then permission) can only
  * interleave with a dispatch by REENTRANCY on that thread, which the ENTERED rules below handle. A tick on any other thread is inert. This is an enforced
  * contract, NOT a proof of concurrent correctness: foreign-thread matching entries keep the existing terminal refusal and are not claimed safe. */
 if(!mission){if(control==1){if(ERN_EFFECT_THREAD(&binding)!=GetCurrentThreadId())return;if(erp_state()==ERP_ENTERED)InterlockedExchange(&ern_mission_end_seen,1);else{InterlockedExchange(&ern_owned_enabled,3);erp_revoke();ern_lab_report("SESSION_ENDED",0);}}return;}
 /* 167: an armed, UNENTERED experiment whose permission was revoked (STOP/session end/terminal) or expired ends visibly. */
 if(control==1){if(ERN_EFFECT_THREAD(&binding)!=GetCurrentThreadId())return;if(erp_state()==ERP_ENTERED)return;if(!erp_current()&&InterlockedCompareExchange(&ern_owned_enabled,4,1)==1)ern_lab_report("PERMISSION_ENDED",erp_state());return;}
 if(control!=0||InterlockedCompareExchange(&ern_arm_attempted,0,0)||InterlockedCompareExchange(&ern_forwarding,0,0))return;
 /* 167: availability FIRST. With no permission this is one atomic read: no readiness scan, preflight, file, module or native query. */
 if(!erp_available())return;
 ready=eif_owner_removal_arm_ready(&reason);if(ready==EIF_ARM_WAIT)return;   /* a legitimate pending wait keeps the permission unconsumed */
 if(InterlockedCompareExchange(&ern_arm_attempted,1,0))return;
 if(ready!=EIF_ARM_READY){InterlockedExchange(&ern_owned_enabled,-1);erp_revoke();ern_lab_report("PREPARE_REFUSED",reason);return;}
 /* Consume only now: readiness holds and a bind can be attempted. */
 if(!erp_consume()){InterlockedExchange(&ern_owned_enabled,4);ern_lab_report("PERMISSION_REFUSED",erp_state());return;}
 result=ern_host_bind_effect_thread();
 if(result!=EIF_BIND_BOUND){InterlockedExchange(&ern_owned_enabled,-1);erp_revoke();ern_lab_report("BIND_REFUSED",result);return;}
 if(InterlockedCompareExchange(&binding.uncertain,0,0)){InterlockedExchange(&ern_owned_enabled,-1);erp_revoke();ern_lab_report("BIND_UNCERTAIN",0);return;}
 InterlockedExchange(&ern_owned_enabled,1);ern_lab_report("ARMED",0);
#else
 (void)mission;
#endif
}

/* Read-only owner boundary over the real resident host instance. This is not
 * permission or release admission. Hook/original storage must stay resident. */
/* 182: scalar ATTRIBUTION only, no authority. Which predicates of eif_removal_return_state hold for these arguments: bit0 expected is the resident runtime instance, bit1 root SDK table,
 * bit2 mod, bit3 game base, bit4 image size, bit5 startup prepared, bit6 this is the bound effect thread. 0x7f = every identity predicate holds. No memory read, no SDK or native call. */
unsigned eif_removal_return_match(const ErnRuntime* expected,const HfApi* expected_api,HfMod* expected_mod,uintptr_t expected_game,size_t expected_size)
{
 unsigned bits=0;
 if(expected==&binding)bits|=1u;if(sdk==expected_api)bits|=2u;if(mod==expected_mod)bits|=4u;if(game==expected_game)bits|=8u;if(image_size==expected_size)bits|=16u;
 if(InterlockedCompareExchange(&prepared,0,0))bits|=32u;if(ern_effect_thread_current(&binding))bits|=64u;
 return bits;
}
unsigned eif_removal_return_state(const ErnRuntime* expected,const HfApi* expected_api,HfMod* expected_mod,uintptr_t expected_game,size_t expected_size)
{
 if(expected!=&binding||sdk!=expected_api||mod!=expected_mod||game!=expected_game||image_size!=expected_size||!InterlockedCompareExchange(&prepared,0,0)||
    !ern_effect_thread_current(&binding))return EIF_RETURN_UNBOUND;
 if(InterlockedCompareExchange(&binding.uncertain,0,0))return EIF_RETURN_UNCERTAIN;
 if(ern_active||InterlockedCompareExchange(&binding.inflight,0,0)||
    InterlockedCompareExchange(&ern_forwarding,0,0))return EIF_RETURN_INSIDE;
 if(ern_startup.pause.count||!binding.scope||binding.scope->phase!=ERA_APPLICATION_RETURNED||
    binding.scope->thread!=ERN_EFFECT_THREAD(&binding)||
    !InterlockedCompareExchangePointer((PVOID volatile*)&binding.funnel_original,NULL,NULL)||
    !InterlockedCompareExchangePointer((PVOID volatile*)&binding.application_original,NULL,NULL))return EIF_RETURN_UNBOUND;
 return EIF_RETURN_RETURNED;
}
