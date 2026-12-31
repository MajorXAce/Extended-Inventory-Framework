/* Registered-lifetime native selected-row extension. Recording stays finite. */
#include "native_selected_row_resolver.h"
#include "native_row_suspension.h"
#include "native_selected_patch_provider.h"
#include "native_selected_pins.h"
void native_selected_row_bridge(void),native_selected_row_bridge_end(void);
static struct {
 NspProvider provider;NativeSelectedResolver resolver;const HfApi* api;HfMod* mod;
 volatile LONG suspended;NativeRowSuspensionIdentity suspension;NativeRowSuspensionIdentity prior;unsigned handovers;
 volatile LONG enabled,blocked,writer;unsigned installer_thread,startup_ok,bound,armed_once,logged;
 unsigned attempts,resolved,reads,bytes,read_failed,reason,control_metadata;
 unsigned lifecycle_on,lifecycle_off;uint64_t owner_incarnation;
 unsigned refused[NRR_LIFETIME+1];uint64_t deadline,observed_row,observed_manager;uint32_t observed_actor,observed_selector;
} nsx;
enum {NSX_RESUME_REFUSED=0,NSX_RESUME_BUSY,NSX_RESUME_DONE};
/* 183: hand the row helper to a NEW registration. The old suspension stays on record (nsx.prior) and its registration can never be resumed again. Owner thread only (the row callback is owner-thread-gated,
 * so no row writer can overlap this call unless it is the caller itself: nsx.writer must be 0). The next membership must be a live, fully identified entry of the SAME stable registry, strictly newer (registry entry serial) than
 * the one being handed over, and the old registration must be gone from the registry. Nothing is cleared except the single suspended/enabled pair, and only after every check. */
static unsigned nsx_resume_member(const NativeRowSuspensionIdentity* old_id,const NativeRowSuspensionIdentity* next)
{
 const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* entry;const InventoryRegistryEntry* gone;
 InventoryNativeSelectedRow query;InventoryMemberResult member={0};
 if(!old_id||!next||!nsx.bound||GetCurrentThreadId()!=nsx.resolver.thread||next->thread!=nsx.resolver.thread||old_id->thread!=nsx.resolver.thread||!ro_owner_thread())return NSX_RESUME_REFUSED;
 if(InterlockedCompareExchange(&nsx.blocked,0,0)||cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)||atomic_load(&cand_presentation.blocked))return NSX_RESUME_REFUSED;
 registry=nsx.resolver.registry;
 if(!registry||registry!=cand_registry()||old_id->registry!=registry||next->registry!=registry||nsx.resolver.epoch!=&cand_session.epoch_cell||registry->retired||registry->thread!=next->thread||
    registry->session!=cand_session.epoch_cell||old_id->handle.index>=IMR_CAPACITY||next->handle.index>=IMR_CAPACITY||!next->registration||!next->member||!next->state)return NSX_RESUME_REFUSED;
 /* the old suspension, exactly: only the currently suspended registration can be handed over */
 if(!InterlockedCompareExchange(&nsx.suspended,0,0)||nsx.suspension.registry!=old_id->registry||nsx.suspension.state!=old_id->state||nsx.suspension.thread!=old_id->thread||
    nsx.suspension.registration!=old_id->registration||nsx.suspension.member!=old_id->member||!imr_handle_equal(nsx.suspension.handle,old_id->handle))return NSX_RESUME_REFUSED;
 if(InterlockedCompareExchange(&nsx.enabled,0,0))return NSX_RESUME_REFUSED;
 if(InterlockedCompareExchange(&nsx.writer,0,0))return NSX_RESUME_BUSY;                    /* an old row reader is still inside: nothing changes */
 /* the old registration is gone from the stable registry, and the new one is strictly later and distinct */
 gone=&registry->entries[old_id->handle.index];if(gone->used&&gone->serial==old_id->handle.serial)return NSX_RESUME_REFUSED;
 if(next->handle.serial<=old_id->handle.serial||nsx.prior.handle.serial>=next->handle.serial||imr_handle_equal(next->handle,old_id->handle)||(next->state==old_id->state&&next->registration==old_id->registration))return NSX_RESUME_REFUSED;
 entry=&registry->entries[next->handle.index];
 query=(InventoryNativeSelectedRow){cand_session.epoch_cell,registry->owner.binding.manager,registry->owner.binding.row,next->handle.owner,entry->selector,next->thread};
 if(!entry->used||entry->serial!=next->handle.serial||entry->state!=next->state||entry->registration!=next->registration||inventory_native_selected_lookup(registry,&query,&next->handle,&member)!=IMR_MEMBER||
    member.member_registration!=next->registration||member.member!=next->member)return NSX_RESUME_REFUSED;
 nsx.prior=nsx.suspension;++nsx.handovers;memset(&nsx.suspension,0,sizeof nsx.suspension);
 InterlockedExchange(&nsx.suspended,0);InterlockedExchange(&nsx.enabled,1);
 return NSX_RESUME_DONE;
}
static unsigned nsx_pending_holds(void){return nsx.provider.pause.count;}
static void nsx_guard(void){InterlockedExchange(&nsx.enabled,0);InterlockedExchange(&nsx.blocked,1);}
/* Validate actual current membership before the first admission change.
 * The immutable owner thread serializes suspension with tick and row entry.
 * Reentrant suspension during a reader closes admission but reports BUSY. */
static unsigned nsx_suspend_member(const NativeRowSuspensionIdentity* id)
{
 const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* entry;
 InventoryNativeSelectedRow query;InventoryMemberResult member={0};
 if(!id||!nsx.bound||GetCurrentThreadId()!=nsx.resolver.thread||
    id->thread!=nsx.resolver.thread||!ro_owner_thread())return NSX_SUSPEND_REFUSED;
 if(InterlockedCompareExchange(&nsx.blocked,0,0)||cand.stopped||cand_session.runtime.retired||
    InterlockedCompareExchange(&cand_session.retired,0,0)||atomic_load(&cand_presentation.blocked)||
    atomic_load(&cand_presentation.retired))return NSX_SUSPEND_TERMINAL;
 registry=nsx.resolver.registry;
 if(!registry||registry!=cand_registry()||id->registry!=registry||
    nsx.resolver.epoch!=&cand_session.epoch_cell||registry->retired||
    registry->thread!=id->thread||registry->session!=cand_session.epoch_cell||
    id->handle.index>=IMR_CAPACITY||!id->registration||!id->member)return NSX_SUSPEND_REFUSED;
 entry=&registry->entries[id->handle.index];
 query=(InventoryNativeSelectedRow){cand_session.epoch_cell,registry->owner.binding.manager,
  registry->owner.binding.row,id->handle.owner,entry->selector,id->thread};
 if(entry->state!=id->state||inventory_native_selected_lookup(registry,&query,&id->handle,&member)!=IMR_MEMBER||
    member.member_registration!=id->registration||member.member!=id->member)return NSX_SUSPEND_REFUSED;
 if(InterlockedCompareExchange(&nsx.suspended,0,0)){
  const NativeRowSuspensionIdentity* old=&nsx.suspension;
  if(old->registry!=id->registry||old->state!=id->state||old->thread!=id->thread||
     old->registration!=id->registration||old->member!=id->member||
     !imr_handle_equal(old->handle,id->handle))return NSX_SUSPEND_REFUSED;
 }else{
  nsx.suspension=*id;
  InterlockedExchange(&nsx.suspended,1);
 }
 InterlockedExchange(&nsx.enabled,0);
 return InterlockedCompareExchange(&nsx.writer,0,0)?NSX_SUSPEND_BUSY:NSX_SUSPEND_RETAINED;
}
static int nsx_dormant(void* unused,uintptr_t caller)
{(void)unused;return !InterlockedCompareExchange(&nsx.enabled,0,0)&&!nsx.bound&&!nsx.armed_once&&GetCurrentThreadId()==nsx.installer_thread&&caller==nsx.provider.site+5;}
static int nsx_startup(void)
{
 uintptr_t game=cand_session.runtime.platform.game;size_t size=cand_session.runtime.platform.game_size;
 nsx.installer_thread=GetCurrentThreadId();nsp_provider_init(&nsx.provider,cand_api,cand_mod,game,size,nsx_pins,NSX_PIN_COUNT,
 (uintptr_t)native_selected_row_bridge,(uintptr_t)native_selected_row_bridge_end,nsx_dormant,NULL);
 (void)nsp_provider_attempt(&nsx.provider,1);
 if(nsx_pending_holds()||!nsp_provider_clean(&nsx.provider)){nsx_guard();return 0;}
 nsx.startup_ok=1;return 1;
}
/* Called once from the existing owner startup summary, after its hold gate. */
static void nsx_startup_log(unsigned integration_failed)
{
 const NspProvider* p=&nsx.provider;
 const Pause* pause=&p->pause;
 const NspState* tx=&p->transaction;
 const StartupWitness* w=&p->admitted;
 if(!nsp_provider_startup_log_safe(p))return;
 if(!strcmp(p->stage,"prepared_witness"))w=&p->rechecked;
 if(p->hold_check&&!strcmp(p->hold_check,"paused_witness"))w=&p->paused;
 cand_log("NATIVE-SELECTED STARTUP clean=%u stage=%s transaction_check=%s hold_check=%s phase=%s exception=%08lx hic_failed=%u "
          "roots=%x nonempty=%u coherent=%u build=%u pins=%u loaded=%u state_none=%u relay=%u unwind=%u "
          "tx_claimed=%ld tx_status=%d commit_entered=%u verified=%u released=%u commits=%u resumes=%u no_retry=1",
          nsx.startup_ok,p->stage,tx->check?tx->check:!strcmp(p->stage,"transaction")?"transaction_admission":"none",
          p->hold_check?p->hold_check:"none",startup_phase_name(p->phase),p->exception,integration_failed,
          w->root_mask,(unsigned)(!!w->roots[0])+2u*(!!w->roots[1])+4u*(!!w->roots[2]),
          w->coherent,w->build_matches,w->pins_match,w->game_loaded_event,w->state_none,p->relay!=0,p->table!=0,
          tx->claimed,tx->status,tx->commit_entered,tx->verified,tx->released,p->commits,p->resumes);
 cand_log("NATIVE-SELECTED PAUSE capacity=%u acq_stage=%u error=%lu thread=%lu enumerated=%u opened=%u suspends=%u "
          "contexts=%u resume_calls=%u retained=%u release_error=%lu lost=%u",
          pause->capacity,pause->failure_stage,pause->failure,pause->failure_thread,pause->enumerated,pause->opened,
          pause->suspend_calls,pause->context_calls,pause->resume_calls,pause->count,pause->release_failure,pause->lost_holds);
}
static void nsx_bind(void)
{
#ifdef EIF_163_PAIR_PICKUP
 if(nsx.bound||!nsx.startup_ok||InterlockedCompareExchange(&nsx.blocked,0,0)||!pair_identity())return;
#else
 if(nsx.bound||!nsx.startup_ok||InterlockedCompareExchange(&nsx.blocked,0,0)||cand.stopped||!cand.activation_ok||!cand.nsc_ready||
    !InterlockedCompareExchange(&cand_presentation_initialized,0,0)||!cand_presentation.bound_once||!ro_owner_thread()||
    atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired))return;
#endif
 if(!nsx.api||!uss_sdk_compatible(nsx.api)||!nsx.api->read){nsx_guard();return;}
 nsx.resolver=(NativeSelectedResolver){nsx.api,cand_registry(),&cand_session.epoch_cell,NULL,cand_session.runtime.platform.game,GetCurrentThreadId(),1};
 if(nsx.resolver.registry->retired||nsx.resolver.registry->thread!=nsx.resolver.thread||nsx.resolver.registry->session!=cand_session.epoch_cell){nsx_guard();return;}
 nsx.owner_incarnation=nsx.resolver.registry->incarnation;nsx.bound=1;
}
#ifdef EIF_SPLIT_PROVIDER
/* Called only for the committed pair owner. Do not touch the prior registry
 * or member suspension while an admitted selected-row call still owns writer. */
static int nsx_rebind_owner(const InventoryMembershipRegistry* next)
{
 const InventoryMembershipRegistry* prior=nsx.resolver.registry;
 InterlockedExchange(&nsx.enabled,0);
 if(GetCurrentThreadId()!=nsx.resolver.thread||InterlockedCompareExchange(&nsx.writer,0,0)||
    InterlockedCompareExchange(&nsx.blocked,0,0)||!prior||!next||next==prior||
    !prior->retired||prior->incarnation!=nsx.owner_incarnation||
    next->retired||next->thread!=nsx.resolver.thread||
    next->session!=cand_session.epoch_cell||next->incarnation<=nsx.owner_incarnation||
    nsx.resolver.api!=nsx.api||nsx.resolver.game!=cand_session.runtime.platform.game||
    nsx.resolver.epoch!=&cand_session.epoch_cell)return 0;
 nsx.resolver.registry=next;nsx.owner_incarnation=next->incarnation;
 /* These receipts belong to A. The same-owner resume path is unchanged;
  * it cannot resume a member of the retired registry into B. */
 nsx.suspension=(NativeRowSuspensionIdentity){0};
 nsx.prior=(NativeRowSuspensionIdentity){0};
 InterlockedExchange(&nsx.suspended,0);
 return !InterlockedCompareExchange(&nsx.blocked,0,0);
}
#endif
static void nsx_arm(uint64_t now)
{
 unsigned admitted=nsx.bound&&!nsx.armed_once&&!InterlockedCompareExchange(&nsx.blocked,0,0);
 if(admitted){nsx.armed_once=1;nsx.deadline=now+5000;}
 cand_log("NATIVE-SELECTED ARM admitted=%u bound=%u startup=%u blocked=%ld already_armed=%u deadline=%llu",admitted,nsx.bound,nsx.startup_ok,InterlockedCompareExchange(&nsx.blocked,0,0),nsx.armed_once,nsx.deadline);
}
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
static void stg_aim_point_shadow(const NativeSelectedFrame* frame,uint64_t legacy);
#endif
uint64_t native_selected_row_helper(const NativeSelectedFrame* frame)
{
 NativeSelectedResolution result={0};uint64_t tag=0;
 if(!frame||InterlockedCompareExchange(&nsx.blocked,0,0)||InterlockedCompareExchange(&nsx.suspended,0,0)||!InterlockedCompareExchange(&nsx.enabled,0,0)||GetCurrentThreadId()!=nsx.resolver.thread){
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
  stg_aim_point_shadow(NULL,0);
#endif
  return 0;
 }
 if(InterlockedCompareExchange(&nsx.writer,1,0))return 0;
 __try{
#ifdef EIF_163_PAIR_PICKUP
  if(!pair_identity())__leave;
#endif
#ifdef EIF_SPLIT_PROVIDER
  if(nsx.resolver.registry!=cand_registry()||nsx.owner_incarnation!=cand_registry()->incarnation)__leave;
#endif
  if(cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)||
     atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired)){nsx_guard();__leave;}
  /* Diagnostic expiry never disables the native lookup capability. */
  unsigned sample=nsx.armed_once&&!nsx.logged&&GetTickCount64()<nsx.deadline&&nsx.attempts<256;
  if(sample){++nsx.attempts;nsx.observed_manager=frame->saved.r14;nsx.observed_actor=(uint32_t)frame->saved.rcx;nsx.observed_selector=(uint32_t)frame->saved.rax;
  nsx.observed_row=frame->saved.rdx<=(UINT64_MAX-frame->saved.r8)/8?frame->saved.r8+frame->saved.rdx*8:0;}
  __try{tag=native_selected_resolve(&nsx.resolver,frame,&result);}
  __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){nsx_guard();tag=0;}
  if(sample){nsx.reads+=result.reads;nsx.bytes+=result.bytes;nsx.read_failed+=result.read_failed;nsx.reason=result.reason;}
  if(InterlockedCompareExchange(&nsx.blocked,0,0)||InterlockedCompareExchange(&nsx.suspended,0,0)||!InterlockedCompareExchange(&nsx.enabled,0,0)||atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired))tag=0;
#ifdef EIF_163_PAIR_PICKUP
  if(!pair_identity())tag=0;
#endif
  if(sample){if(tag)++nsx.resolved;else if(result.reason<=NRR_LIFETIME)++nsx.refused[result.reason];}
 }__finally{InterlockedExchange(&nsx.writer,0);}
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
 stg_aim_point_shadow(frame,tag);
#endif
 return tag;
}
/* Registry storage is session-owned and never reset beneath this adapter. A
 * removed/unbound member resumes native fallback immediately in the resolver;
 * a later valid registration in this same registry can resume without F9,
 * unless the owner explicitly suspended this adapter. Suspension has no resume. */
static int nsx_members_available(void)
{
 const InventoryMembershipRegistry* registry=nsx.resolver.registry;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 return ct_local_has_member(registry);
#else
 for(unsigned i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* entry=&registry->entries[i];
  if(entry->used&&entry->state&&entry->transition&&entry->state->phase==EXTRA_BOUND&&
     entry->state->registration==entry->registration)return 1;
 }return 0;
#endif
}
static void nsx_tick(void)
{
 if(nsx_pending_holds())return;
 /* No ordinary session/registry reads on a foreign callback thread. */
 if(!ro_owner_thread())return;
 if(cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)||
    atomic_load(&cand_presentation.blocked)){nsx_guard();return;}
#ifdef EIF_SPLIT_PROVIDER
 if(!nsx.startup_ok||!nsx.api)return;
 if(!pair_identity()||nsx.api->game_state(nsx.mod)!=HF_STATE_MISSION||!pair_identity()){
  InterlockedExchange(&nsx.enabled,0);return;
 }
 if(nsx.bound&&(nsx.resolver.registry!=cand_registry()||nsx.owner_incarnation!=cand_registry()->incarnation)&&
    !nsx_rebind_owner(cand_registry()))return;
#endif
 /* A suspended old member can retire before same-owner member handover. */
 if(InterlockedCompareExchange(&nsx.suspended,0,0))return;
 if(atomic_load(&cand_presentation.retired)){nsx_guard();return;}
 nsx_bind();if(!nsx.bound||InterlockedCompareExchange(&nsx.blocked,0,0))return;
 if(GetCurrentThreadId()!=nsx.resolver.thread)return;
 if(nsx.resolver.registry->retired||nsx.resolver.registry->session!=cand_session.epoch_cell){nsx_guard();return;}
 /* One SDK mission-state query while bound, no inventory capture or polling
  * of target memory here. Member identity/generation stays qualified per use. */
#ifndef EIF_SPLIT_PROVIDER
 if(nsx.api->game_state(nsx.mod)!=HF_STATE_MISSION){nsx_guard();return;}
#endif
 unsigned available=(unsigned)nsx_members_available();
 if(available&&!InterlockedCompareExchange(&nsx.enabled,0,0)){
  InterlockedExchange(&nsx.enabled,1);
  if(InterlockedCompareExchange(&nsx.blocked,0,0)){InterlockedExchange(&nsx.enabled,0);return;}
  if(nsx.lifecycle_on!=UINT_MAX)++nsx.lifecycle_on;
  cand_log("NATIVE-SELECTED LIFETIME enabled=1 bound=1 recording_independent=1");
 }else if(!available&&InterlockedCompareExchange(&nsx.enabled,0,0)){
  InterlockedExchange(&nsx.enabled,0);if(nsx.lifecycle_off!=UINT_MAX)++nsx.lifecycle_off;
  cand_log("NATIVE-SELECTED LIFETIME enabled=0 reason=NO_BOUND_MEMBER");
 }
 if(nsx.armed_once&&!nsx.logged&&(GetTickCount64()>=nsx.deadline||nsx.attempts>=256)){
  nsx.logged=1;cand_log("NATIVE-SELECTED RESULT attempts=%u resolved=%u reads=%u bytes=%u read_failed=%u reason=%u blocked=%ld full_captures=0 recording_ended=1 capability_enabled=%ld",nsx.attempts,nsx.resolved,nsx.reads,nsx.bytes,nsx.read_failed,nsx.reason,InterlockedCompareExchange(&nsx.blocked,0,0),InterlockedCompareExchange(&nsx.enabled,0,0));
 }
}
