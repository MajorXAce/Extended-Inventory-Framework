/* PRIVATE typed semantic departure state (161). Registration-specific, write-once, storage-retaining.
 *
 * A committed record means: "this exact registration (registry, sidecar object, registration number, full handle, selector, member) has ENDED its selection authority because the member was
 * independently observed departed". It does NOT reclaim, reuse, reset or unregister anything: the ExtraSlotState (including its retained active marker and evidence), the registry entry,
 * the presentation lifecycle, the coordinator and every borrowed pointer stay exactly as they were. A later, separately qualified retirement/rebind operation owns reclaim.
 *
 * The guards ask this table, never "is the owner idle": the selection authority of ONE registration ends, a sibling registration keeps its own.
 * Records are published by native commit. Only exact receipt-qualified owner turnover archives an ended association by value; current and stale authority use full registration identities. No state or consumer is reset. */
#ifndef EIF_DEPARTED_REGISTRATION_H
#define EIF_DEPARTED_REGISTRATION_H
#include "inventory_membership_registry.h"
#include "extra_membership_release.h"
typedef struct EifDepartedRegistration {
 volatile LONG committed;                                   /* published LAST, after every field below */
 const InventoryMembershipRegistry* registry;const ExtraSlotState* state;
 const void* runtime_identity;const void* scope_identity; /* own ErnRuntime/EraScope identities, never game addresses */
 InventorySlotHandle handle;uint64_t registration,epoch;
 uint32_t selector,member,kind,observed_generation;unsigned commit_serial;   /* kind: the independent departure reader's DETACHED/DESTROYED (never PRESENT) */
} EifDepartedRegistration;
static EifDepartedRegistration eif_departed[IMR_CAPACITY];
/* Owner-only by-value history; no borrowed pointer into this archive is exposed.
 * Stale full handles refuse via the current registry even after archive turnover. */
static EifDepartedRegistration eif_departed_previous[IMR_CAPACITY];
static unsigned eif_departed_commits,eif_retired_refusals;
/* Current registration query, not a selector-only effect grant. No callback or
 * SDK call occurs while a table pointer is borrowed. Internal callers are owner-only. */
static int eif_registration_retired(const InventoryMembershipRegistry* registry,const ExtraSlotState* state,
 InventorySlotHandle handle,uint64_t registration,uint32_t member)
{
 const InventoryRegistryEntry* e;const EifDepartedRegistration* previous;
 if(!registry||registry->thread!=GetCurrentThreadId()||!state||registry->retired||handle.index>=IMR_CAPACITY||
    handle.session!=registry->session||handle.incarnation!=registry->incarnation||handle.owner!=registry->owner.binding.owner)return 1;
 e=&registry->entries[handle.index];
 if(!e->used||e->serial!=handle.serial||e->state!=state||e->registration!=registration||state->registration!=registration||
    e->selector<IMR_FIRST_EXTRA_SELECTOR||state->evidence.member.entity!=member||state->evidence.owner.binding.owner!=handle.owner)return 1;
 {const EifDepartedRegistration* d=&eif_departed[handle.index];
  if(InterlockedCompareExchange((volatile LONG*)&d->committed,0,0)&&d->registry==registry&&d->state==state&&
     d->registration==registration&&d->member==member&&imr_handle_equal(d->handle,handle))return 1;}
 previous=&eif_departed_previous[handle.index];
 if(InterlockedCompareExchange((volatile LONG*)&previous->committed,0,0)&&previous->registry==registry&&
    (previous->handle.session!=handle.session||previous->handle.incarnation!=handle.incarnation||handle.serial<=previous->handle.serial))return 1;
 return 0;
}
static int eif_departure_slot_blocked(const InventoryMembershipRegistry* registry,const ExtraSlotState* state,
 InventorySlotHandle handle,uint64_t registration,uint32_t member)
{return eif_registration_retired(registry,state,handle,registration,member)||
 InterlockedCompareExchange(&eif_departed[handle.index].committed,0,0);}
static int eif_state_retired(const InventoryMembershipRegistry* registry,const ExtraSlotState* state)
{
 unsigned i;if(!registry||!state)return 0;if(registry->thread!=GetCurrentThreadId())return 1;
 for(i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* e=&registry->entries[i];
  if(e->used&&e->state==state&&e->registration==state->registration){InventorySlotHandle h={registry->session,registry->incarnation,e->serial,registry->owner.binding.owner,i};
   return eif_registration_retired(registry,state,h,state->registration,state->evidence.member.entity);}}
 if(state->phase==EXTRA_EMPTY&&state->registration)return 1;
 for(i=0;i<IMR_CAPACITY;++i){const EifDepartedRegistration* d=&eif_departed[i];const EifDepartedRegistration* a=&eif_departed_previous[i];
  if((InterlockedCompareExchange((volatile LONG*)&d->committed,0,0)&&d->registry==registry&&d->state==state&&d->registration==state->registration&&d->member==state->evidence.member.entity)||
     (InterlockedCompareExchange((volatile LONG*)&a->committed,0,0)&&a->registry==registry&&a->state==state&&a->registration==state->registration&&a->member==state->evidence.member.entity))return 1;}
 return 0;
}
/* Legacy caller name retained: retired OR unknown own extra selectors refuse.
 * A current registry entry may proceed only to its existing guarded dispatcher. */
static int eif_selector_retired(const InventoryMembershipRegistry* registry,uint32_t selector,uint32_t owner)
{
 unsigned i;if(!registry||selector<IMR_FIRST_EXTRA_SELECTOR)return 0;
 if(registry->thread!=GetCurrentThreadId())return 1;
 if(owner!=registry->owner.binding.owner)return 0;
 for(i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* e=&registry->entries[i];
  if(e->used&&e->selector==selector&&e->state){InventorySlotHandle h={registry->session,registry->incarnation,e->serial,owner,i};
   return eif_departure_slot_blocked(registry,e->state,h,e->registration,e->state->evidence.member.entity);}}
 return 1;
}
/* 175 TYPED DEACTIVATION OF A COMMITTED REGISTRATION.
 * Question it answers: "this exact registration has a committed DETACHED/DESTROYED departure record; may ITS sidecar's active marker now read inactive?"
 * It changes ONLY ExtraSlotState::active (1 -> 0) and nothing else: no release, no EMPTY, no rebind, no entry removal, no consumer reopen, no transition or
 * coordinator write, no lab/permission/host state. The authority is the already-published record; no caller-supplied boolean and no selector-only match exists.
 * Identity chain (every link must hold, else NO write):
 *   owner thread (registry->thread == caller thread == current thread) -> live registry (not retired) -> the FULL handle (session, incarnation, owner, index, serial)
 *   -> the registry entry at handle.index is used, has this serial, names THIS sidecar object, this registration number and an extra selector
 *   -> sidecar BOUND, owner equals the registry owner, member present in its evidence
 *   -> the record at that same index is COMMITTED (published last) and matches registry, sidecar object, registration, full handle, selector, member and the
 *      registry's session epoch, with kind DETACHED or DESTROYED (a PRESENT or unknown outcome is never recorded)
 *   -> the entry's transition is not active (a live transition is a later gate and is never cleared here).
 * A different (sibling, stale or new) registration has a different sidecar object, serial or registration number and therefore no matching record.
 * Provenance: the record comes from eif_commit_departure, i.e. the independent fresh departure observation. This function adds no new native witness and is NOT
 * proof of consumer drain, native cleanup or storage reclaim. Already inactive is reported explicitly and writes nothing. */
enum {EIF_DEPARTED_DETACHED=2,EIF_DEPARTED_DESTROYED=3};   /* equal to MDR_DETACHED / MDR_DESTROYED (asserted in the commit candidate) */
enum {EIF_DEACT_REFUSED=0,EIF_DEACT_DEACTIVATED=1,EIF_DEACT_ALREADY_INACTIVE=2};
enum {EIF_DEACT_R_NONE=0,EIF_DEACT_R_ARGUMENT,EIF_DEACT_R_THREAD,EIF_DEACT_R_REGISTRY,EIF_DEACT_R_HANDLE,EIF_DEACT_R_ENTRY,EIF_DEACT_R_STATE,EIF_DEACT_R_NO_RECORD,EIF_DEACT_R_RECORD_MISMATCH,EIF_DEACT_R_TRANSITION};
typedef struct EifDeactivationReport {unsigned result,reason;} EifDeactivationReport;
static unsigned eif_deactivate_departed(const InventoryMembershipRegistry* registry,unsigned thread,const InventorySlotHandle* handle,ExtraSlotState* state,EifDeactivationReport* report)
{
 const InventoryRegistryEntry* item;const EifDepartedRegistration* d;unsigned reason=EIF_DEACT_R_ARGUMENT;
 if(!registry||!handle||!state)goto refuse;
 reason=EIF_DEACT_R_THREAD;if(thread!=registry->thread||thread!=GetCurrentThreadId())goto refuse;
 reason=EIF_DEACT_R_REGISTRY;if(registry->retired)goto refuse;
 reason=EIF_DEACT_R_HANDLE;if(handle->session!=registry->session||handle->incarnation!=registry->incarnation||handle->owner!=registry->owner.binding.owner||handle->index>=IMR_CAPACITY)goto refuse;
 item=&registry->entries[handle->index];
 reason=EIF_DEACT_R_ENTRY;if(!item->used||item->serial!=handle->serial||item->state!=state||item->registration!=state->registration||item->selector<IMR_FIRST_EXTRA_SELECTOR)goto refuse;
 reason=EIF_DEACT_R_STATE;if(state->phase!=EXTRA_BOUND||state->evidence.owner.binding.owner!=registry->owner.binding.owner||!state->evidence.member.entity)goto refuse;
 d=&eif_departed[handle->index];
 reason=EIF_DEACT_R_NO_RECORD;if(!InterlockedCompareExchange((volatile LONG*)&d->committed,0,0))goto refuse;
 reason=EIF_DEACT_R_RECORD_MISMATCH;
 if(d->registry!=registry||d->state!=state||d->registration!=state->registration||!imr_handle_equal(d->handle,*handle)||d->selector!=item->selector||
    d->member!=state->evidence.member.entity||d->epoch!=registry->session||(d->kind!=EIF_DEPARTED_DETACHED&&d->kind!=EIF_DEPARTED_DESTROYED))goto refuse;
 reason=EIF_DEACT_R_TRANSITION;if(item->transition&&item->transition->active)goto refuse;
 if(report){report->reason=EIF_DEACT_R_NONE;}
 if(!state->active){if(report)report->result=EIF_DEACT_ALREADY_INACTIVE;return EIF_DEACT_ALREADY_INACTIVE;}
 state->active=0;   /* the ONLY write */
 if(report)report->result=EIF_DEACT_DEACTIVATED;
 return EIF_DEACT_DEACTIVATED;
refuse:
 if(report){report->result=EIF_DEACT_REFUSED;report->reason=reason;}
 return EIF_DEACT_REFUSED;
}
enum {EIF_AD_FORWARD=0,EIF_AD_GUARD,EIF_AD_RETIRED_REFUSE};
/* Native weapon-apply disposition for an apply that no outstanding request admitted.
 *  - a retired extra selector is REFUSED (never forwarded into native fixed-slot indexing);
 *  - the single prototype sidecar keeps its exact historical rule unless it is retired;
 *  - every OTHER registered, non-retired sidecar keeps its authority: a sibling that is selected, or marked active, still guards (conservative, explicit; multi-extra is not supported by this prototype);
 *  - everything else is an ordinary native call and is forwarded. */
static unsigned eif_apply_disposition(const InventoryMembershipRegistry* registry,const ExtraSlotState* slot,uint32_t owner,uint32_t selection)
{
 unsigned i;
 if(eif_selector_retired(registry,selection,owner))return EIF_AD_RETIRED_REFUSE;
 for(i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* e=&registry->entries[i];
  if(e->used&&e->state&&!eif_state_retired(registry,e->state)&&e->state->phase!=EXTRA_EMPTY&&
     owner==e->state->evidence.owner.binding.owner&&(selection==e->selector||e->state->active))return EIF_AD_GUARD;}

 if(slot->phase!=EXTRA_EMPTY&&owner==slot->evidence.owner.binding.owner&&!eif_state_retired(registry,slot)&&(selection==EIF163_EXTRA_SELECTOR||slot->active))return EIF_AD_GUARD;
 for(i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* e=&registry->entries[i];
  if(!e->used||!e->state||e->state==slot||eif_state_retired(registry,e->state))continue;
  if(e->state->phase!=EXTRA_EMPTY&&owner==e->state->evidence.owner.binding.owner&&(selection==e->selector||e->state->active))return EIF_AD_GUARD;
 }
 return EIF_AD_FORWARD;
}
#endif
