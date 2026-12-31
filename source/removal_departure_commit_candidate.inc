/* PRIVATE semantic departure commit (161). Included LAST in the owning translation unit. Owner thread only.
 *
 * eif_commit_departure ends the selection authority of ONE registration after the member's PHYSICAL departure was independently observed. It is a semantic transition only:
 * it reclaims nothing, resets nothing, clears no active marker, forces no EMPTY, unregisters nothing, calls no native code and does not wait. All storage (sidecar, evidence, registry entry,
 * presentation lifecycle, coordinator, borrowed pointers, original-variable addresses) stays exactly as it was; a separately qualified retirement/rebind operation owns reclaim.
 *
 * It composes only ACTUAL parts: the 157 pending/terminal query and registry identity (over the sidecar's RETAINED evidence, used as identity input only, never as departure proof), the five local
 * consumer closures that must ALREADY be in force (read-only checks of their retained identities and busy flags), and a FRESH independent departure observation (edo_capture: actor/stock/record and the
 * member-only generation/parent reader, session-bracketed) taken inside this call and never accepted from the caller. PRESENT, unknown, partial or changed observations refuse.
 * The owned removal funnel may still be in flight: its TLS/scope is conserved and is neither inspected nor waited on; foreign callbacks and writers are the closures' business and are checked here.
 * 162: the commit is callable ONLY inside the conserved owned removal funnel, bound to its ACTUAL ErnRuntime/EraScope: exact owned runtime + TLS + owner thread, inflight interval, non-uncertain runtime and
 * ERA_APPLICATION_RETURNED are required, and the scope's registry/full handle/registration/member/owner/manager/source plan are compared against the current registration and the prepared context.
 * Scope/application return is ORDERING evidence only; the fresh independent departure and every 161 closure/final-verification requirement still apply. The scope is revalidated after the reads and just
 * before publication. The enclosing funnel is NOT required to drain; nothing is reclaimed, reset or dropped. There is no scope-free entry and no authorization flag or completion boolean parameter.
 * Nothing is written until every check, including a final re-verification, has passed (no partial mutation). */
#ifndef EIF_REMOVAL_DEPARTURE_COMMIT_CANDIDATE_INC
#define EIF_REMOVAL_DEPARTURE_COMMIT_CANDIDATE_INC
#include "native_survivor_observation.h"   /* ErnRuntime/EraScope/ess_retained: the ACTUAL removal adapter types (162) */
enum {EIF_DC_REFUSED=0,EIF_DC_BUSY,EIF_DC_UNCERTAIN,EIF_DC_PRESENT,EIF_DC_UNKNOWN,EIF_DC_COMMITTED};
enum {
 EIF_DCR_NONE=0,EIF_DCR_ARGUMENT,EIF_DCR_THREAD,EIF_DCR_DUPLICATE,EIF_DCR_IDENTITY,EIF_DCR_PREPARED,EIF_DCR_PENDING,EIF_DCR_TERMINAL,
 EIF_DCR_CLOSE_HISTORY,EIF_DCR_CLOSE_ROW,EIF_DCR_CLOSE_EXIT,EIF_DCR_CLOSE_PRESENTER,EIF_DCR_CLOSE_ACTIVE,
 EIF_DCR_BUSY_ROW,EIF_DCR_BUSY_EXIT,EIF_DCR_BUSY_PRESENTER,EIF_DCR_PRESENT,EIF_DCR_UNKNOWN,EIF_DCR_CONTEXT,EIF_DCR_FINAL,
 EIF_DCR_SCOPE_MISSING,EIF_DCR_SCOPE_TLS,EIF_DCR_SCOPE_UNCERTAIN,EIF_DCR_SCOPE_INFLIGHT,EIF_DCR_SCOPE_PHASE,EIF_DCR_SCOPE_BINDING,EIF_DCR_SCOPE_DRIFT,EIF_DCR_PREPARED_BINDING
};
typedef struct EifDepartureCommitReport {unsigned result,reason,kind,observed_generation,reads,bytes;EifPreflightReport pending;
 unsigned edo_stage,edo_sub,edo_asr_reason,edo_phase_calls,edo_phase_bytes,edo_total_calls,edo_total_bytes,edo_complete;   /* 172: attribution of an edo_capture failure; diagnostics only */
} EifDepartureCommitReport;
static unsigned eif_dc_result(EifDepartureCommitReport* r,unsigned result,unsigned reason){if(r){r->result=result;r->reason=reason;}return result;}
/* ---- owned removal scope (actual ErnRuntime / EraScope) ---- */
/* Semantic snapshot of the scope's immutable identity; compared FIELD BY FIELD (never whole-struct, so padding cannot matter). */
typedef struct EifDcScope {const EraScope* scope;const InventoryMembershipRegistry* registry;ExtraRemovalRequest request;ExtraRemovalPlan plan;void* manager;unsigned thread;} EifDcScope;
static void eif_dc_scope_copy(const EraScope* s,EifDcScope* o)
{memset(o,0,sizeof *o);o->scope=s;o->registry=s->registry;o->request=s->request;o->plan=s->plan;o->manager=s->manager;o->thread=s->thread;}
static int eif_dc_scope_same(const EifDcScope* a,const EraScope* s)
{
 return a->scope==s&&a->registry==s->registry&&a->manager==s->manager&&a->thread==s->thread&&
  a->request.caller_return_rva==s->request.caller_return_rva&&a->request.owner==s->request.owner&&a->request.requested_selector==s->request.requested_selector&&
  a->request.publish_flag==s->request.publish_flag&&a->request.held==s->request.held&&a->request.thread==s->request.thread&&a->request.session_ready==s->request.session_ready&&a->request.session==s->request.session&&
  a->plan.owner==s->plan.owner&&a->plan.selector==s->plan.selector&&a->plan.member==s->plan.member&&a->plan.publish_selector==s->plan.publish_selector&&a->plan.publish_flag==s->plan.publish_flag&&
  a->plan.registration==s->plan.registration&&imr_handle_equal(a->plan.handle,s->plan.handle);
}
/* The conserved scope must be the CURRENT one: this thread's TLS runtime, inside its inflight interval, not uncertain, exact original application already returned. 0 = acceptable. */
static unsigned eif_dc_scope_live(const ErnRuntime* runtime,const EraScope** scope_out)
{
 const EraScope* scope;
 if(!runtime)return EIF_DCR_SCOPE_MISSING;
 if(ern_active!=runtime||!ern_effect_thread_current((ErnRuntime*)runtime)||!ro_owner_thread())return EIF_DCR_SCOPE_TLS;   /* TLS and thread BEFORE looking through the scope pointer */
 if(InterlockedCompareExchange((volatile LONG*)&runtime->uncertain,0,0))return EIF_DCR_SCOPE_UNCERTAIN;
 if(InterlockedCompareExchange((volatile LONG*)&runtime->inflight,0,0)!=1)return EIF_DCR_SCOPE_INFLIGHT;
 if(!(scope=runtime->scope))return EIF_DCR_SCOPE_MISSING;
 if(scope->phase==ERA_UNCERTAIN)return EIF_DCR_SCOPE_UNCERTAIN;
 if(scope->phase!=ERA_APPLICATION_RETURNED||scope->thread!=ERN_EFFECT_THREAD(runtime))return EIF_DCR_SCOPE_PHASE;
 if(scope->request.caller_return_rva!=0x10a269c||scope->request.requested_selector!=3||scope->request.publish_flag!=1)return EIF_DCR_SCOPE_BINDING;
 *scope_out=scope;return EIF_DCR_NONE;
}
/* Bind the scope to THIS registration and to the prepared 159 context with the existing types' semantic comparisons. */
static unsigned eif_dc_scope_binding(const EraScope* scope,const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared)
{
 const InventoryMembershipRegistry* registry=cand_registry();const InventoryRegistryEntry* entry;
 if(scope->registry!=registry||id->handle.index>=IMR_CAPACITY)return EIF_DCR_SCOPE_BINDING;
 entry=&registry->entries[id->handle.index];
 if(!imr_handle_equal(scope->plan.handle,id->handle)||scope->plan.registration!=id->registration||scope->plan.member!=id->member||
    scope->plan.owner!=registry->owner.binding.owner||scope->plan.owner!=prepared->source.actor||scope->plan.selector!=entry->selector||
    scope->request.owner!=scope->plan.owner||scope->request.session!=registry->session||scope->request.session!=prepared->source.epoch||
    scope->manager!=(void*)(uintptr_t)prepared->owner.binding.manager||scope->manager!=(void*)(uintptr_t)prepared->source.inventory_manager)return EIF_DCR_SCOPE_BINDING;
 /* the prepared context is the SAME retained registration: owner snapshot and member observation compared semantically against the retained sidecar (ess_retained also checks scope/registry/entry/descriptor) */
 if(!entity_instance_same_lifetime(&CAND_SLOT.evidence.owner.instance,&prepared->owner.instance)||!snapshot_binding_equal(&CAND_SLOT.evidence.owner.binding,&prepared->owner.binding)||
    !entity_instance_same_lifetime(&CAND_SLOT.evidence.member,&prepared->member.instance)||memcmp(CAND_SLOT.evidence.descriptor,prepared->member.descriptor,24)||
    prepared->member.parent!=scope->plan.owner||!ess_retained(scope,&prepared->owner,&prepared->member))return EIF_DCR_PREPARED_BINDING;
 return EIF_DCR_NONE;
}
static unsigned eif_dc_scope_result(unsigned why){return why==EIF_DCR_SCOPE_UNCERTAIN?EIF_DC_UNCERTAIN:EIF_DC_REFUSED;}
/* Read-only: are all five local closures in force for exactly this registration, and are their own busy intervals clear? 0 = closed and idle. */
static unsigned eif_dc_closures(const EifPreflightIdentity* id,unsigned* result)
{
 const InventoryMembershipRegistry* registry=cand_registry();unsigned slot=IMR_CAPACITY,i;
 const NativeRowSuspensionIdentity* row=&nsx.suspension;const AerWithdrawalIdentity* exit;
 *result=EIF_DC_REFUSED;
 if(!hic_history_suspended()||hic_removal.registry!=registry||!imr_handle_equal(hic_removal.handle,id->handle)||hic_removal.registration!=id->registration||hic_removal.member!=id->member)return EIF_DCR_CLOSE_HISTORY;
 if(!InterlockedCompareExchange(&nsx.suspended,0,0)||InterlockedCompareExchange(&nsx.enabled,0,0)||row->registry!=registry||row->state!=id->state||!imr_handle_equal(row->handle,id->handle)||
    row->registration!=id->registration||row->member!=id->member)return EIF_DCR_CLOSE_ROW;
 if(InterlockedCompareExchange(&nsx.writer,0,0)){*result=EIF_DC_BUSY;return EIF_DCR_BUSY_ROW;}
 for(i=0;i<ael.runtime.binding.count&&i<IMR_CAPACITY;++i)if(imr_handle_equal(ael.runtime.binding.slots[i].handle,id->handle)){slot=i;break;}
 if(slot==IMR_CAPACITY||!InterlockedCompareExchange(&ael.runtime.withdrawn[slot],0,0))return EIF_DCR_CLOSE_EXIT;
 exit=&ael.runtime.retained[slot];
 if(exit->registry!=registry||exit->state!=id->state||!imr_handle_equal(exit->handle,id->handle)||exit->registration!=id->registration||exit->member!=id->member)return EIF_DCR_CLOSE_EXIT;
 if(ael.runtime.busy){*result=EIF_DC_BUSY;return EIF_DCR_BUSY_EXIT;}
 if(!(cpr_state(&cand_presenter_readers)&CPR_CLOSED)||atomic_load(&cand_presentation.ready))return EIF_DCR_CLOSE_PRESENTER;
 if(!cpr_drained(&cand_presenter_readers)){*result=EIF_DC_BUSY;return EIF_DCR_BUSY_PRESENTER;}
 if(!active_call_native_ready(cand_session.runtime.platform.game,cand_session.runtime.platform.game_size,cand_session.runtime.platform.game+0xfd9d40))return EIF_DCR_CLOSE_ACTIVE;   /* ready = prepared AND disabled */
 return EIF_DCR_NONE;
}
/* Identity and pending/terminal state over the sidecar's RETAINED evidence. That evidence is identity INPUT only: it is the old attached capture and proves nothing about departure. */
static unsigned eif_dc_retained(const EifPreflightIdentity* id,EifDepartureCommitReport* report,unsigned* result)
{
 EifPreflightReport pf;unsigned r;
 *result=EIF_DC_REFUSED;
 if(id->state!=&CAND_SLOT||CAND_SLOT.phase!=EXTRA_BOUND||CAND_SLOT.registration!=id->registration)return EIF_DCR_IDENTITY;
 r=eif_removal_preflight(id,&CAND_SLOT.evidence,EIF_ENCLOSE_NONE,&pf);if(report)report->pending=pf;
 if(r==EIF_PF_REFUSED_IDENTITY)return EIF_DCR_IDENTITY;
 if(r==EIF_PF_BUSY){*result=EIF_DC_BUSY;return EIF_DCR_PENDING;}
 if(r!=EIF_PF_LOCAL_READY){*result=EIF_DC_UNCERTAIN;return EIF_DCR_TERMINAL;}
 return EIF_DCR_NONE;
}
_Static_assert((int)EIF_DEPARTED_DETACHED==(int)MDR_DETACHED&&(int)EIF_DEPARTED_DESTROYED==(int)MDR_DESTROYED,"departed kinds mirror the member reader");

enum {EIF_DT_REFUSED=0,EIF_DT_OK=1,EIF_DT_BUSY=2,EIF_DT_UNCERTAIN=3};
/* Canonical release + a real later registration authorize retiring one old
 * table association. This is not a native departure or consumer handover. */
static unsigned eif_turnover_departure(InventoryMembershipRegistry* registry,unsigned thread,const ErnRuntime* old_runtime,
 const EmdLedger* ledger,const EmdReceipt* receipt,InventorySlotHandle next,ExtraSlotState* state,const ExtraSlotEvidence* current)
{
 const EifDepartedRegistration* d;EifDepartedRegistration saved;const EraScope* scope;const InventoryRegistryEntry* e;
 InventoryMemberQuery query={0};InventoryMemberResult result={0};
 if(!registry||thread!=GetCurrentThreadId()||thread!=registry->thread||!ro_owner_thread()||registry!=cand_registry()||registry->retired||!old_runtime||!ledger||!receipt||!state||!current)return EIF_DT_REFUSED;
 if(ledger->uncertain||InterlockedCompareExchange((volatile LONG*)&old_runtime->uncertain,0,0))return EIF_DT_UNCERTAIN;
 if(ern_active||InterlockedCompareExchange((volatile LONG*)&old_runtime->inflight,0,0))return EIF_DT_BUSY;
 if(!ern_effect_thread_current((ErnRuntime*)old_runtime)||!(scope=old_runtime->scope)||scope->phase==ERA_UNCERTAIN)return EIF_DT_UNCERTAIN;
 if(scope->phase!=ERA_APPLICATION_RETURNED||scope->thread!=thread||scope->registry!=registry||
    scope->request.owner!=registry->owner.binding.owner||scope->request.session!=registry->session||
    scope->request.caller_return_rva!=0x10a269c||scope->request.requested_selector!=3||scope->request.publish_flag!=1)return EIF_DT_REFUSED;
 if(!receipt->valid||!ledger->releases||!emd_receipt_equal(receipt,&ledger->last)||receipt->index>=IMR_CAPACITY||
    receipt->session!=registry->session||receipt->incarnation!=registry->incarnation||receipt->owner!=registry->owner.binding.owner||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED))return EIF_DT_REFUSED;
 d=&eif_departed[receipt->index];
 if(!InterlockedCompareExchange((volatile LONG*)&d->committed,0,0)||d->registry!=registry||!d->state||d->handle.index!=receipt->index||
    d->handle.session!=receipt->session||d->handle.incarnation!=receipt->incarnation||d->handle.owner!=receipt->owner||d->handle.serial!=receipt->serial||
    d->registration!=receipt->registration||d->member!=receipt->member||d->selector!=receipt->selector||d->epoch!=registry->session||
    (d->kind!=EIF_DEPARTED_DETACHED&&d->kind!=EIF_DEPARTED_DESTROYED)||!d->commit_serial||eif_departed_commits==UINT_MAX)return EIF_DT_REFUSED;
 if(d->runtime_identity!=old_runtime||d->scope_identity!=scope||!imr_handle_equal(scope->plan.handle,d->handle)||scope->plan.registration!=d->registration||scope->plan.member!=d->member||scope->plan.selector!=d->selector||
    scope->plan.owner!=receipt->owner||scope->manager!=(void*)(uintptr_t)registry->owner.binding.manager)return EIF_DT_REFUSED;
 e=&registry->entries[receipt->index];
 if(e->serial<receipt->serial||(e->serial==receipt->serial&&(e->used||e->state!=d->state||e->registration!=d->registration||e->selector!=d->selector))||
    (e->serial>receipt->serial&&e->used&&e->state==d->state&&e->registration<=d->registration))return EIF_DT_REFUSED;
 if(next.index>=IMR_CAPACITY||next.serial<=d->handle.serial||state->phase!=EXTRA_BOUND||
    (state==d->state&&state->registration<=d->registration))return EIF_DT_REFUSED;
 e=&registry->entries[next.index];
 if(!e->transition||e->transition->thread!=thread||e->transition->active)return EIF_DT_BUSY;
 query.use=IMR_OWNED;query.thread=thread;query.session=registry->session;query.owner=receipt->owner;query.selector=e->selector;query.session_ready=1;
 if(imr_lookup(registry,&query,&next,current,&result)!=IMR_MEMBER||e->state!=state||result.member_registration!=state->registration||
    result.member!=current->member.entity||!extra_slot_current(state,current)||
    (next.index!=receipt->index&&InterlockedCompareExchange(&eif_departed[next.index].committed,0,0)))return EIF_DT_REFUSED;
 /* Owner-only record readers contain no callbacks/pointer escape. No injected
  * call or failure branch occurs in this by-value publication section. */
 if(InterlockedCompareExchange((volatile LONG*)&old_runtime->uncertain,0,0))return EIF_DT_UNCERTAIN;
 if(ern_active||InterlockedCompareExchange((volatile LONG*)&old_runtime->inflight,0,0))return EIF_DT_BUSY;
 if(old_runtime->scope!=scope||scope->phase!=ERA_APPLICATION_RETURNED||!ro_owner_thread())return EIF_DT_REFUSED;
 saved=*d;eif_departed_previous[receipt->index]=saved;MemoryBarrier();
 InterlockedExchange(&eif_departed_previous[receipt->index].committed,1);
 InterlockedExchange(&eif_departed[receipt->index].committed,0);
 return EIF_DT_OK;
}

static unsigned eif_commit_departure(const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,const ErnRuntime* runtime,EifDepartureCommitReport* report)
{
 const EraScope* scope=NULL;EifDcScope scope0;
 const InventoryMembershipRegistry* registry=cand_registry();const ExtraPlatformReader* platform=&cand_session.runtime.platform;
 EdoFacts facts;EifOcContext start,end;unsigned why,result,index;EifDepartedRegistration record;
 if(report)memset(report,0,sizeof *report);
 if(!id||!prepared)return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_ARGUMENT);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId())return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_THREAD);
 index=id->handle.index;if(index>=IMR_CAPACITY)return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_IDENTITY);
 /* 162: the owned removal scope first, before anything else is read */
 if((why=eif_dc_scope_live(runtime,&scope))!=EIF_DCR_NONE)return eif_dc_result(report,eif_dc_scope_result(why),why);
 eif_dc_scope_copy(scope,&scope0);
 if(eif_departure_slot_blocked(registry,id->state,id->handle,id->registration,id->member)||eif_departed_commits==UINT_MAX)return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_DUPLICATE);
 /* the prepared 159 context names the registration it was captured for; it is an identity EXPECTATION, never evidence of departure */
 if(!imr_handle_equal(prepared->handle,id->handle)||prepared->registration!=id->registration||prepared->member_entity!=id->member||prepared->member.instance.entity!=id->member||
    prepared->source.epoch_cell!=&cand_session.epoch_cell||prepared->source.epoch!=platform->epoch)return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_PREPARED);
 if((why=eif_dc_scope_binding(scope,id,prepared))!=EIF_DCR_NONE)return eif_dc_result(report,EIF_DC_REFUSED,why);
 if((why=eif_dc_retained(id,report,&result))!=EIF_DCR_NONE)return eif_dc_result(report,result,why);
 if((why=eif_dc_closures(id,&result))!=EIF_DCR_NONE)return eif_dc_result(report,result,why);
 /* FRESH independent departure observation inside this call, bracketed by the semantic SDK session/module/mission context */
 if(!eif_oc_sample(platform,&start)||eif_oc_context_reason(platform,&start,&start)!=EIF_OCR_NONE)return eif_dc_result(report,EIF_DC_UNCERTAIN,EIF_DCR_CONTEXT);
 memset(&facts,0,sizeof facts);
 {EdoDiag edo_d;int observed=edo_capture_diag(&prepared->source,&prepared->owner,&prepared->member,&facts,&edo_d);
  if(report){report->edo_stage=edo_d.stage;report->edo_sub=edo_d.sub;report->edo_asr_reason=edo_d.asr_reason;report->edo_phase_calls=edo_d.phase_calls;report->edo_phase_bytes=edo_d.phase_bytes;report->edo_total_calls=edo_d.total_calls;report->edo_total_bytes=edo_d.total_bytes;report->edo_complete=edo_d.complete;}
  if(!observed)return eif_dc_result(report,EIF_DC_UNKNOWN,EIF_DCR_UNKNOWN);}   /* a failed or partial read is unknown, never departure */
 if(report){report->kind=facts.member.kind;report->observed_generation=facts.member.observed_generation;report->reads=facts.reads;report->bytes=facts.bytes;}
 if(facts.member.kind==MDR_PRESENT)return eif_dc_result(report,EIF_DC_PRESENT,EIF_DCR_PRESENT);
 if(facts.member.kind!=MDR_DETACHED&&facts.member.kind!=MDR_DESTROYED)return eif_dc_result(report,EIF_DC_UNKNOWN,EIF_DCR_UNKNOWN);
 /* 162: the owned scope after ALL reads: still this runtime, TLS, inflight, phase and the same immutable identity */
 if((why=eif_dc_scope_live(runtime,&scope))!=EIF_DCR_NONE||!eif_dc_scope_same(&scope0,scope))return eif_dc_result(report,why==EIF_DCR_SCOPE_UNCERTAIN?EIF_DC_UNCERTAIN:EIF_DC_REFUSED,why?why:EIF_DCR_SCOPE_DRIFT);
 /* final re-verification: context unchanged, identity, pending state and every closure still exactly as checked, nothing committed meanwhile */
 if(!eif_oc_sample(platform,&end)||eif_oc_context_reason(platform,&start,&end)!=EIF_OCR_NONE)return eif_dc_result(report,EIF_DC_UNCERTAIN,EIF_DCR_CONTEXT);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId()||eif_departure_slot_blocked(registry,id->state,id->handle,id->registration,id->member)||eif_departed_commits==UINT_MAX)return eif_dc_result(report,EIF_DC_REFUSED,EIF_DCR_FINAL);
 if((why=eif_dc_retained(id,report,&result))!=EIF_DCR_NONE||(why=eif_dc_closures(id,&result))!=EIF_DCR_NONE)return eif_dc_result(report,result==EIF_DC_REFUSED?EIF_DC_REFUSED:result,why?why:EIF_DCR_FINAL);
 /* last look at the scope immediately before publication */
 if((why=eif_dc_scope_live(runtime,&scope))!=EIF_DCR_NONE||!eif_dc_scope_same(&scope0,scope)||eif_dc_scope_binding(scope,id,prepared)!=EIF_DCR_NONE)return eif_dc_result(report,why==EIF_DCR_SCOPE_UNCERTAIN?EIF_DC_UNCERTAIN:EIF_DC_REFUSED,why?why:EIF_DCR_SCOPE_DRIFT);
 /* COMMIT: one write-once record, published last. No other owner object is touched. */
 memset(&record,0,sizeof record);record.registry=registry;record.state=id->state;record.runtime_identity=runtime;record.scope_identity=scope;record.handle=id->handle;record.registration=id->registration;record.epoch=platform->epoch;
 record.selector=registry->entries[index].selector;record.member=id->member;record.kind=facts.member.kind;record.observed_generation=facts.member.observed_generation;record.commit_serial=eif_departed_commits+1;
 eif_departed[index].runtime_identity=record.runtime_identity;eif_departed[index].scope_identity=record.scope_identity;eif_departed[index].registry=record.registry;eif_departed[index].state=record.state;eif_departed[index].handle=record.handle;eif_departed[index].registration=record.registration;eif_departed[index].epoch=record.epoch;
 eif_departed[index].selector=record.selector;eif_departed[index].member=record.member;eif_departed[index].kind=record.kind;eif_departed[index].observed_generation=record.observed_generation;eif_departed[index].commit_serial=record.commit_serial;
 MemoryBarrier();InterlockedExchange(&eif_departed[index].committed,1);++eif_departed_commits;
 return eif_dc_result(report,EIF_DC_COMMITTED,EIF_DCR_NONE);
}
#endif
