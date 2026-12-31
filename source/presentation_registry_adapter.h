/* Registry-backed extra-slot presentation adapter. Membership comes from the owner+selector registry;
 * presentation-specific freshness and committed-state requirements remain explicit.
 * No capture, native call, history/UI/stock write or migration of transition authorization. */
#ifndef USS_PRESENTATION_REGISTRY_ADAPTER_H
#define USS_PRESENTATION_REGISTRY_ADAPTER_H
#include "inventory_membership_registry.h"
#include "presentation_member_resolver.h" /* shared compatibility query/result constants */
static inline unsigned presentation_registry_resolve(const InventoryMembershipRegistry* registry,
    const InventorySlotHandle* expected,const ExtraSlotEvidence* current,const PresentationMemberQuery* query,uint32_t* output)
{
    InventoryMemberQuery membership={0};InventoryMemberResult resolved;
    if(!query)return PMR_REFUSE;
    if(query->mode<IMR_FIRST_EXTRA_SELECTOR)return PMR_NATIVE; /* native/reserved selectors stay native */
    if(!registry||!expected||!output||!query->thread||!query->session_ready||!query->epoch||query->selected!=query->mode||
       query->now_tick<query->captured_tick||query->now_tick-query->captured_tick>query->max_age_ticks)return PMR_REFUSE;
    membership.use=IMR_SELECTED;membership.owner=query->owner;membership.selector=query->mode;membership.held=query->held;
    membership.thread=query->thread;membership.session_ready=query->session_ready;membership.session=query->epoch;
    if(imr_lookup(registry,&membership,expected,current,&resolved)!=IMR_MEMBER||resolved.member_registration!=query->registration)return PMR_REFUSE;
    /* The registry incarnation/serial and the member state's registration are different domains. */
    *output=resolved.member;return PMR_EXTRA;
}
#endif
