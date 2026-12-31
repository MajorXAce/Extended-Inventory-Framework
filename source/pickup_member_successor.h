/* Owner-local metadata composition after normal native pickup bound a successor.
 * It registers new resident presentation storage; never rebinds the weapon,
 * publishes, enables a consumer, resets old storage or makes native calls. */
#ifndef EIF_PICKUP_MEMBER_SUCCESSOR_H
#define EIF_PICKUP_MEMBER_SUCCESSOR_H
#include "native_pickup_generation_commit.h"
#include "member_presentation.h"
enum {PMS_REFUSED=0,PMS_REGISTERED,PMS_RETAINED};
static inline unsigned pms_bind_successor(NativePickupPlatform* p,const MemberPresentation* prior,
 MemberPresentation* next,const ExtraSelectionEntry* transition,const EmdLedger* ledger,
 const EmdReceipt* receipt,const ExtraSlotEvidence* current)
{
 const NppGenerationOutput* committed;const MemberPresentationSession* session;
 const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* ended;
 if(!p||!prior||!next||next==prior||!transition||!ledger||!receipt||!current||
    !npg_bound(p)||p->generation.registry||!p->generation.commits)return PMS_REFUSED;
 session=prior->session;
 if(!session||!session->bound||atomic_load(&session->shutdown)||!(registry=session->registry)||
    registry->retired||GetCurrentThreadId()!=session->thread||prior->thread!=session->thread||
    !prior->initialized||!prior->bound_once||!atomic_load(&prior->retired)||
    atomic_load(&prior->ready)||atomic_load(&prior->blocked)||next->initialized||next->bound_once||
    transition->thread!=session->thread||transition->active)return PMS_REFUSED;
 committed=&p->generation.previous;
 if(!ledger->releases||!ledger->consumed||ledger->uncertain||!receipt->valid||
    !emd_receipt_equal(receipt,&ledger->last)||!emd_receipt_equal(receipt,&committed->released)||
    !imr_handle_equal(prior->handle,committed->handle)||
    committed->commit!=p->generation.commits||committed->target!=&p->runtime->extra||
    prior->registration!=receipt->registration||prior->epoch!=session->epoch||
    prior->owner!=receipt->owner||prior->selector!=receipt->selector||
    receipt->index!=prior->handle.index||receipt->serial!=prior->handle.serial||
    receipt->session!=prior->handle.session||receipt->incarnation!=prior->handle.incarnation||
    receipt->owner!=prior->handle.owner||receipt->member!=committed->member.entity||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||
    p->runtime->extra.registration!=committed->next_registration||
    p->runtime->adapter.token!=committed->next_token||
    !entity_instance_same_lifetime(&registry->owner.instance,&committed->owner.instance)||
    !snapshot_binding_equal(&registry->owner.binding,&committed->owner.binding)||
    session->epoch!=p->context.session||session->owner!=p->context.owner||
    registry->session!=prior->handle.session||registry->incarnation!=prior->handle.incarnation||
    prior->handle.index>=IMR_CAPACITY)return PMS_REFUSED;
 ended=&registry->entries[prior->handle.index];
 if(ended->used&&ended->serial==prior->handle.serial)return PMS_REFUSED;
 /* All admission above is read-only. mp_init/mp_bind own once-only construction;
  * a failed attempt retains that new record and must never be retried/reset. */
 if(!mp_init(next,session,session->thread,prior->selector,prior->publication.max_age_limit))return PMS_RETAINED;
 if(!mp_bind(next,&p->runtime->extra,transition,current))return PMS_RETAINED;
 return PMS_REGISTERED;
}
#endif
