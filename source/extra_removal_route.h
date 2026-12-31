/* Pure identity plan for the observed expenditure producer. No native effects,
 * caller attestation, retry authority or metadata retirement. The platform must
 * qualify the caller/module and capture fresh state at the effect boundary. */
#ifndef EIF_EXTRA_REMOVAL_ROUTE_H
#define EIF_EXTRA_REMOVAL_ROUTE_H
#include "inventory_membership_registry.h"
enum { ERR_NATIVE=0, ERR_EXTRA=1, ERR_REFUSE=2 };
typedef struct ExtraRemovalRequest {
    uint32_t caller_return_rva, owner, requested_selector, publish_flag, held;
    unsigned thread, session_ready;
    uint64_t session;
} ExtraRemovalRequest;
typedef struct ExtraRemovalPlan {
    uint32_t owner, selector, member, publish_selector, publish_flag;
    uint64_t registration;
    InventorySlotHandle handle;
} ExtraRemovalPlan;
/* NATIVE/REFUSE leave output untouched. EXTRA is an identity-only plan; the
 * existing native application cannot yet consume it. Never alias a stock row. */
static inline unsigned extra_removal_plan(const InventoryMembershipRegistry* registry,
    const ExtraRemovalRequest* request,const InventorySlotHandle* expected,
    const ExtraSlotEvidence* current,ExtraRemovalPlan* output)
{
    InventoryMemberQuery query={0};InventoryMemberResult member={0};ExtraRemovalPlan plan={0};uint32_t selected;
    if(!request)return ERR_REFUSE;
    if(request->caller_return_rva!=0x10a269c||request->requested_selector!=3||request->publish_flag!=1)return ERR_NATIVE;
    if(!current)return ERR_REFUSE;
    selected=binding_u32(current->owner.row+28);
    if(selected<IMR_FIRST_EXTRA_SELECTOR)return ERR_NATIVE;
    if(!output||!expected)return ERR_REFUSE;
    query.use=IMR_SELECTED;query.owner=request->owner;query.selector=selected;query.held=request->held;
    query.thread=request->thread;query.session_ready=request->session_ready;query.session=request->session;
    if(imr_lookup(registry,&query,expected,current,&member)!=IMR_MEMBER)return ERR_REFUSE;
    plan.owner=request->owner;plan.selector=selected;plan.member=member.member;
    plan.publish_selector=selected;plan.publish_flag=request->publish_flag;
    plan.registration=member.member_registration;plan.handle=member.handle;*output=plan;return ERR_EXTRA;
}
#endif
