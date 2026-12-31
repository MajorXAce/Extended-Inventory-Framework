/* Opt-in private history integration diagnostic. Not a gameplay release.
 * Existing native action caller identity is forwarded explicitly. */
#define WIN32_LEAN_AND_MEAN
#ifndef USS_ACTIVE_CALLER_ASSIGNMENT
#define USS_ACTIVE_CALLER_ASSIGNMENT
#endif
#include <windows.h>
#include <intrin.h>
#include <limits.h>
#include "upstream_readout.h"
#include "history_runtime_admission.h"
#include "history_platform_services.h"
#include "history_display_resolver.h"
#include "history_reader_guard.h"
#include "native_history_return_adapter.h"
#include "native_cleared_return_admission.h"
#include "native_retired_return_prepare.h"
#include "native_action_cycle.h"
#include "native_action_capture.h"
#include "native_selection_retarget.h"
#include "hic_history_pins.h"
#ifdef HIC_PICKUP_COMPLETION
#include "native_pickup_platform.h"
#include "native_pickup_lifetime_bridge.h"
#include "departed_registration.h"
static int hpc_startup(void);static int hpc_prepare(void);static void hpc_tick(void);
static int hpc_associate_bound(const ExtraSlotEvidence*);
static unsigned hpc_inner_before(const DpPickupCallFrame*);static void hpc_inner_after(const DpPickupCallFrame*,uint64_t);
#endif
void history_main(void);void history_main_end(void);void history_support_reset(void);void history_support_reset_end(void);void history_invalid_reset(void);void history_invalid_reset_end(void);
static void apc_guard(void);static int apc_reference_complete(void);
static int nsx_startup(void);static void nsx_startup_log(unsigned integration_failed);static unsigned nsx_pending_holds(void);static void nsx_guard(void);
static int ael_startup(void);static void ael_guard(void);static unsigned ael_pending_holds(void);
static unsigned hic_pending_holds(void);
static int hic_startup(void);
static int hic_capture_return(uint64_t,NativeActionCapture*);
static int hic_return_admit(NativeTemporaryReturn*,NativeActionAdapter*,const NtrRequest*,const NativeActionCapture*,uint64_t);
static void hic_guard(void);
static void nah_state(void*,uint32_t,uint32_t);
static int eif_retired_history_native(void*,uint32_t);
static void hic_tick(HfMod*,float,void*);
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
#ifdef EIF_163_PAIR_PICKUP
static void upr_owner_tick(void);
#define UPR_OWNER_TICK() upr_owner_tick();
#else
/* The paired readout needs the paired owner; a non-paired ON compile has no status source and no owner sequence (compile-only configuration). */
static void upr_status_fill(UprStatus* st){memset(st,0,sizeof(*st));}
#define UPR_OWNER_TICK()
#endif
#define UPR_TAG_FMT " obs_w=%u obs_seq=%u obs_inv=%u"
#define UPR_TAG_ARGS(mark) ,(mark).window,(mark).seq,(mark).invocation
#else
#define UPR_OWNER_TICK()
#define UPR_TAG_FMT
#define UPR_TAG_ARGS(mark)
#endif
static void hic_auto_pickup(void);
#include "pair_native_apply_scope.h"
#ifdef EIF_163_PAIR_PICKUP
#include "current_presenter_readers.h"
#include "extra_runtime_bridge.h"
static int pair_owner(void);
static int pair_identity(void);
static void pair_guard(void);
static int pair_equip_prepare(uint32_t,void**);
static void pair_equip(uint32_t);
static int pair_state(void*,uint32_t,uint32_t,uint64_t);
/* A disposition, not an EIF effect permit: the offered native call stays native. */
enum {PAIR_APPLY_NATIVE_FORWARD=2};
static int pair_apply(void*,uint32_t,uint32_t,uint64_t);
static unsigned pair_bridge_prepare(unsigned,ExtraRegisterFrame*,unsigned*);
static void pair_tick(void);
static void psh_retire_tick(void);
static CurrentPresenterReaders* pair_hud_readers(uint32_t);
static int pair_hud_current(void);
static int pair_hud_admit(uint64_t* lease);
static int pair_hud_confirm(uint64_t lease);
static uint64_t pair_hud_lease_snapshot(void);
static int pair_open(void);
#endif
static int hic_equip_snapshot(ExtraPlatformCapture*);
static int hic_equip_pending(uint32_t);
#ifdef NAH_TEST
static int (*hic_equip_snapshot_test)(ExtraPlatformCapture*);
#endif
static NativeActionCapture hic_apply_capture;static uint64_t hic_apply_caller;static unsigned hic_apply_seen,hic_apply_logged;
static NativeActionCapture hic_prepare_capture;static uint64_t hic_prepare_caller;static unsigned hic_prepare_seen,hic_prepare_logged;
typedef struct HicActionOwner {OtaDomain domain;OwnerTransitionAuthority authority;unsigned callbacks,cycles;} HicActionOwner;
static HicActionOwner hic_action_owner;
static int hic_action_owner_begin(const OtaEndpoint*,unsigned);
#include "history_native_action_base.inc"
static int hic_equip_snapshot(ExtraPlatformCapture* cap)
{
#ifdef NAH_TEST
 if(hic_equip_snapshot_test)return hic_equip_snapshot_test(cap);
#endif
 return cand_snapshot(cap);
}
/* Enable the existing one-registration pickup route automatically. All actual
 * pickup resource, native caller, owner and transaction checks remain in dpo/dpa. */
static void hic_auto_pickup(void)
{
 DpRuntime* runtime=&cand_session.runtime;
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
 if(eif_actor_requested())return;
#endif
 if(cand.stopped||cand.arm_attempted||!cand_api||!cand_api->game_state||!dpr_owner(runtime)||
  cand_api->game_state(cand_mod)!=HF_STATE_MISSION||!cand.hooks_ok||!dis_startup_ok(&cand_session)||runtime->retired)return;
#ifdef HIC_PICKUP_COMPLETION
 if(!hpc_prepare()){cand_stop("PICKUP_COMPLETION_PREPARE");return;}
#endif
 if(!dpr_arm(runtime)){cand_stop("AUTO_PICKUP_ROUTE_REFUSED");return;}
 cand.arm_attempted=1;
 cand_log("HISTORY-PICKUP AUTO_READY original_silo_only=1 any_held_weapon=1 one_registration=1 no_f10_required=1");
}
/* The authority survives every successful action; per-action storage does not. */
static int hic_action_owner_begin(const OtaEndpoint* outgoing,unsigned thread)
{
 OwnerTransitionAuthority* a=&hic_action_owner.authority;
 if(!outgoing||hic_action_owner.cycles==UINT_MAX)return 0;   /* counter saturation only; every rearm is still witnessed by nac_cycle_rearm */
 if(!a->initialized)return ota_domain_init(&hic_action_owner.domain,thread,outgoing->owner.session,outgoing->owner.entity)&&ota_init(a,&hic_action_owner.domain,outgoing);
 return ota_context(a,thread)&&a->phase==OTA_COMMITTED&&!ota_busy(a)&&a->publishable&&!a->return_valid&&ota_endpoint_equal(&a->selected,outgoing);
}
static void nah_apply(void* manager,uint32_t owner,uint32_t selection)
{
 unsigned counted=ro_owner_thread();uint64_t caller=(uint64_t)(uintptr_t)_ReturnAddress();
 UPR_APPLY_BEGIN(manager,owner,selection,caller) LAP_APPLY_DECL(manager,owner,selection,caller)
 if(counted)++hic_action_owner.callbacks;
 __try{hic_apply_inner(manager,owner,selection,caller);}
 __finally{if(counted)--hic_action_owner.callbacks;UPR_APPLY_FINISH() LAP_APPLY_FINISH()}
}
static int hic_cycle_release(const NativeActionCapture* cap)
{
 if(nah_member.slot&&nah_return_session&&nah_return_session!=cand_session.epoch_cell)return 0;   /* R346: final admission re-checks the session pinned at the return claim */
 if(!cap||hic_action_owner.cycles==UINT_MAX||!nah.adapter.presentation||!atomic_load(&nah.adapter.presentation->ready)||
  !nac_cycle_rearm(&nah.adapter,&nrr.adapter,&cap->observation,GetCurrentThreadId(),hic_action_owner.callbacks))return 0;
 ++hic_action_owner.cycles;
 nah=(NativeActionHandoff){0};nrr=(NativeRestoreWork){0};nar=(NativeReturnObservation){0};nah_member=(NahMemberContext){0};
 memset(&nah_receipt,0,sizeof nah_receipt);nah_return_session=0;++nah_member_cycles;   /* R344: retire the consumed history receipt and the return-session pin; counters stay monotonic */
 hic_apply_capture=(NativeActionCapture){0};hic_prepare_capture=(NativeActionCapture){0};
 hic_apply_caller=hic_prepare_caller=0;hic_apply_seen=hic_apply_logged=hic_prepare_seen=hic_prepare_logged=0;
 return 1;
}
static void hic_cycle_poll(void)
{
 NativeActionCapture cap={0};
 if(cand.stopped||GetCurrentThreadId()!=cand_session.thread||hic_action_owner.callbacks||!nrr.completed_logged||!nrr.adapter.completed)return;
 if(!nah_capture(0,&cap)){cand_stop("HISTORY_CYCLE_REARM_REFUSED");return;}
 if(hic_action_owner.callbacks)return;   /* R348: a callback became entered after the gate: withhold without STOP, discard this capture, recheck all gates next tick */
 if(!hic_cycle_release(&cap)){cand_stop("HISTORY_CYCLE_REARM_REFUSED");return;}
 cand_log("HISTORY-CYCLE READY completed=%u budget=none authority_serial=%llu incarnation=%llu fresh_action_required=1",hic_action_owner.cycles,hic_action_owner.authority.serial,hic_action_owner.authority.incarnation);
}
typedef struct HistoryCandidate {
 HistoryGameProvider writer;PresentationStartupBinding hud;HistoryRuntimeAdmission admission;
 HistoryRequestLifetime lifetime;InventoryHistory memory;HistoryPublication publication;
 HistoryPlatformServices services;HistoryWriterHelper helper;
 volatile LONG enabled,bound;unsigned guard_logged,startup_logged,setup_ok,failed,requests,callbacks,applied,refused,refreshes;
 unsigned logged_requests,logged_callbacks;uint64_t refreshed;uint32_t last_request,last_mode,last_recent,last_weapon;
} HistoryCandidate;
static HistoryCandidate hic;
/* See history removal admission below the owner/TLS declarations. */
#include "selection_route_capture.inc"
#include "selection_route_candidate_binding.inc"
static __declspec(thread) uint64_t hic_caller;
static __declspec(thread) unsigned hic_hud_depth;
static unsigned hic_pending_holds(void){return nsx_pending_holds()||ael_pending_holds()||hic.writer.pause.count||hic.hud.pause.count||sro_pending_holds();}
static int hic_dormant(void* user){(void)user;return !InterlockedCompareExchange(&hic.enabled,0,0);}
static void hic_guard(void)
{nsx_guard();apc_guard();ael_guard();sro.ready=0;InterlockedExchange(&hic.enabled,0);hra_guard(&hic.admission);}
static void hic_poison(void* user)
{
 (void)user;hic.failed=1;
 /* Uncertain EIF history is unavailable, not permission to stop independent
  * native selection/member/ADS services. Explicit framework stop still guards
  * all providers through hic_guard. No effect is erased or replayed here. */
 ihp_poison(&hic.publication);InterlockedExchange(&hic.enabled,0);hra_guard(&hic.admission);
}
/* Pending replacement belongs to one observed native request, not an input queue.
 * Keep the old coordinator untouched until history_main reaches its pre-store
 * callback: native cleanup before that point may still finish the old apply. */
typedef struct HicRetarget {
 unsigned active,seen;uint32_t requested;uintptr_t record;uint64_t serial;NsrResult result;
 unsigned requests,armed,native_only,refused,logged_requests;
 unsigned boundary_called,boundary_failed_line,phase;uint32_t secondary_timer_bits;
} HicRetarget;
typedef struct {uint32_t requested;uintptr_t record;const InventorySlotHandle* handle;uint32_t selector;} PairSelectionMemberHandleView;
static HicRetarget hic_retarget;
/* R340 F1: per-request helper evidence. Counts are for the CURRENT lifetime serial only; serial identifies which request they belong to. */
static struct {uint64_t serial;unsigned applied,refused,failed;} hic_scope_result;
/* Nonterminal owner suspension. Storage remains resident; no resume/rebind API.
 * This closes history authority only, not other consumers or native execution. */
typedef struct HistoryRemovalSuspension {
 const InventoryMembershipRegistry* registry;InventorySlotHandle handle;
 uint64_t registration;uintptr_t record;uint32_t member;volatile LONG closed;
} HistoryRemovalSuspension;
static HistoryRemovalSuspension hic_removal;
/* 177: resident atomic admission/drain for history readers that borrow registration metadata (see history_reader_guard.h). */
static HistoryReaderGuard hic_readers;
/* 177 read-only interface for a future release observation: foreign readers currently inside the history HUD/writer paths. Valid as a drain fact only after history is closed (hic_history_suspended). */
static inline unsigned hic_readers_in_flight(void){return hrg_in_flight(&hic_readers);}
static int hic_history_suspended(void)
{return InterlockedCompareExchange(&hic_removal.closed,0,0)!=0;}
/* Results: 0 identity/terminal/refusal, 2 local interval BUSY, 1 history suspended with bindings retained.
 * A call made while already suspended is an explicit safe-point re-check of the SAME retained membership: it re-reads the real registry and current evidence,
 * compares the complete retained identity and the local intervals, and writes nothing. A different or stale identity gets 0 and leaves the retained identity
 * untouched; a busy interval gets 2 with the closure still in force. It never reopens admission and never replaces the retained identity. */
static unsigned hic_history_withdraw(const InventorySlotHandle* handle,const ExtraSlotEvidence* current)
{
 const InventoryMembershipRegistry* registry=hic.admission.registry;const int already=hic_history_suspended();
 InventoryMemberQuery query={0};InventoryMemberResult member={0};
 if(!handle||!current||!ro_owner_thread()||!hic.setup_ok||hic.failed||cand.stopped||
    !InterlockedCompareExchange(&hic.bound,0,0)||
    !registry||registry!=cand_registry()||!hra_owner_ready(&hic.admission)||
    hic.lifetime.failed||hic.lifetime.thread!=GetCurrentThreadId()||
    hic.lifetime.owner!=registry->owner.instance.entity||hic.lifetime.session!=registry->session||
    hic.lifetime.session!=cand_session.epoch_cell||!hic.lifetime.record||
    handle->index>=IMR_CAPACITY||!imr_same_owner(registry,current))return 0;
 /* Owner-local intervals only. These are not a universal drain receipt. */
 if(!already&&(hic_action_owner.callbacks||hic.lifetime.active||hic.lifetime.scope.busy||
    hic.lifetime.scope.open||hic_retarget.active||ro_depth||hic_hud_depth))return 2;
 query.use=IMR_OWNED;query.owner=hic.lifetime.owner;query.selector=registry->entries[handle->index].selector;
 query.thread=GetCurrentThreadId();query.session_ready=1;query.session=hic.lifetime.session;
 if(imr_lookup(registry,&query,handle,current,&member)!=IMR_MEMBER)return 0;
 if(already){
  if(hic_removal.registry!=registry||!imr_handle_equal(hic_removal.handle,member.handle)||hic_removal.registration!=member.member_registration||
     hic_removal.member!=member.member||hic_removal.record!=hic.lifetime.record)return 0;
  if(!hrg_drained(&hic_readers))return 2;   /* 177: foreign HUD/writer readers still inside */
  if(hic_action_owner.callbacks||hic.lifetime.active||hic.lifetime.scope.busy||
     hic.lifetime.scope.open||hic_retarget.active||ro_depth||hic_hud_depth)return 2;
  return 1;
 }
 hic_removal.registry=registry;hic_removal.handle=member.handle;
 hic_removal.registration=member.member_registration;hic_removal.record=hic.lifetime.record;hic_removal.member=member.member;
 InterlockedExchange(&hic_removal.closed,1);InterlockedExchange(&hic.enabled,0);
 /* 177: close admission and read the in-flight count in ONE atomic step; delayed entrants are refused from here on. A reader still inside is BUSY with the closure in force. */
 if(hrg_close(&hic_readers))return 2;
 return 1; /* suspended, bindings retained; no release/reclaim authority */
}
/* 183/184: hand the history helpers to a NEW registration of the SAME stable registry. Results: 0 REFUSED before entry (nothing changed), 2 BUSY (an old reader/interval is still inside; nothing changed), 1 done,
 * 3 ENTERED-AND-INTERRUPTED: the handover passed every preflight and began (the guard moved to generation+1 BINDING, the old publication was invalidated and the new identity installed), then the guard changed under it
 * (for example an any-thread close added CLOSED to BINDING) so it could not be opened. That outcome is NOT a retryable refusal: the new identity stays installed and closed, the guard is closed (TERMINAL if its word changed),
 * the old registration stays on record and the caller must treat this registration as closed forever. No rollback, reopen, retry or poison clearing happens.
 * The old closure stays on record (hic_prior); a registry entry serial at or below it can never be handed over again (the registration number is a per-sidecar counter, so the monotonic order is the registry's own entry serial). What is NOT reset: hic.failed, lifetime/scope failure, admission blocked, publication poison,
 * the resident hooks and original storage. 184 correction: the display consumer (ihp_consume) does NOT re-look-up the registry, so an old published reference stays consumable until its age expires or it is replaced;
 * the handover therefore invalidates the publication (valid word 0, no poison) before the guard reopens. The reader guard moves to generation+1 only when CLOSED and DRAINED. */
#ifdef HRG_TEST
static void (*hic_test_after_begin)(void);   /* deterministic interleaving checkpoint between begin and commit; test seam only */
#define HIC_TEST_SEAM_PRESENT 1
#endif
static HistoryRemovalSuspension hic_prior;static unsigned hic_handovers;
static unsigned hic_history_handover(const InventorySlotHandle* old_handle,const InventorySlotHandle* next_handle,const ExtraSlotEvidence* current)
{
 const InventoryMembershipRegistry* registry=hic.admission.registry;const InventoryRegistryEntry* gone;const InventoryRegistryEntry* entry;
 InventoryMemberQuery query={0};InventoryMemberResult member={0};LONG generation;
 if(!old_handle||!next_handle||!current||!ro_owner_thread()||!hic.setup_ok||hic.failed||cand.stopped||!InterlockedCompareExchange(&hic.bound,0,0)||!registry||registry!=cand_registry()||registry->retired||
    hic.lifetime.failed||hic.lifetime.scope.failed||atomic_load(&hic.admission.blocked)||atomic_load(&hic.publication.poisoned)||hic.lifetime.thread!=GetCurrentThreadId()||
    hic.lifetime.owner!=registry->owner.instance.entity||hic.lifetime.session!=registry->session||hic.lifetime.session!=cand_session.epoch_cell||
    old_handle->index>=IMR_CAPACITY||next_handle->index>=IMR_CAPACITY||!imr_same_owner(registry,current))return 0;
 /* exactly the closure being handed over */
 if(!hic_history_suspended()||hic_removal.registry!=registry||!imr_handle_equal(hic_removal.handle,*old_handle)||hic_removal.record!=hic.lifetime.record)return 0;
 /* the old registration is gone from the registry; the new one is strictly later, distinct and fully identified */
 gone=&registry->entries[old_handle->index];if(gone->used&&gone->serial==old_handle->serial)return 0;
 entry=&registry->entries[next_handle->index];
 if(!entry->used||entry->serial!=next_handle->serial||!entry->state||next_handle->serial<=old_handle->serial||hic_prior.handle.serial>=next_handle->serial||imr_handle_equal(*next_handle,*old_handle))return 0;
 query.use=IMR_OWNED;query.owner=hic.lifetime.owner;query.selector=entry->selector;query.thread=GetCurrentThreadId();query.session_ready=1;query.session=hic.lifetime.session;
 if(imr_lookup(registry,&query,next_handle,current,&member)!=IMR_MEMBER||member.member_registration!=entry->registration)return 0;
 /* old readers and local intervals must already be gone: BUSY changes nothing */
 if(!hrg_drained(&hic_readers)||hic_action_owner.callbacks||hic.lifetime.active||hic.lifetime.scope.busy||hic.lifetime.scope.open||hic_retarget.active||ro_depth||hic_hud_depth)return 2;
 generation=hrg_rebind_begin(&hic_readers);if(generation<0)return 0;                 /* CLOSED+DRAINED+non-terminal to generation+1, admission still refused */
 /* ENTERED from here on: every failure returns 3 and leaves this registration closed */
 {uint64_t token=0;
  if(!ihp_begin(&hic.publication,GetCurrentThreadId(),&token)){hrg_rebind_abort(&hic_readers,generation);return 3;}   /* valid word 0: an old published reference is no longer consumable */
  atomic_store(&hic.publication.sequence,token+1);}
 hic_prior=hic_removal;hic_prior.closed=1;++hic_handovers;
 hic_removal.registry=registry;hic_removal.handle=member.handle;hic_removal.registration=member.member_registration;hic_removal.member=member.member;hic_removal.record=hic.lifetime.record;
#ifdef HRG_TEST
 if(hic_test_after_begin)hic_test_after_begin();
#endif
 if(!hrg_rebind_commit(&hic_readers,generation)){(void)hrg_rebind_abort(&hic_readers,generation);InterlockedExchange(&hic_removal.closed,1);return 3;}   /* interrupted: retained closed under the NEW identity */
 InterlockedExchange(&hic_removal.closed,0);
 return 1;   /* generation+1 open; hic.enabled stays 0 until the owner's own hic_owner refresh re-enables it */
}
static int hic_retarget_boundary(void* user,const NscCapture* cap,uint32_t requested)
{
 const ExtraPlatformCapture* p=&cand_nsc_platform;(void)user;
 ++hic_retarget.boundary_called;hic_retarget.boundary_failed_line=0;
 hic_retarget.phase=cap->phase;hic_retarget.secondary_timer_bits=u32at(p->action.row+28);
#define HIC_RETARGET_REQUIRE(test) do{if(!(test)){hic_retarget.boundary_failed_line=(unsigned)__LINE__;return 0;}}while(0)
 HIC_RETARGET_REQUIRE(hic_retarget.active&&hic_retarget.seen==1&&hic.lifetime.active&&!hic.lifetime.failed);
 HIC_RETARGET_REQUIRE(hic.lifetime.serial==hic_retarget.serial&&hic_retarget.requested==requested);
 HIC_RETARGET_REQUIRE(hic.lifetime.record==hic_retarget.record&&hic.lifetime.before.identity.requested==requested);
 HIC_RETARGET_REQUIRE(cand_nsc_platform_valid&&p->valid&&p->action.action.record==hic_retarget.record);
 HIC_RETARGET_REQUIRE(cap->selected==p->inventory.active_selector&&cap->held==p->inventory.held);
 /* record+1C is a native phase2 countdown, not a universal blocking flag.
  * Native request/apply keeps its timing; EIF must not require it to be zero. */
 HIC_RETARGET_REQUIRE(!p->action.global_guard&&!p->action.state_byte);
#undef HIC_RETARGET_REQUIRE
 return 1;
}
static void hic_retarget_write(uint32_t* record,uint32_t requested,uint32_t reset,unsigned kind,uintptr_t observed_return)
{
 if(!hic_retarget.active)return;
 if(kind!=1||(uintptr_t)record!=hic_retarget.record||requested!=hic_retarget.requested||
  reset!=1||observed_return!=hic.lifetime.returns[0])return;
 ++hic_retarget.seen;
 hic_retarget.result=nsr_at_request_write(&cand_nsc,requested,hic_retarget_boundary,NULL);
}
static void hic_forward_retarget(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
 NscReason reason;unsigned normal=0;
 if(hic_retarget.active||!hic.lifetime.active||hic.lifetime.failed||
  hic.lifetime.record!=(uintptr_t)record||hic.lifetime.before.identity.requested!=requested){cand_stop("RETARGET_REQUEST_SCOPE");return;}
 hic_retarget.active=1;hic_retarget.seen=0;hic_retarget.result=NSR_REFUSED;
 hic_retarget.boundary_called=hic_retarget.boundary_failed_line=hic_retarget.phase=hic_retarget.secondary_timer_bits=0;
 hic_retarget.record=(uintptr_t)record;hic_retarget.requested=requested;hic_retarget.serial=hic.lifetime.serial;++hic_retarget.requests;
 cand_presentation_before_effect();
 __try{ro_state_with_caller(record,requested,flags,caller);normal=1;}
 __finally{hic_retarget.active=0;if(!normal){++hic_retarget.refused;cand_stop("RETARGET_NATIVE_EXCEPTION");}}
 if(!normal)return;
 if(hic_retarget.seen!=1||hic_retarget.result==NSR_REFUSED){++hic_retarget.refused;cand_stop("RETARGET_WRITE_BOUNDARY");return;}
 if(hic_retarget.result==NSR_NATIVE){++hic_retarget.native_only;return;}
 ++hic_retarget.armed;reason=nsc_state_returned(&cand_nsc);cand_diag_post_state(requested);
 if(reason!=NSC_OK&&reason!=NSC_CANCELLED)cand_stop("RETARGET_STATE_RETURN");
}
/* Native weapon requests keep their target. Temporary actions retain their
 * separate lifecycle adapter. No gesture or binding policy is implemented. */
static int hic_native_weapon_request(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
 ExtraPlatformCapture before={0};NscReason reason;unsigned pending=cand_nsc.state==NSC_WAITING_NATIVE;
 if((requested!=EIF163_EXTRA_SELECTOR&&(requested<1||requested>3))||nah.attempted||nar.waiting||!ro_owner_thread())return 0;
 if(eif_state_retired(cand_registry(),&CAND_SLOT))return 0;   /* 161: a retired registration owns no native weapon request */
 /* The ordinary initial controlled9 request already owns its entry. */
 if(requested==EIF163_EXTRA_SELECTOR&&cand_nsc.state==NSC_REQUESTING)return 0;
 if(!CAND_SLOT.active&&!pending&&!(requested==EIF163_EXTRA_SELECTOR&&cand_nsc.state==NSC_COMMITTED))return 0;
 if(nsc_outstanding(&cand_nsc)&&!pending)return 1;
 if(!hic_equip_snapshot(&before)||before.action.action.record!=(uintptr_t)record){cand_stop("NATIVE_WEAPON_REQUEST_CONTEXT");return 1;}
 if(pending||(cand_nsc.state==NSC_COMMITTED&&!before.evidence.settled)){
  hic_forward_retarget(record,requested,flags,caller);return 1;
 }
 if(requested==EIF163_EXTRA_SELECTOR)return 0;
 if(!before.evidence.settled||before.inventory.active_selector!=EIF163_EXTRA_SELECTOR||before.inventory.held!=cand_member()){
  cand_stop("NATIVE_WEAPON_REQUEST_CONTEXT");return 1;
 }
 if(!binding_u32(before.inventory.row+4*(requested-1))||binding_u32(before.inventory.row+4*(requested-1))==UINT32_MAX)return 1;
 cand_presentation_before_effect();reason=nsc_request(&cand_nsc,requested);
 if(reason!=NSC_OK){cand_stop("NATIVE_WEAPON_REQUEST_ADMISSION");return 1;}
 diag.entry_count=diag.entry_forwarded=diag.entry_snapshot_refused=diag.pre_valid=diag.pre_first_fail_line=0;
 ro_state_with_caller(record,requested,flags,caller);
 reason=nsc_state_returned(&cand_nsc);cand_diag_post_state(requested);
 if(reason!=NSC_OK&&reason!=NSC_CANCELLED)cand_stop("NATIVE_WEAPON_REQUEST_RETURN");
 return 1;
}
/* Temporary key4 access: submit intent, not a queued swap. Already-pending9 is
 * an equip no-op. The state hook/history writer owns admission and completion. */
static int hic_equip_pending(uint32_t requested)
{
 ExtraPlatformCapture before={0};uintptr_t game=cand_session.runtime.platform.game;
 if(requested!=EIF163_EXTRA_SELECTOR||(cand_nsc.state!=NSC_WAITING_NATIVE&&cand_nsc.state!=NSC_COMMITTED))return 0;
 if(cand.stopped||!dis_selection_ready(&cand_session)||!cand.activation_ok||!cand.nsc_ready)return 1;
 if(!hic_equip_snapshot(&before)){cand_stop("RETARGET_CONTROL_CAPTURE");return 1;}
 if(cand_nsc.state==NSC_COMMITTED&&before.evidence.settled)return 0;
 if(cand_nsc.state==NSC_WAITING_NATIVE&&cand_nsc.requested==requested)return 1;
 if(!before.valid||!before.interaction_admissible||!before.action.action.record){cand_stop("RETARGET_CONTROL_CONTEXT");return 1;}

 /* A native retarget needs a current query even though the old request is admitted. */
 if(cand_current_nsc!=&cand_initial_nsc&&eif_successor_pending_ready()!=ESA_ENABLED){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=RETARGET_SESSION_NOT_READY");return 1;}

#ifdef EIF_TEST_STATE_TARGET
 {UssSelectStateFn state_call=EIF_TEST_STATE_TARGET(game+0xa93e90);state_call((void*)before.action.action.record,requested,0);}
#else
 ((UssSelectStateFn)(game+0xa93e90))((void*)before.action.action.record,requested,0);
#endif
 return 1;
}
static unsigned pair_history_forward;
static unsigned pair_history_enabled=1;   /* R338 host switch: 0 reproduces the sealed (unwrapped) pair draw/return forwarding */
static void hic_original(void* record,uint32_t requested,uint32_t flags)
{if(pair_history_forward){ro_state_with_caller(record,requested,flags,hic_caller);return;}
 if(!hic_native_weapon_request(record,requested,flags,hic_caller))nah_state_with_caller(record,requested,flags,hic_caller);}
static int hic_startup_impl(void)
{
 uintptr_t wrappers[3]={(uintptr_t)history_main,(uintptr_t)history_support_reset,(uintptr_t)history_invalid_reset};
 uintptr_t ends[3]={(uintptr_t)history_main_end,(uintptr_t)history_support_reset_end,(uintptr_t)history_invalid_reset_end};
 uintptr_t game=cand_session.runtime.platform.game;size_t size=cand_session.runtime.platform.game_size;
 history_game_provider_init(&hic.writer,cand_api,cand_mod,game,size,hic_writer_pins,HIC_WRITER_PIN_COUNT,wrappers,ends,hic_dormant,NULL);
 if(history_game_provider_run(&hic.writer,1)!=STARTUP_APPLIED_DORMANT)return 0;
 psb_history_init(&hic.hud,cand_api,cand_mod,game,size,hic_hud_pins,HIC_HUD_PIN_COUNT,(uintptr_t)pcw_bridge,(uintptr_t)pcw_bridge_end,cand_pickup.registry);
 if(psb_setup(&hic.hud)!=STARTUP_APPLIED_DORMANT)return 0;
 if(!sro_provider_startup())return 0;
 hic.setup_ok=(unsigned)hra_seal(&hic.admission,&hic.writer,&hic.hud,hic_dormant,NULL);if(!sro_seal(hic.setup_ok)){hic.setup_ok=0;return 0;}if(!ael_startup()){hic.setup_ok=0;return 0;}if(!nsx_startup()){hic.setup_ok=0;return 0;}
 return 1;
}
static int hic_startup(void)
{
 int result=0;
 __try{result=hic_startup_impl();}
 __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){hic.failed=1;result=0;}
 return result;
}
static void hic_set_returns(HistoryRequestLifetime* lifetime,uintptr_t game)
{
 lifetime->returns[0]=hcs_site_return(game+0xa94037);lifetime->returns[1]=hcs_site_return(game+0xa94064);lifetime->returns[2]=hcs_site_return(game+0xa94195);
}
/* Fresh membership chooses lifecycle contract, never caller alone. A failed live
 * instance recheck is terminal; do not retry it as retirement. */
static int hic_capture_return(uint64_t caller,NativeActionCapture* cap)
{
 if(caller!=cand_session.runtime.platform.game+0xa980ce&&caller!=cand_session.runtime.platform.game+0xa8fea2)return 0;
 if(!nah_capture(0,cap))return 0;
 if(binding_u32(cap->observation.evidence.owner.row+16)==0)return 1;
 if(caller!=cand_session.runtime.platform.game+0xa8fea2)return 0;
 return nah_capture(1,cap);
}
static int hic_return_admit(NativeTemporaryReturn* r,NativeActionAdapter* departure,const NtrRequest* request,const NativeActionCapture* cap,uint64_t now)
{
 if(!cap)return 0;
 if(request->caller!=cand_session.runtime.platform.game+0xa980ce&&request->caller!=cand_session.runtime.platform.game+0xa8fea2)return 0;
 if(!cap->has_incoming)return nrp_begin(r,departure,request,request->caller,&cap->observation,&hic.memory,IH_RETURN,cap->retired_return_ready,now,10000);
 return nhr_begin(r,departure,request,cand_session.runtime.platform.game+0xa8fea2,&cap->observation,&cap->incoming,&hic.memory,IH_RETURN,now,10000);
}
static int hic_owner_common(void* record,ExtraPlatformCapture* current);
#ifdef EIF_163_PAIR_PICKUP
static int pair_refresh_capture(const InventoryHistory*,ExtraPlatformCapture*,ExtraSlotEvidence*);
#define hic_refresh_capture(view,out,evidence) pair_refresh_capture(view,out,evidence)
#else
static int hic_single_refresh_capture(const InventoryHistory* view,ExtraPlatformCapture* out,ExtraSlotEvidence* evidence)
{
 (void)view;if(!dis_capture_bound(&cand_session,out))return 0;
 evidence[0]=evidence[1]=out->evidence;return 1;
}
#define hic_refresh_capture(view,out,evidence) hic_single_refresh_capture(view,out,evidence)
#endif
static int hic_owner(void* record,ExtraPlatformCapture* current)
{
 if(hic_history_suspended()||!hic.setup_ok||hic.failed||cand.stopped||!ro_owner_thread()||!InterlockedCompareExchange(&cand_presentation_initialized,0,0)||!cand_presentation.bound_once)return 0;
 if(!dis_capture_bound(&cand_session,current)||!current->valid||current->action.action.record!=(uintptr_t)record)return 0;
 return hic_owner_common(record,current);
}
#ifdef EIF_SPLIT_PROVIDER
/* New entries fall back while A finishes its guarded original. Closing an
 * unentered observer never cancels the native request or a landed effect. */
static void hic_pause_owner(void)
{
 if(!InterlockedCompareExchange(&hic.bound,0,0))return;
 hra_pause_owner(&hic.admission);
 InterlockedExchange(&hic.enabled,0);
 (void)hrg_close(&hic_readers);
 if(!hic.lifetime.scope.busy)hic.lifetime.scope.open=0;
}
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
static int hic_history_dead(void)
{
 return hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||atomic_load(&hic.admission.blocked)||
    atomic_load(&hic.publication.poisoned);
}
static int hic_detach_retired_owner(const InventoryMembershipRegistry* prior)
{
 if(!prior||!prior->retired||hic.admission.registry!=prior||
    hic.admission.incarnation!=prior->incarnation||!hrg_drained(&hic_readers)||hic_action_owner.callbacks||
    hic.lifetime.active||hic.lifetime.scope.busy||hic.lifetime.scope.open||hic_retarget.active||
    ro_depth||hic_hud_depth)return 0;
 /* Failed history is never bound again, but it must not keep EIF off a new body. It only has to let go of
  * the old registry, with admission closed so nothing reads through the empty pointer. */
 if(hic_history_dead()){hra_pause_owner(&hic.admission);InterlockedExchange(&hic.enabled,0);}
 else if(!hra_temporarily_unavailable(&hic.admission))return 0;
 hic.admission.registry=NULL;hic.services.registry=NULL;hic.helper.registry=NULL;
 hic_removal.registry=NULL;hic_prior.registry=NULL;
 return 1;
}
#endif
/* A replaced item takes its predecessor's EIF position. A record that still names the old one follows the
 * position, before the first request can compare the two and fail history. */
static void hic_follow_registration(uint32_t selector,InventorySlotHandle next,uint64_t registration)
{
 InventoryHistoryRef* const refs[2]={&hic.memory.recent,&hic.memory.weapon};
 if(!InterlockedCompareExchange(&hic.bound,0,0)||!hic.memory.initialized)return;
 for(unsigned i=0;i<2;++i){InventoryHistoryRef* ref=refs[i];
  if(!ref->extra||ref->selector!=selector||ref->handle.session!=next.session||ref->handle.incarnation!=next.incarnation||
     ref->handle.owner!=next.owner||ref->handle.serial>=next.serial)continue;
  cand_log("HISTORY record follows selector=%u serial=%llu->%llu field=%s",selector,(unsigned long long)ref->handle.serial,
   (unsigned long long)next.serial,i?"weapon":"recent");
  ref->handle=next;ref->registration=registration;hic.refreshed=0; /* publish again on the next tick */
 }
}
/* Shared binding/refresh body. The paired owner supplies its own already-validated capture (no singleton presentation gate). */
static int hic_owner_common(void* record,ExtraPlatformCapture* current)
{
 const int bound=InterlockedCompareExchange(&hic.bound,0,0)!=0;
 LONG generation=-1;
 int successor=0;
#ifdef EIF_SPLIT_PROVIDER
 const InventoryMembershipRegistry* registry=cand_registry();
 if(!pair_identity()||!registry||!current||!current->valid||!record||
    current->action.action.record!=(uintptr_t)record||!current->action.action.manager||
    current->inventory.avatar!=registry->owner.binding.owner||!imr_same_owner(registry,&current->evidence)||
    hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||atomic_load(&hic.admission.blocked)||
    atomic_load(&hic.publication.poisoned))return 0;
 successor=bound&&hic.admission.registry!=registry;
 if(successor&&((hic.admission.registry&&(!hic.admission.registry->retired||
    hic.admission.registry->incarnation!=hic.admission.incarnation))||
#ifndef EIF_SPLIT_RESIDENT_OWNER
    !hic.admission.registry||
#endif
    registry->incarnation<=hic.admission.incarnation||
    registry->session!=hic.admission.session))return 0;
 if(bound&&!successor&&((uintptr_t)record!=hic.lifetime.record||
    current->action.action.manager!=hic.lifetime.manager||registry->incarnation!=hic.admission.incarnation))return 0;
 if(successor)hic_pause_owner();
 if(bound&&hra_temporarily_unavailable(&hic.admission)){
  /* This runs only inside a state request, which is counted and cannot end before this returns. Refusing on
   * that one request left a new body's history unbound for good. A second, outer request still waits. */
  if(!hrg_drained(&hic_readers)||hic_action_owner.callbacks>1||hic.lifetime.active||
     hic.lifetime.scope.open||hic.lifetime.scope.busy||hic_retarget.active||ro_depth||hic_hud_depth||
     (atomic_load(&hic.publication.sequence)&1))return 0;
  generation=hrg_rebind_begin(&hic_readers);
  if(generation<0)return 0;
 }
#endif
 if(!bound||successor){
  unsigned thread=GetCurrentThreadId();uint32_t recent=binding_u32(current->action.row+8),weapon=binding_u32(current->action.row+12);
  if(successor){
   InventoryHistory next={0};uint64_t token=0;
   if(!ih_init(&next,thread,current->inventory.avatar,cand_session.epoch_cell,recent,weapon)||
      !ihp_begin(&hic.publication,thread,&token))goto interrupted;
   hic.publication.owner=current->inventory.avatar;
   ihp_cancel_refresh(&hic.publication,thread,token);
   if(!hra_bind_lifetime(&hic.admission,cand_registry(),&hic.publication,1))goto interrupted;
   hic.memory=next;hic.refreshed=0;
   hic_removal=(HistoryRemovalSuspension){0};hic_prior=(HistoryRemovalSuspension){0};
  }else if(!ih_init(&hic.memory,thread,current->inventory.avatar,cand_session.epoch_cell,recent,weapon)||
           !ihp_init(&hic.publication,thread,current->inventory.avatar,cand_session.epoch_cell,1000)||
           !hra_bind(&hic.admission,cand_registry(),&hic.publication))return 0;
  if(!ih_save_extras(&hic.memory,&hic.memory))goto interrupted;
  hic.lifetime.thread=thread;hic.lifetime.owner=current->inventory.avatar;hic.lifetime.session=cand_session.epoch_cell;hic.lifetime.record=(uintptr_t)record;
  /* Action manager differs from inventory ownership manager. */
  hic.lifetime.manager=current->action.action.manager;hic.lifetime.action_global=cand_session.runtime.platform.game+0x3326d20;
  hic_set_returns(&hic.lifetime,cand_session.runtime.platform.game);
#ifdef EIF_SPLIT_PROVIDER
  hic.lifetime.unavailable=hra_temporarily_unavailable;
#endif
  hic.lifetime.original=hic_original;hic.lifetime.ready=hra_owner_ready;hic.lifetime.poison=hic_poison;hic.lifetime.user=&hic.admission;
  hic.services=(HistoryPlatformServices){cand_api,&cand_session.runtime.platform,&hic.lifetime,&hic.publication,cand_registry(),0,0,0};
  hic.helper=(HistoryWriterHelper){&hic.lifetime,&hic.memory,&hic.publication,cand_registry(),{&hic.services,hps_words,hps_member,hps_write,hps_scalars,0,1000,3,IH_DISPLAY|IH_RETURN,IH_DISPLAY|IH_RETURN}};
  InterlockedExchange(&hic.bound,1);
 }
 if(generation>=0)atomic_store(&hic.admission.owner_unavailable,0);
 if(!hra_refresh(&hic.admission,cand_session.runtime.platform.game,cand_session.runtime.platform.game_size,cand_session.epoch_cell,&current->evidence))goto interrupted;
 if(generation>=0&&(!hrg_rebind_commit(&hic_readers,generation)||atomic_load(&hic.admission.blocked)))goto interrupted;
 InterlockedExchange(&hic.enabled,1);
 if(generation<0)(void)hrg_open(&hic_readers);
 return 1;
interrupted:
 if(generation>=0){(void)hrg_rebind_abort(&hic_readers,generation);hic_poison(NULL);}
 return 0;
}
static void nah_state(void* record,uint32_t requested,uint32_t flags)
{
 uint64_t caller=(uint64_t)(uintptr_t)_ReturnAddress(),prior=hic_caller;
#ifndef EIF_163_PAIR_PICKUP
 ExtraPlatformCapture current={0};Reader reader={0};
#endif
 unsigned counted=ro_owner_thread();if(counted)++hic_action_owner.callbacks;
 hic_caller=caller;
 UPR_STATE_BEGIN(record,requested,flags,caller)
 __try{
#ifdef EIF_163_PAIR_PICKUP
  if(pair_state(record,requested,flags,caller))__leave;
  ro_state_with_caller(record,requested,flags,caller);__leave;
#else
  if(!hic.setup_ok||!ro_owner_thread()||cand.stopped){nah_state_with_caller(record,requested,flags,caller);__leave;}
  /* 161: a RETIRED extra selector is never forwarded into native fixed-slot indexing */
  if(eif_selector_retired(cand_registry(),requested,cand_registry()->owner.binding.owner)){++hic.refused;++eif_retired_refusals;__leave;}
  /* A matching suspended request needs the separately qualified survivor bridge.
   * It must not enter attached history or poison this retained lifetime. */
  if(hic_history_suspended()&&(uintptr_t)record==hic_removal.record){
   /* 161: once THIS registration's departure is committed, a matching request is ordinary native work (extra authority has ended); before that it still waits for the survivor bridge. */
   if(eif_state_retired(cand_registry(),&CAND_SLOT)||eif_retired_history_native(record,requested)){nah_state_with_caller(record,requested,flags,caller);__leave;}
   ++hic.refused;__leave;
  }
  if(!hic_owner(record,&current)){if((uintptr_t)record==hic.lifetime.record&&InterlockedCompareExchange(&hic.bound,0,0))hic_poison(NULL);nah_state_with_caller(record,requested,flags,caller);__leave;}
  ++hic.requests;hic.last_request=requested;hic.helper.services.now_ms=CAND_NOW();reader.api=cand_api;reader.slot=-1;
  (void)hrl_invoke(&hic.lifetime,&reader,record,requested,flags,cand_session.epoch_cell);
  hic.last_mode=hic.lifetime.before.words.mode;hic.last_recent=hic.memory.recent.selector;hic.last_weapon=hic.memory.weapon.selector;

#endif
 }__finally{hic_caller=prior;if(counted)--hic_action_owner.callbacks;UPR_STATE_FINISH()}
}
void history_helper(uint32_t* record,uint32_t requested,uint32_t reset,unsigned kind,uintptr_t observed_return)
{
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
 /* R413 observer taps. The recorder entry copies only the by-value arguments (no hic.* read, no target read) so a helper that the reader guard refuses is still attributable;
  * the reader guard / suspended / enabled / result dispositions below are the helper's OWN already-evaluated tests, in the original order. Nothing here changes a branch or a call. */
 int result;HistoryReaderTicket ticket={0};
 UPR_HIST_BEGIN(record,requested,reset,kind,observed_return)
 __try{
  if(!hrg_enter(&hic_readers,&ticket)){UPR_HIST_NOTE(UPR_H_GATE,UPR_HG_READER,0,0)__leave;}
  __try{
   if(hic_history_suspended()){UPR_HIST_NOTE(UPR_H_GATE,UPR_HG_SUSPENDED,0,0)__leave;}
   if(!InterlockedCompareExchange(&hic.enabled,0,0)){UPR_HIST_NOTE(UPR_H_ENABLED,0,0,0)__leave;}
   ++hic.callbacks;hic.helper.services.now_ms=CAND_NOW();result=hwh_run(&hic.helper,(uintptr_t)record,requested,reset,kind,observed_return);
   UPR_HIST_NOTE(UPR_H_RESULT,result,hic.services.reads,hic.services.writes)
   if(hic_scope_result.serial!=hic.lifetime.serial){hic_scope_result.serial=hic.lifetime.serial;hic_scope_result.applied=hic_scope_result.refused=hic_scope_result.failed=0;}
   if(result==HWH_APPLIED){++hic.applied;++hic_scope_result.applied;hic_retarget_write(record,requested,reset,kind,observed_return);}else{++hic.refused;if(result==HWH_FAILED)++hic_scope_result.failed;else ++hic_scope_result.refused;}
  }__finally{hrg_leave(&hic_readers,&ticket);}
 }__finally{UPR_HIST_FINISH()}
#else
 int result;HistoryReaderTicket ticket={0};
 /* 177: enter BEFORE the first hic.* metadata read; a closed/unopened guard means no borrow (same as the disabled early return) */
 if(!hrg_enter(&hic_readers,&ticket))return;
 __try{
  if(hic_history_suspended()||!InterlockedCompareExchange(&hic.enabled,0,0))__leave;
  ++hic.callbacks;hic.helper.services.now_ms=CAND_NOW();result=hwh_run(&hic.helper,(uintptr_t)record,requested,reset,kind,observed_return);
  if(hic_scope_result.serial!=hic.lifetime.serial){hic_scope_result.serial=hic.lifetime.serial;hic_scope_result.applied=hic_scope_result.refused=hic_scope_result.failed=0;}
  if(result==HWH_APPLIED){++hic.applied;++hic_scope_result.applied;hic_retarget_write(record,requested,reset,kind,observed_return);}else{++hic.refused;if(result==HWH_FAILED)++hic_scope_result.failed;else ++hic_scope_result.refused;}
 }__finally{hrg_leave(&hic_readers,&ticket);}
#endif
}
/* R340 F1: classify the history result of the arm that just finished its synchronous state scope. Called only by the paired claim. Result is stored once. */
static void nah_receipt_close(int invoked,PairSelectionMemberHandleView view)
{
 unsigned reason=0;
 memset(&nah_receipt,0,sizeof(nah_receipt));
 if(hic_scope_result.serial!=hic.lifetime.serial)reason=2;                       /* helper never ran for THIS request (skipped / no callback) */
 else if(hic_scope_result.failed)reason=4;                                             /* store/readback/commit failure, possibly partial */
 else if(hic_scope_result.refused)reason=3;                                            /* foreign/reentry/refused */
 else if(hic_scope_result.applied!=1)reason=6;                                         /* none or duplicate */
 else if(!invoked||hic.failed||hic.lifetime.failed)reason=1;                           /* lifetime failed / poisoned after the helper */
 else if(hic.lifetime.active||hic.lifetime.scope.open||!(hic.lifetime.scope.seen&1u))reason=5; /* scope not closed */
 nah_receipt.reason=reason;nah_receipt.valid=reason==0;
 nah_receipt.serial=hic.lifetime.serial;nah_receipt.session=cand_session.epoch_cell;nah_receipt.requested=view.requested;nah_receipt.record=view.record;nah_receipt.owner=hic.lifetime.owner;
 nah_receipt.handle=*view.handle;nah_receipt.registered_selector=view.selector;
}
static int nah_receipt_current(void)
{
 return nah_receipt.valid&&nah_receipt.session==cand_session.epoch_cell&&!hic.failed&&!hic.lifetime.failed&&!cand.stopped&&
  nah_receipt.serial<=hic.lifetime.serial&&nah_member.handle&&imr_handle_equal(nah_receipt.handle,*nah_member.handle)&&nah_receipt.registered_selector==EIF163_EXTRA_SELECTOR&&
  nah_receipt.record==hic.lifetime.record&&nah_receipt.owner==hic.lifetime.owner;
}
void pcw_lookup(PcwFrame* frame)
{
 void*(*target)(uint32_t);HistoryPublishedRef selected={0},confirmed={0};unsigned decision;uint64_t now;HistoryReaderTicket reader_ticket={0};
 if(!frame)return;
 if(frame->return_address!=hic.hud.reader.game+PSB_HISTORY_RETURN){hic_current_lookup(frame);return;}
 frame->chosen=frame->commit=0;frame->record=NULL;target=(void*(*)(uint32_t))psb_forward(&hic.hud);if(!target)return;
#ifdef EIF_TEST_HISTORY_TARGET
 target=EIF_TEST_HISTORY_TARGET(target); /* HOST-only typed original; production direct call unchanged */
#endif
 /* 177: enter BEFORE the first hic.* metadata read. Not admitted: forward the native original exactly like the suspended/unbound early path. */
 if(!hrg_enter(&hic_readers,&reader_ticket)){frame->record=target((uint32_t)frame->original);return;}
 ++hic_hud_depth;
 __try{
  if(hic_history_suspended()||!InterlockedCompareExchange(&hic.bound,0,0)||frame->owner!=hic.lifetime.owner||frame->mode<IMR_FIRST_EXTRA_SELECTOR){frame->record=target((uint32_t)frame->original);__leave;}
  if(hic_hud_depth!=1)__leave;
  now=CAND_NOW();decision=hpd_resolve(&hic.publication,frame,hic.hud.reader.game+PSB_HISTORY_RETURN,hic.lifetime.owner,hic.lifetime.session,(unsigned)hra_owner_ready(&hic.admission),now,hps_scalars,&hic.services,&selected);
  if(hra_temporarily_unavailable(&hic.admission)){
   frame->record=target((uint32_t)frame->original);__leave;
  }
  if(decision!=HPD_EXTRA)__leave;
  frame->record=target(selected.member);
  if(!hic_history_suspended()&&!hra_temporarily_unavailable(&hic.admission)&&frame->record&&hpd_resolve(&hic.publication,frame,hic.hud.reader.game+PSB_HISTORY_RETURN,hic.lifetime.owner,hic.lifetime.session,(unsigned)hra_owner_ready(&hic.admission),CAND_NOW(),hps_scalars,&hic.services,&confirmed)==HPD_EXTRA&&hpd_same(&selected,&confirmed)){frame->chosen=selected.member;frame->commit=1;}else frame->record=NULL;
 }__finally{--hic_hud_depth;hrg_leave(&hic_readers,&reader_ticket);}
}
static void hic_refresh(void)
{
 ExtraPlatformCapture current={0};InventoryHistory view={0};HistoryPrepared prepared={0};ExtraSlotEvidence evidence[2]={{0}};
 uint32_t recent=0,weapon=0;uint64_t token=0,now=CAND_NOW();
 if(hic_history_suspended()||hra_temporarily_unavailable(&hic.admission)||!InterlockedCompareExchange(&hic.bound,0,0)||!InterlockedCompareExchange(&hic.enabled,0,0)||hic.lifetime.active||cand.stopped||now-hic.refreshed<250)return;
 hic.refreshed=now;
 if(!ihp_begin(&hic.publication,GetCurrentThreadId(),&token))return;
 if(!hps_scalars(&hic.services,&recent,&weapon)||
    !ih_native_view(&hic.memory,GetCurrentThreadId(),hic.lifetime.owner,cand_session.epoch_cell,recent,weapon,&view))goto withhold;
#ifdef EIF_163_PAIR_PICKUP
 /* The native words remain unchanged. A released extra no longer supplies
  * provenance for this field; it is not evidence against the other field. */
 if(ih_ref_departed(cand_registry(),&view.recent))view.recent=(InventoryHistoryRef){.selector=recent};
 if(ih_ref_departed(cand_registry(),&view.weapon))view.weapon=(InventoryHistoryRef){.selector=weapon};
#endif
 /* Stock lookup stays native: no member graph is needed to forget an extra. */
 if(!view.recent.extra&&!view.weapon.extra){
  if(!ih_save_extras(&hic.memory,&view))hic_poison(NULL);
  goto withhold;
 }
 if(!hic_refresh_capture(&view,&current,evidence)||
    !hra_refresh(&hic.admission,cand_session.runtime.platform.game,cand_session.runtime.platform.game_size,cand_session.epoch_cell,&current.evidence)||
    !ihp_prepare(&view,cand_registry(),&evidence[0],&evidence[1],IH_DISPLAY|IH_RETURN,IH_DISPLAY|IH_RETURN,now,1000,&prepared))goto withhold;
 if(!ihp_refresh_native(&hic.publication,GetCurrentThreadId(),token,&view,&prepared,hps_scalars,&hic.services))return;
 if(!ih_save_extras(&hic.memory,&view)){hic_poison(NULL);return;}++hic.refreshes;return;
withhold:
 ihp_cancel_refresh(&hic.publication,GetCurrentThreadId(),token);
}
static void hic_log_guard(void)
{
 if(hic_pending_holds()||hic.guard_logged||InterlockedCompareExchange(&cand.guard_record,0,0)!=2)return;
 hic.guard_logged=1;
 cand_log("HISTORY-INTEGRATION FIRST_GUARD source=%u kind=%u thread=%u manager=%llx owner=%llu selection=%llu caller=%llx extra_active=%u entry_active=%u entry_out=%u entry_in=%u r15=%llx r10=%llx r8=%llx rbp=%llx rsi=%llx rbx=%llx",cand.guard_source,cand.guard_kind,cand.guard_thread,cand.guard_manager,cand.guard_owner,cand.guard_selection,cand.guard_caller,CAND_SLOT.active,CAND_ENTRY.active,CAND_ENTRY.outgoing,CAND_ENTRY.incoming,cand.guard_frame.gpr[XR_R15],cand.guard_frame.gpr[XR_R10],cand.guard_frame.gpr[XR_R8],cand.guard_frame.gpr[XR_RBP],cand.guard_frame.gpr[XR_RSI],cand.guard_frame.gpr[XR_RBX]);
}
static void hic_tick(HfMod* mod,float dt,void* user)
{
 if(hic_pending_holds())return; /* No SDK/logging while a new provider retains holds. */
#ifdef EIF_SPLIT_PROVIDER
 if(!cand.stopped&&ro_owner_thread()&&InterlockedCompareExchange(&hic.bound,0,0)&&
    (!pair_identity()||cand_api->game_state(mod)!=HF_STATE_MISSION))hic_pause_owner();
#endif
 UPR_OWNER_TICK()
 sro_provider_log();sro_flush();
 nah_tick(mod,dt,user);
#ifdef HIC_PICKUP_COMPLETION
 hpc_tick();
#endif
 if(hic_apply_seen&&!hic_apply_logged&&!hic_pending_holds()){
  NscCapture* c=&hic_apply_capture.observation;hic_apply_logged=1;
  cand_log("HISTORY-RETURN APPLY caller=%llx selected=%u held=%u mode=%u pending=%u phase=%u timer=%08x flag47=%u temporary=%u retired_origin=%u diagnostic_only=1" UPR_TAG_FMT,hic_apply_caller,c->selected,c->held,c->mode,c->pending,c->phase,c->timer_bits,c->flag47,binding_u32(c->evidence.owner.row+16),nrr.adapter.retired_origin UPR_TAG_ARGS(upr_apply_mark));
 }
 if(hic_prepare_seen&&!hic_prepare_logged&&!hic_pending_holds()){
  NscCapture* c=&hic_prepare_capture.observation;hic_prepare_logged=1;
  cand_log("HISTORY-RETURN PREPARE caller=%llx selected=%u held=%u mode=%u pending=%u phase=%u timer=%08x flag47=%u settled=%u temporary=%u incoming_probed=%u retirement_ready=%u diagnostic_only=1" UPR_TAG_FMT,hic_prepare_caller,c->selected,c->held,c->mode,c->pending,c->phase,c->timer_bits,c->flag47,c->evidence.settled,binding_u32(c->evidence.owner.row+16),hic_prepare_capture.has_incoming,hic_prepare_capture.retired_return_ready UPR_TAG_ARGS(upr_prepare_mark));
 }
 if(hic_retarget.requests!=hic_retarget.logged_requests){
  hic_retarget.logged_requests=hic_retarget.requests;
  cand_log("HISTORY-RETARGET requests=%u armed=%u native_only=%u refused=%u boundary_seen=%u requested=%u result=%u boundary_called=%u boundary_fail_line=%u phase=%u raw1c=%08x coordinator=%s outgoing=%u token=%llu no_queue=1",hic_retarget.requests,hic_retarget.armed,hic_retarget.native_only,hic_retarget.refused,hic_retarget.seen,hic_retarget.requested,(unsigned)hic_retarget.result,hic_retarget.boundary_called,hic_retarget.boundary_failed_line,hic_retarget.phase,hic_retarget.secondary_timer_bits,cand_nsc_state_name(cand_nsc.state),cand_nsc.outgoing,cand_nsc.token);
 }
 hic_log_guard();
 hic_cycle_poll();
 if(!hic.startup_logged&&InterlockedCompareExchange(&cand_startup_state,0,0)){
  hic.startup_logged=1;
  nsx_startup_log(hic.failed);
  cand_log("HISTORY-INTEGRATION STARTUP setup_ok=%u writer_phase=%s writer_commits=%u writer_resumes=%u hud_phase=%s hud_commits=%u hud_resumes=%u sealed=%u caller_rewrite=0 runtime_bound=%ld",hic.setup_ok,startup_phase_name(hic.writer.phase),hic.writer.commits,hic.writer.resumes,startup_phase_name(hic.hud.setup.phase),hic.hud.commits,hic.hud.resumes,hic.admission.sealed,InterlockedCompareExchange(&hic.bound,0,0));
 }
 if(cand.stopped){hic_guard();return;}
 if(GetCurrentThreadId()!=cand_session.thread)return;
 hic_refresh();
 if(hic.requests!=hic.logged_requests||hic.callbacks!=hic.logged_callbacks){
  hic.logged_requests=hic.requests;hic.logged_callbacks=hic.callbacks;
  cand_log("HISTORY-INTEGRATION requests=%u callbacks=%u applied=%u refused=%u serial=%llu requested=%u outgoing=%u recent=%u weapon=%u failed=%u refreshes=%u bound=%ld enabled=%ld caller_rewrite=0",hic.requests,hic.callbacks,hic.applied,hic.refused,hic.lifetime.serial,hic.last_request,hic.last_mode,hic.last_recent,hic.last_weapon,hic.failed,hic.refreshes,InterlockedCompareExchange(&hic.bound,0,0),InterlockedCompareExchange(&hic.enabled,0,0));
 }
}

#ifdef HIC_PICKUP_COMPLETION
#include "pickup_correction_composition.inc"
#ifdef EIF_NATIVE_REPLACEMENT
#include "native_replacement_install.inc"
#endif
#endif

#include "unit_packet_owner.inc"
