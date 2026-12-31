/* Offline post-retirement prepare. Exact mapped origin + current coherent state
 * and one-shot departure ticket, NOT fresh outgoing member lifetime proof.
 * Caller must capture WITHOUT incoming probe; no SDK/native effects here. */
#ifndef EIF_NATIVE_RETIRED_RETURN_PREPARE_H
#define EIF_NATIVE_RETIRED_RETURN_PREPARE_H
#include "native_history_return_adapter.h"
static inline int nrp_begin(NativeTemporaryReturn* r,NativeActionAdapter* d,const NtrRequest* request,
 uint64_t throw_caller,const NscCapture* cap,const InventoryHistory* history,unsigned permissions,unsigned retirement_ready,uint64_t now,uint64_t timeout)
{
 InventoryHistoryRef ref={0};InventoryMemberResult member={0};OtaEndpoint owner={0},current={0},target={0},ticket={0};OtaToken token={0};unsigned thread;
 if(retirement_ready!=1||!r||r->prepared||!d||!d->completed||d->failed||!d->scope.authority||!d->slot||!d->entry||!d->presentation||!request||!cap||!history||!throw_caller||
  request->caller!=throw_caller||request->flags||request->requested!=request->history||request->requested<IMR_FIRST_EXTRA_SELECTOR||
  !nas_identity(&d->scope.identity,&request->identity)||!timeout||timeout>UINT64_MAX-now||
  nsc_outstanding(d->legacy)||d->entry->active||d->slot->active||!extra_slot_current(d->slot,&cap->evidence)||
  !cap->record_known||cap->selected!=5||cap->mode!=5||cap->phase||cap->timer_bits||cap->flag47||
  binding_u32(cap->evidence.owner.row+28)!=5||binding_u32(cap->evidence.owner.row+16)!=0||
  atomic_load(&d->presentation->blocked)||atomic_load(&d->presentation->retired))return 0;
 thread=request->identity.thread;
 if(ih_resolve_native_history(history,thread,request->identity.owner,request->identity.session,IH_RECENT,request->history,IH_RETURN,permissions,
  d->presentation->session->registry,&cap->evidence,&ref,&member)!=IMR_MEMBER||!ref.extra||ref.selector!=request->requested||
  member.member!=d->slot->evidence.member.entity||member.member_registration!=d->slot->registration||
  !ota_native_endpoint(&cap->evidence.owner,5,NULL,&owner))return 0;
 current=d->scope.authority->temporary;
 if(current.kind!=OTA_NATIVE||current.selector!=5||!current.resolved||!ota_owner_equal(&current,&owner)||cap->held!=current.member.entity||
  !ota_extra_endpoint(d->presentation->session->registry,thread,request->requested,&d->presentation->handle,&cap->evidence,&target)||target.selector!=EIF163_EXTRA_SELECTOR||
  !ota_return_target(d->scope.authority,thread,d->scope.authority->return_action,&current,&target,&ticket)||!mp_withdraw(d->presentation,thread))return 0;
 /* Preserve historical transaction identity; no outgoing entity is probed or resurrected. */
 if(!ota_prepare(d->scope.authority,thread,&current,&ticket,OTA_RETURN,d->scope.authority->return_action,now,timeout,&token))return 0;
 r->retired_origin=1;r->departure=d;r->token=token;r->outgoing=current;r->target=ticket;r->registration=d->slot->registration;r->prepared=1;
 if(extra_entry_begin_ready(d->entry,d->slot,&cap->evidence,thread,request->identity.manager,request->identity.owner,target.selector,&r->entry_token,retirement_ready==1)!=EXTRA_ENTRY_ARMED||
  !ota_enter(d->scope.authority,thread,token,now,&current)){(void)ntr_fail(r,thread);return 0;}
 return 1;
}
#endif
