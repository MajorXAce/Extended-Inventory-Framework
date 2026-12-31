/* Fresh typed release facts from bracketed readers after exact committed
 * membership and the resident host have returned. No release/reuse caller.
 * Closed admission and drained readers are separate requirements. */
#ifndef EIF_REMOVAL_RELEASE_OBSERVATION_CANDIDATE_INC
#define EIF_REMOVAL_RELEASE_OBSERVATION_CANDIDATE_INC
#include "extra_membership_release.h"
#include "removal_host.h"
enum {EIF_FRO_REFUSED=0,EIF_FRO_FRESH,EIF_FRO_PRESENT,EIF_FRO_UNKNOWN,EIF_FRO_NOT_CLOSED,EIF_FRO_UNCERTAIN,EIF_FRO_INSIDE_FUNNEL,EIF_FRO_BUSY};
enum {
 EIF_FROR_NONE=0,EIF_FROR_ARGUMENT,EIF_FROR_THREAD,EIF_FROR_IDENTITY,EIF_FROR_NOT_COMMITTED,EIF_FROR_RECORD,EIF_FROR_PREPARED,
 EIF_FROR_FUNNEL_TLS,EIF_FROR_FUNNEL_THREAD,EIF_FROR_FUNNEL_INFLIGHT,EIF_FROR_FUNNEL_UNCERTAIN,EIF_FROR_FUNNEL_SCOPE,EIF_FROR_FUNNEL_BINDING,
 EIF_FROR_CLOSE_HISTORY,EIF_FROR_CLOSE_GUARD,EIF_FROR_CLOSE_ROW,EIF_FROR_CLOSE_EXIT,EIF_FROR_CLOSE_PRESENTER,EIF_FROR_CLOSE_ACTIVE,
 EIF_FROR_TERMINAL,EIF_FROR_CONTEXT,EIF_FROR_READ_UNKNOWN,EIF_FROR_PRESENT,EIF_FROR_KIND,EIF_FROR_CLASSIFY,EIF_FROR_DRIFT,EIF_FROR_COUNTERS_DRIFT
};
/* every contribution is reported separately so a count can be traced to its source */
typedef struct EifFroCounts {
 unsigned callbacks,ro_depth,hud_depth,history_active,history_scope,retarget,action_pending,action_scope,authority,temp_return,return_waiting,entry_active,coordinator,pickup_pending;
 unsigned guard_in_flight,presenter_readers,row_writer,exit_busy,provider_holds,active_helper_busy;
 unsigned actions,borrowers;
} EifFroCounts;
typedef struct EifFreshReleaseReport {
 unsigned result,reason,kind,observed_generation,reads,bytes,classified;EifFroCounts counts;
 unsigned edo_stage,edo_sub,edo_asr_reason,edo_phase_calls,edo_phase_bytes,edo_total_calls,edo_total_bytes,edo_complete;
} EifFreshReleaseReport;
typedef struct EifFreshReleaseObservation {
 EmdObservation observation;unsigned valid,kind;
 const InventoryMembershipRegistry* registry;const ExtraSlotState* state;InventorySlotHandle handle;uint64_t registration,epoch;uint32_t member;unsigned commit_serial;
} EifFreshReleaseObservation;
static unsigned eif_fro_result(EifFreshReleaseReport* r,unsigned result,unsigned reason){if(r){r->result=result;r->reason=reason;}return result;}
/* 0 = no terminal condition. Same terminal latches the removal preflight treats as UNCERTAIN (pending counts cannot be trusted next to a terminal latch). */
static unsigned eif_fro_closed(const EifPreflightIdentity* id,unsigned* result)
{
 const InventoryMembershipRegistry* registry=cand_registry();unsigned slot=IMR_CAPACITY,i;
 const NativeRowSuspensionIdentity* row=&nsx.suspension;const AerWithdrawalIdentity* exit;
 *result=EIF_DC_REFUSED;
 if(!hic_history_suspended()||hic_removal.registry!=registry||!imr_handle_equal(hic_removal.handle,id->handle)||hic_removal.registration!=id->registration||hic_removal.member!=id->member)return EIF_DCR_CLOSE_HISTORY;
 if(!InterlockedCompareExchange(&nsx.suspended,0,0)||InterlockedCompareExchange(&nsx.enabled,0,0)||row->registry!=registry||row->state!=id->state||!imr_handle_equal(row->handle,id->handle)||
    row->registration!=id->registration||row->member!=id->member)return EIF_DCR_CLOSE_ROW;
 for(i=0;i<ael.runtime.binding.count&&i<IMR_CAPACITY;++i)if(imr_handle_equal(ael.runtime.binding.slots[i].handle,id->handle)){slot=i;break;}
 if(slot==IMR_CAPACITY||!InterlockedCompareExchange(&ael.runtime.withdrawn[slot],0,0))return EIF_DCR_CLOSE_EXIT;
 exit=&ael.runtime.retained[slot];
 if(exit->registry!=registry||exit->state!=id->state||!imr_handle_equal(exit->handle,id->handle)||exit->registration!=id->registration||exit->member!=id->member)return EIF_DCR_CLOSE_EXIT;
 if(!(cpr_state(&cand_presenter_readers)&CPR_CLOSED)||atomic_load(&cand_presentation.ready))return EIF_DCR_CLOSE_PRESENTER;
 if(!active_call_native_ready(cand_session.runtime.platform.game,cand_session.runtime.platform.game_size,cand_session.runtime.platform.game+0xfd9d40))return EIF_DCR_CLOSE_ACTIVE;   /* ready = prepared AND disabled */
 return EIF_DCR_NONE;
}
static unsigned eif_fro_terminal(void)
{
 unsigned i;
 if(!hic.setup_ok||cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0))return 1;
 if(atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired))return 1;
 if(hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||atomic_load(&hic.admission.blocked)||atomic_load(&hic.publication.poisoned))return 1;
 if(nah.adapter.failed||nah.adapter.scope.failed||nrr.adapter.failed||nar.terminal)return 1;
 if(InterlockedCompareExchange(&nsx.blocked,0,0)||InterlockedCompareExchange(&ael.runtime.blocked,0,0))return 1;
 for(i=0;i<NPS_CAPACITY;++i)if(hpc.platform.scope.records[i].stage==NPS_LOST)return 1;
 return 0;
}
/* Every contribution read from the ACTUAL current object. */
static unsigned eif_fro_sum(const unsigned* values,unsigned n){unsigned sum=0,i;for(i=0;i<n;++i){if(values[i]>UINT_MAX-sum)return UINT_MAX;sum+=values[i];}return sum;}
static void eif_fro_counts(EifFroCounts* c)
{
 unsigned i;
 memset(c,0,sizeof *c);
 c->callbacks=hic_action_owner.callbacks;c->ro_depth=ro_depth;c->hud_depth=hic_hud_depth;
 c->history_active=hic.lifetime.active?1u:0u;c->history_scope=(hic.lifetime.scope.busy||hic.lifetime.scope.open)?1u:0u;c->retarget=hic_retarget.active?1u:0u;
 c->action_pending=(nah.adapter.prepared&&!nah.adapter.completed)?1u:0u;c->action_scope=(nah.adapter.scope.open||nah.adapter.scope.apply_open)?1u:0u;
 c->authority=ota_busy(&hic_action_owner.authority)?1u:0u;
 c->temp_return=((nrr.adapter.prepared&&!nrr.adapter.completed)||nrr.adapter.apply_open||nrr.adapter.waiting)?1u:0u;c->return_waiting=nar.waiting?1u:0u;
 c->entry_active=CAND_ENTRY.active?1u:0u;c->coordinator=(cand.nsc_ready&&nsc_outstanding(&cand_nsc))?1u:0u;
 for(i=0;i<NPS_CAPACITY;++i){unsigned s=hpc.platform.scope.records[i].stage;if(s==NPS_OPEN||s==NPS_CLAIMED||s==NPS_VERIFIED)++c->pickup_pending;}
 {unsigned values[]={c->callbacks,c->ro_depth,c->hud_depth,c->history_active,c->history_scope,c->retarget,c->action_pending,c->action_scope,c->authority,c->temp_return,c->return_waiting,c->entry_active,c->coordinator,c->pickup_pending};c->actions=eif_fro_sum(values,(unsigned)(sizeof values/sizeof values[0]));}
 c->guard_in_flight=hic_readers_in_flight();
 c->presenter_readers=(unsigned)(cpr_state(&cand_presenter_readers)&CPR_COUNT_MASK);
 c->row_writer=InterlockedCompareExchange(&nsx.writer,0,0)?1u:0u;c->exit_busy=ael.runtime.busy?1u:0u;
 c->provider_holds=hic_pending_holds()?1u:0u;
 /* The helper busy flag has no read accessor outside its object. active_call_disable() is the one exported probe: it writes enabled=0 (already 0, verified by the caller via active_call_native_ready)
  * and returns whether busy is clear. Idempotent over a disabled helper; there is no re-enable path here. */
 c->active_helper_busy=active_call_disable()?0u:1u;
 {unsigned values[]={c->guard_in_flight,c->presenter_readers,c->row_writer,c->exit_busy,c->provider_holds,c->active_helper_busy};c->borrowers=eif_fro_sum(values,(unsigned)(sizeof values/sizeof values[0]));}
}
static int eif_fro_counts_equal(const EifFroCounts* a,const EifFroCounts* b){return !memcmp(a,b,sizeof *a);}
/* 182: the api the owner uses (cand_api, the last framework proxy) is NOT the root SDK pointer the host retained in eif_removal_init. The framework registration copies the SDK table
 * through three proxies, each remembering the table it was handed in an init-time field: apc.api (root) -> apc.proxy -> ael.api -> ael.proxy -> ro_real_api -> ro_proxy -> cand_api.
 * This walks exactly those retained fields and accepts the chain only when every link is the actual static proxy object of the next stage. It returns the ROOT table so the host's own
 * exact-equality check (expected == the pointer it was initialized with) still decides; any api that is not that chain is returned unchanged and gets the old exact comparison. */
static const HfApi* eif_framework_root_api(const HfApi* api,unsigned* chain_verified)
{
 if(chain_verified)*chain_verified=0;
 if(api&&api==&ro_proxy&&ro_real_api==&ael.proxy&&ael.api==&apc.proxy&&apc.api){if(chain_verified)*chain_verified=1;return apc.api;}
 return api;
}
/* The owned funnel must really have RETURNED: this thread's TLS runtime is null, the runtime is idle and certain, its effect thread is this thread and its retained scope is this registration's. */
static unsigned eif_fro_funnel(const ErnRuntime* runtime,const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,unsigned* result)
{
 const EraScope* scope;
 *result=EIF_FRO_REFUSED;
 if(!runtime)return EIF_FROR_ARGUMENT;
 {unsigned host=eif_removal_return_state(runtime,eif_framework_root_api(prepared->source.api,NULL),prepared->source.mod,prepared->source.game,prepared->source.game_size);
  if(host==EIF_RETURN_INSIDE){*result=EIF_FRO_INSIDE_FUNNEL;return EIF_FROR_FUNNEL_INFLIGHT;}
  if(host==EIF_RETURN_UNCERTAIN){*result=EIF_FRO_UNCERTAIN;return EIF_FROR_FUNNEL_UNCERTAIN;}
  if(host!=EIF_RETURN_RETURNED)return EIF_FROR_FUNNEL_BINDING;}

 if(ern_active){*result=EIF_FRO_INSIDE_FUNNEL;return EIF_FROR_FUNNEL_TLS;}
 if(!ern_effect_thread_current((ErnRuntime*)runtime))return EIF_FROR_FUNNEL_THREAD;
 if(InterlockedCompareExchange((volatile LONG*)&runtime->uncertain,0,0)){*result=EIF_FRO_UNCERTAIN;return EIF_FROR_FUNNEL_UNCERTAIN;}
 if(InterlockedCompareExchange((volatile LONG*)&runtime->inflight,0,0)!=0){*result=EIF_FRO_INSIDE_FUNNEL;return EIF_FROR_FUNNEL_INFLIGHT;}
 if(!(scope=runtime->scope)||scope->phase==ERA_UNCERTAIN||scope->phase!=ERA_APPLICATION_RETURNED||scope->thread!=ERN_EFFECT_THREAD(runtime))return EIF_FROR_FUNNEL_SCOPE;
 if(scope->request.caller_return_rva!=0x10a269c||scope->request.requested_selector!=3||scope->request.publish_flag!=1||
    !scope->request.session_ready||scope->request.thread!=id->thread||scope->plan.publish_flag!=1||scope->plan.publish_selector!=scope->plan.selector)return EIF_FROR_FUNNEL_BINDING;
 if(eif_dc_scope_binding(scope,id,prepared)!=EIF_DCR_NONE)return EIF_FROR_FUNNEL_BINDING;
 return EIF_FROR_NONE;
}
/* exact committed registration: the published record and the semantic retirement belong to THIS state/handle/registration/member/epoch */
static unsigned eif_fro_committed(const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,EifDepartedRegistration* copy)
{
 const InventoryMembershipRegistry* registry=cand_registry();const InventoryRegistryEntry* entry;const EifDepartedRegistration* d;
 if(id->registry!=registry||registry->retired||id->handle.index>=IMR_CAPACITY||id->state!=&CAND_SLOT)return EIF_FROR_IDENTITY;
 if(registry->thread!=id->thread||id->handle.session!=registry->session||id->handle.incarnation!=registry->incarnation||id->handle.owner!=registry->owner.binding.owner)return EIF_FROR_IDENTITY;
 entry=&registry->entries[id->handle.index];
 if(!entry->used||entry->serial!=id->handle.serial||entry->state!=id->state||entry->registration!=id->registration||id->state->registration!=id->registration||id->state->phase!=EXTRA_BOUND)return EIF_FROR_IDENTITY;
 if(!eif_state_retired(registry,id->state))return EIF_FROR_NOT_COMMITTED;
 d=&eif_departed[id->handle.index];if(!InterlockedCompareExchange((volatile LONG*)&d->committed,0,0))return EIF_FROR_NOT_COMMITTED;
 if(d->registry!=registry||d->state!=id->state||d->registration!=id->registration||!imr_handle_equal(d->handle,id->handle)||d->member!=id->member||d->selector!=entry->selector||
    d->epoch!=prepared->source.epoch||(d->kind!=MDR_DETACHED&&d->kind!=MDR_DESTROYED))return EIF_FROR_RECORD;
 *copy=*d;return EIF_FROR_NONE;
}
static unsigned eif_fro_source(const EifOwnerCaptureContext* p)
{
 const ExtraPlatformReader* current=&cand_session.runtime.platform;const AsrConfig* c=&p->source;
 return current->api==cand_api&&current->mod==cand_mod&&c->api==current->api&&c->mod==current->mod&&
  c->game==current->game&&c->game_size==current->game_size&&c->exe==current->exe&&c->exe_size==current->exe_size&&
  c->epoch_cell==&cand_session.epoch_cell&&c->epoch==current->epoch&&c->epoch==cand_session.epoch_cell&&
  c->requested==0&&c->actor==p->owner.binding.owner&&c->inventory_manager==p->owner.binding.manager&&c->record==hic.lifetime.record&&
  c->max_calls&&c->max_calls<=EIF_OC_MAX_CALLS&&c->max_bytes&&c->max_bytes<=EIF_OC_MAX_BYTES&&
  p->state_slot==(void* volatile*)&ro_original_state&&p->apply_slot==(void* volatile*)&extra_select_original;
}
static unsigned eif_fresh_release_observation(const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,const ErnRuntime* runtime,
 EifFreshReleaseObservation* out,EifFreshReleaseReport* report)
{
 const InventoryMembershipRegistry* registry=cand_registry();const ExtraPlatformReader* platform=&cand_session.runtime.platform;
 EifDcScope scope_before;EifDepartedRegistration record,record2;EifOcContext start,end;EifFroCounts before,after;EdoFacts facts;EdoDiag edo_d;EmdObservation obs;
 unsigned why,result,kind,rr;
 if(report)memset(report,0,sizeof *report);
 if(out)memset(out,0,sizeof *out);
 if(!id||!prepared||!out)return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_ARGUMENT);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId())return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_THREAD);
 if(!eif_fro_source(prepared))return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_PREPARED);
 if((why=eif_fro_committed(id,prepared,&record))!=EIF_FROR_NONE)return eif_fro_result(report,EIF_FRO_REFUSED,why);
 if(!imr_handle_equal(prepared->handle,id->handle)||prepared->registration!=id->registration||prepared->member_entity!=id->member||
    prepared->source.epoch_cell!=&cand_session.epoch_cell)return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_PREPARED);
 if((why=eif_fro_funnel(runtime,id,prepared,&result))!=EIF_FROR_NONE)return eif_fro_result(report,result,why);
 eif_dc_scope_copy(runtime->scope,&scope_before);
 /* closed state first: five consumers closed for exactly this registration, plus the history guard CLOSED bit. BUSY intervals are COUNTED below, not refused. */
 rr=eif_fro_closed(id,&result);
 if(rr==EIF_DCR_CLOSE_HISTORY)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_HISTORY);
 if(rr==EIF_DCR_CLOSE_ROW)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_ROW);
 if(rr==EIF_DCR_CLOSE_EXIT)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_EXIT);
 if(rr==EIF_DCR_CLOSE_PRESENTER)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_PRESENTER);
 if(rr==EIF_DCR_CLOSE_ACTIVE)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_ACTIVE);
 if(!(hrg_state(&hic_readers)&HRG_CLOSED))return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_CLOSE_GUARD);
 if(eif_fro_terminal())return eif_fro_result(report,EIF_FRO_UNCERTAIN,EIF_FROR_TERMINAL);
 eif_fro_counts(&before);if(report)report->counts=before;
 if(before.actions||before.borrowers||!hrg_drained(&hic_readers)||!cpr_drained(&cand_presenter_readers))return eif_fro_result(report,EIF_FRO_BUSY,EIF_FROR_COUNTERS_DRIFT);
 /* FRESH independent departure observation inside this call, bracketed by the semantic SDK session/module/mission context */
 if(!eif_oc_sample(platform,&start)||eif_oc_context_reason(platform,&start,&start)!=EIF_OCR_NONE)return eif_fro_result(report,EIF_FRO_UNCERTAIN,EIF_FROR_CONTEXT);
 memset(&facts,0,sizeof facts);
 {int observed=edo_capture_diag(&prepared->source,&prepared->owner,&prepared->member,&facts,&edo_d);
  if(report){report->edo_stage=edo_d.stage;report->edo_sub=edo_d.sub;report->edo_asr_reason=edo_d.asr_reason;report->edo_phase_calls=edo_d.phase_calls;report->edo_phase_bytes=edo_d.phase_bytes;
   report->edo_total_calls=edo_d.total_calls;report->edo_total_bytes=edo_d.total_bytes;report->edo_complete=edo_d.complete;}
  if(!observed)return eif_fro_result(report,EIF_FRO_UNKNOWN,EIF_FROR_READ_UNKNOWN);}   /* a failed or partial read is unknown, never departure */
 kind=facts.member.kind;
 if(report){report->kind=kind;report->observed_generation=facts.member.observed_generation;report->reads=facts.reads;report->bytes=facts.bytes;}
 if(kind==MDR_PRESENT)return eif_fro_result(report,EIF_FRO_PRESENT,EIF_FROR_PRESENT);
 if(kind!=MDR_DETACHED&&kind!=MDR_DESTROYED)return eif_fro_result(report,EIF_FRO_UNKNOWN,EIF_FROR_KIND);
 /* final re-verification after ALL reads: context, owner thread, committed record, funnel, closures and every counter exactly as first observed */
 if(!eif_fro_source(prepared))return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_DRIFT);
 if(!eif_oc_sample(platform,&end)||eif_oc_context_reason(platform,&start,&end)!=EIF_OCR_NONE)return eif_fro_result(report,EIF_FRO_UNCERTAIN,EIF_FROR_CONTEXT);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId())return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_DRIFT);
 if(eif_fro_committed(id,prepared,&record2)!=EIF_FROR_NONE||record.commit_serial!=record2.commit_serial||record.kind!=record2.kind)return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_DRIFT);
 if(eif_fro_funnel(runtime,id,prepared,&result)!=EIF_FROR_NONE)return eif_fro_result(report,result,EIF_FROR_DRIFT);
 if(!eif_dc_scope_same(&scope_before,runtime->scope))return eif_fro_result(report,EIF_FRO_REFUSED,EIF_FROR_DRIFT);
 rr=eif_fro_closed(id,&result);if(rr!=EIF_DCR_NONE&&rr!=EIF_DCR_BUSY_ROW&&rr!=EIF_DCR_BUSY_EXIT&&rr!=EIF_DCR_BUSY_PRESENTER)return eif_fro_result(report,EIF_FRO_NOT_CLOSED,EIF_FROR_DRIFT);
 if(!(hrg_state(&hic_readers)&HRG_CLOSED)||eif_fro_terminal())return eif_fro_result(report,EIF_FRO_UNCERTAIN,EIF_FROR_DRIFT);
 eif_fro_counts(&after);if(report)report->counts=after;
 if(after.actions||after.borrowers||!hrg_drained(&hic_readers)||!cpr_drained(&cand_presenter_readers)||!eif_fro_counts_equal(&before,&after))return eif_fro_result(report,EIF_FRO_UNCERTAIN,EIF_FROR_COUNTERS_DRIFT);
 /* typed observation from the FRESH facts only */
 memset(&obs,0,sizeof obs);
 obs.owner=facts.actor.actor;obs.outstanding_actions=after.actions;obs.resident_borrowers=after.borrowers;
 if(kind==MDR_DETACHED){obs.member=facts.member.live.instance;obs.member_alive=1;obs.member_parent=facts.member.live.parent;obs.parent_read=1;}
 else{obs.member_alive=0;obs.member_dead_proven=1;}   /* generation evidence: the reader produced DESTROYED only after reading a different generation */
 /* cross-check with the existing membership classifier (never a copy): the fresh facts must classify to the same departure */
 {EmdDeparture how=emd_classify(&CAND_SLOT,&obs);unsigned want=kind==MDR_DETACHED?(unsigned)EMD_DETACHED:(unsigned)EMD_DESTROYED;
  if(report)report->classified=(unsigned)how;
  if((unsigned)how!=want)return eif_fro_result(report,EIF_FRO_UNKNOWN,EIF_FROR_CLASSIFY);}
 out->observation=obs;out->valid=1;out->kind=kind;out->registry=registry;out->state=id->state;out->handle=id->handle;out->registration=id->registration;out->epoch=record.epoch;
 out->member=id->member;out->commit_serial=record.commit_serial;
 return eif_fro_result(report,EIF_FRO_FRESH,EIF_FROR_NONE);
}
#endif
