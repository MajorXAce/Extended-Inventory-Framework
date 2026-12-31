/* OFFLINE policy/identity core. Never reads or writes native history or authorizes effects.
 * Caller supplies a validated completed departure and per-context current eligibility.
 * Single owner thread; history storage must not outlive its owner/session registry. */
#ifndef EIF_INVENTORY_HISTORY_H
#define EIF_INVENTORY_HISTORY_H
/* Native mode/request0 is valid; it is not a remembered weapon/entity identity.
 * All owner, provenance, serial and publication checks remain independent. */
#include "inventory_membership_registry.h"
enum {IH_RECENT=1,IH_WEAPON=2,IH_DISPLAY=1,IH_RETURN=2,IH_INPUT=4};
typedef struct InventoryHistoryRef {uint32_t selector;unsigned extra;InventorySlotHandle handle;uint64_t registration;} InventoryHistoryRef;
/* A released data association is absent, not evidence against another native
 * history field. Unknown, replaced or corrupt associations do not qualify. */
static inline int ih_ref_departed(const InventoryMembershipRegistry* registry,const InventoryHistoryRef* ref)
{
 const InventoryRegistryEntry* entry;
 if(!registry||registry->retired||!ref||!ref->extra||ref->handle.index>=IMR_CAPACITY||
    ref->handle.session!=registry->session||ref->handle.incarnation!=registry->incarnation||
    ref->handle.owner!=registry->owner.binding.owner)return 0;
 entry=&registry->entries[ref->handle.index];
 return !entry->used&&entry->serial==ref->handle.serial&&entry->selector==ref->selector&&
    entry->registration==ref->registration&&entry->state&&entry->state->phase==EXTRA_EMPTY&&
    entry->state->registration==ref->registration;
}
typedef struct InventoryHistory {
 unsigned initialized,thread;uint32_t owner;uint64_t session;InventoryHistoryRef recent,weapon;
} InventoryHistory;
static inline int ih_context(const InventoryHistory* h,unsigned thread,uint32_t owner,uint64_t session)
{return h&&h->initialized&&thread==h->thread&&owner==h->owner&&session==h->session;}
static inline int ih_init(InventoryHistory* h,unsigned thread,uint32_t owner,uint64_t session,uint32_t recent,uint32_t weapon)
{
 InventoryHistory value={0};
 if(!h||h->initialized||!thread||!owner||!session||recent<1||recent>4||weapon<1||weapon>3)return 0;
 value.initialized=1;value.thread=thread;value.owner=owner;value.session=session;
 value.recent.selector=recent;value.weapon.selector=weapon;*h=value;return 1;
}
/* A call-local native view: no persistent stock mirror and no registration
 * inferred from a selector. Only an already assigned exact extra survives. */
static inline int ih_native_view(const InventoryHistory* provenance,unsigned thread,uint32_t owner,uint64_t session,
 uint32_t recent,uint32_t weapon,InventoryHistory* output)
{
 InventoryHistory view;
 if(!output||!ih_context(provenance,thread,owner,session))return 0;
 view=*provenance;
 if(!view.recent.extra||view.recent.selector!=recent){view.recent=(InventoryHistoryRef){0};view.recent.selector=recent;}
 if(!view.weapon.extra||view.weapon.selector!=weapon){view.weapon=(InventoryHistoryRef){0};view.weapon.selector=weapon;}
 *output=view;return 1;
}
/* Persistent storage is extra provenance only. Non-extra words stay native. */
static inline int ih_save_extras(InventoryHistory* provenance,const InventoryHistory* view)
{
 if(!view||!ih_context(provenance,view->thread,view->owner,view->session))return 0;
 provenance->recent=view->recent.extra?view->recent:(InventoryHistoryRef){0};
 provenance->weapon=view->weapon.extra?view->weapon:(InventoryHistoryRef){0};return 1;
}
static inline int ih_extra_reference(const InventoryHistory* h,unsigned thread,
 const InventoryMembershipRegistry* registry,const InventorySlotHandle* handle,
 const ExtraSlotEvidence* current,uint32_t selector,InventoryHistoryRef* output)
{
 InventoryMemberQuery query={0};InventoryMemberResult result={0};InventoryHistoryRef value={0};
 if(!h||!h->initialized||thread!=h->thread||!handle||!output||selector<IMR_FIRST_EXTRA_SELECTOR)return 0;
 query.use=IMR_OWNED;query.owner=h->owner;query.selector=selector;query.thread=thread;query.session_ready=1;query.session=h->session;
 if(imr_lookup(registry,&query,handle,current,&result)!=IMR_MEMBER)return 0;
 value.selector=selector;value.extra=1;value.handle=result.handle;value.registration=result.member_registration;*output=value;return 1;
}
/* Class flags apply only to extras. Native eligibility remains recent1..4/weapon1..3.
 * Reference comes from ih_extra_reference at the caller's validated boundary.
 * No current/held/native history fields are altered by this observation. */
static inline int ih_record_departure(InventoryHistory* h,unsigned thread,uint32_t owner,uint64_t session,
 uint32_t outgoing,uint32_t incoming,const InventoryHistoryRef* extra,unsigned class_flags)
{
 InventoryHistoryRef ref={0};unsigned eligible=0;
 if(!ih_context(h,thread,owner,session)||outgoing==UINT32_MAX||incoming==UINT32_MAX||(class_flags&~3u))return 0;
 if(outgoing==incoming)return 1;
 if(outgoing>=1&&outgoing<=4){ref.selector=outgoing;eligible=IH_RECENT|(outgoing<=3?IH_WEAPON:0);}
 else if(outgoing>=IMR_FIRST_EXTRA_SELECTOR){
  if(!extra||!extra->extra||extra->selector!=outgoing||!extra->registration||extra->handle.owner!=owner||extra->handle.session!=session||!extra->handle.incarnation||!extra->handle.serial)return 0;
  ref=*extra;eligible=class_flags;
 }
 /* Other native temporary/reserved modes do not replace weapon memories. */
 if(eligible&IH_RECENT)h->recent=ref;
 if(eligible&IH_WEAPON)h->weapon=ref;
 return 1;
}
/* Current consumer policy is explicit; registration alone grants no input permission.
 * On IMR_NATIVE, only selector is returned; native member resolution remains platform-owned. */
static inline unsigned ih_resolve(const InventoryHistory* h,unsigned thread,uint32_t owner,uint64_t session,
 unsigned which,unsigned purpose,unsigned allowed,const InventoryMembershipRegistry* registry,
 const ExtraSlotEvidence* current,InventoryHistoryRef* reference,InventoryMemberResult* member)
{
 InventoryHistoryRef ref;InventoryMemberQuery query={0};InventoryMemberResult result={0};
 if(!ih_context(h,thread,owner,session)||!reference||!member||(which!=IH_RECENT&&which!=IH_WEAPON)||
  (purpose!=IH_DISPLAY&&purpose!=IH_RETURN&&purpose!=IH_INPUT))return IMR_REFUSE;
 ref=which==IH_RECENT?h->recent:h->weapon;
 if(!ref.extra){
  if(ref.selector<1||ref.selector>(which==IH_RECENT?4u:3u))return IMR_REFUSE;
  *reference=ref;return IMR_NATIVE;
 }
 if(!(allowed&purpose))return IMR_REFUSE;
 query.use=IMR_OWNED;query.owner=owner;query.selector=ref.selector;query.thread=thread;query.session_ready=1;query.session=session;
 if(imr_lookup(registry,&query,&ref.handle,current,&result)!=IMR_MEMBER||result.member_registration!=ref.registration)return IMR_REFUSE;
 *reference=ref;*member=result;return IMR_MEMBER;
}
/* Native scalar is an observed history selector, not current selected mode.
 * A mismatch requires explicit native-history reconciliation; never override it
 * silently with an old framework reference or reinterpret a reused extra. */
static inline unsigned ih_resolve_native_history(const InventoryHistory* h,unsigned thread,uint32_t owner,uint64_t session,
 unsigned which,uint32_t native_selector,unsigned purpose,unsigned allowed,const InventoryMembershipRegistry* registry,
 const ExtraSlotEvidence* current,InventoryHistoryRef* reference,InventoryMemberResult* member)
{
 const InventoryHistoryRef* saved;
 if(!ih_context(h,thread,owner,session)||(which!=IH_RECENT&&which!=IH_WEAPON))return IMR_REFUSE;
 saved=which==IH_RECENT?&h->recent:&h->weapon;
 if(native_selector!=saved->selector)return IMR_REFUSE;
 return ih_resolve(h,thread,owner,session,which,purpose,allowed,registry,current,reference,member);
}
static inline int ih_retire(InventoryHistory* h,unsigned thread)
{if(!h||!h->initialized||h->thread!=thread)return 0;h->initialized=0;return 1;}
#endif
