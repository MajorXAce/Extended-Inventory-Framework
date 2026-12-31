/* One owner slot's current presentation pointer. Every referenced record stays
 * resident forever under MemberPresentation's contract. This is metadata only;
 * a successful switch neither opens readers nor publishes/arms/native-selects. */
#ifndef EIF_MEMBER_CURRENT_REFERENCE_H
#define EIF_MEMBER_CURRENT_REFERENCE_H
#include "current_presenter_readers.h"
#include "extra_membership_release.h"
enum {MCR_REFUSED=0,MCR_SWITCHED,MCR_BUSY};
static inline MemberPresentation* mcr_load(MemberPresentation* volatile* location)
{return location?(MemberPresentation*)InterlockedCompareExchangePointer((PVOID volatile*)location,NULL,NULL):NULL;}
static inline unsigned mcr_switch(MemberPresentation* volatile* location,MemberPresentation* prior,
 MemberPresentation* next,const CurrentPresenterReaders* readers,const EmdLedger* ledger,
 const EmdReceipt* receipt,const ExtraSlotEvidence* current)
{
 const MemberPresentationSession* session;const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* entry;
 InventoryMemberQuery query={0};InventoryMemberResult result={0};
 if(!location||!prior||!next||next==prior||!readers||!ledger||!receipt||!current||mcr_load(location)!=prior||
    !(session=prior->session)||session!=next->session||!session->bound||
    GetCurrentThreadId()!=session->thread||atomic_load(&session->shutdown)||
    !(registry=session->registry)||registry->retired||registry->thread!=session->thread||
    !prior->bound_once||!atomic_load(&prior->retired)||atomic_load(&prior->ready)||atomic_load(&prior->blocked)||
    !next->bound_once||atomic_load(&next->ready)||atomic_load(&next->retired)||atomic_load(&next->blocked)||
    prior->thread!=session->thread||next->thread!=session->thread||prior->selector!=next->selector||
    next->handle.serial<=prior->handle.serial||prior->handle.index>=IMR_CAPACITY||next->handle.index>=IMR_CAPACITY||
    prior->handle.session!=registry->session||next->handle.session!=registry->session||
    prior->handle.incarnation!=registry->incarnation||next->handle.incarnation!=registry->incarnation||
    prior->owner!=session->owner||next->owner!=session->owner||
    prior->epoch!=session->epoch||next->epoch!=session->epoch||
    !ledger->releases||!ledger->consumed||ledger->uncertain||!receipt->valid||!emd_receipt_equal(receipt,&ledger->last)||
    receipt->session!=prior->handle.session||receipt->incarnation!=prior->handle.incarnation||
    receipt->index!=prior->handle.index||receipt->serial!=prior->handle.serial||receipt->owner!=prior->handle.owner||
    receipt->registration!=prior->registration||receipt->selector!=prior->selector||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||
    readers->owner_thread!=session->thread||InterlockedCompareExchange((volatile LONG*)&readers->terminal,0,0))return MCR_REFUSED;
 if(!cpr_drained(readers))return MCR_BUSY;
 if(readers->lifecycle!=prior||readers->epoch!=prior->epoch||readers->registration!=prior->registration||readers->owner!=prior->owner)return MCR_REFUSED;
 entry=&registry->entries[prior->handle.index];if(entry->used&&entry->serial==prior->handle.serial)return MCR_REFUSED;
 entry=&registry->entries[next->handle.index];
 if(!entry->used||entry->serial!=next->handle.serial||entry->registration!=next->registration||
    !entry->state||!entry->transition||entry->transition->active)return MCR_REFUSED;
 query.use=IMR_OWNED;query.selector=next->selector;query.owner=session->owner;query.thread=session->thread;
 query.session_ready=1;query.session=session->epoch;
 if(imr_lookup(registry,&query,&next->handle,current,&result)!=IMR_MEMBER||result.member_registration!=next->registration)return MCR_REFUSED;
 /* Only owner writes; foreign guards/readers use atomic loads. No callback,
  * allocation, state reset or consumer open occurs in this publication. */
 return InterlockedCompareExchangePointer((PVOID volatile*)location,next,prior)==prior?MCR_SWITCHED:MCR_REFUSED;
}
#endif
