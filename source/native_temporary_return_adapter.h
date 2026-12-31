/* Offline native5 -> registered-extra9 return composition. No SDK/native calls.
 * Caller must provide freshly captured endpoints and the actual request caller. */
#ifndef USS_NATIVE_TEMPORARY_RETURN_ADAPTER_H
#define USS_NATIVE_TEMPORARY_RETURN_ADAPTER_H
#include "native_action_adapter.h"
typedef struct NtrRequest {NasIdentity identity;uint64_t caller;uint32_t requested,history,flags;} NtrRequest;
typedef struct NativeTemporaryReturn {
 NativeActionAdapter* departure;OtaToken token;OtaEndpoint outgoing,target;
 uint64_t entry_token,registration;unsigned retired_origin,prepared,failed,state_returned,apply_open,apply_finished,waiting,completed;
} NativeTemporaryReturn;
static inline int ntr_fail(NativeTemporaryReturn* r,unsigned thread)
{
 NativeActionAdapter* d;
 if(!r||!r->prepared||r->completed||!(d=r->departure)||thread!=d->scope.identity.thread)return 0;
 mp_guard(d->presentation);(void)ota_interrupt(d->scope.authority,thread,r->token);
 if(d->entry->active&&d->entry->token==r->entry_token){d->entry->interrupted=1;d->entry->active=0;}
 if(d->slot->registration==r->registration)extra_slot_invalidate(d->slot,EXTRA_MANUAL_RESET);
 r->failed=1;return 1;
}
static inline int ntr_begin_policy(NativeTemporaryReturn* r,NativeActionAdapter* d,const NtrRequest* request,
 uint64_t expected_caller,const NscCapture* cap,const EntityInstance* ball,uint64_t now,uint64_t timeout,unsigned native_history)
{
 OtaEndpoint current={0},target={0},ticket={0};OtaToken token={0};unsigned thread;
 if(!r||r->prepared||!d||!d->completed||d->failed||!request||!cap||!ball||!expected_caller||
  request->caller!=expected_caller||request->flags||(native_history?request->history<IMR_FIRST_EXTRA_SELECTOR:(request->history<1||request->history>4))||request->requested!=request->history||
  !nas_identity(&d->scope.identity,&request->identity)||!timeout||timeout>UINT64_MAX-now||
  nsc_outstanding(d->legacy)||d->entry->active||d->slot->active||!extra_slot_current(d->slot,&cap->evidence)||
  !cap->record_known||!cap->evidence.settled||cap->selected!=5||cap->mode!=5||cap->phase||cap->timer_bits||cap->flag47||
  cap->held!=ball->entity||binding_u32(cap->evidence.owner.row+28)!=5||binding_u32(cap->evidence.owner.row+16)!=ball->entity||
  atomic_load(&d->presentation->blocked)||atomic_load(&d->presentation->retired))return 0;
 thread=request->identity.thread;
 if(!ota_native_endpoint(&cap->evidence.owner,5,ball,&current)||
  !ota_extra_endpoint(d->presentation->session->registry,thread,EIF163_EXTRA_SELECTOR,&d->presentation->handle,&cap->evidence,&target)||
  !ota_return_target(d->scope.authority,thread,d->scope.authority->return_action,&current,&target,&ticket))return 0;
 /* Current native adapter remains9-only. Ticket target is kept explicit. */
 if(target.selector!=EIF163_EXTRA_SELECTOR||(native_history&&target.selector!=request->requested)||!mp_withdraw(d->presentation,thread)||
  !ota_prepare(d->scope.authority,thread,&current,&ticket,OTA_RETURN,d->scope.authority->return_action,now,timeout,&token))return 0;
 r->departure=d;r->token=token;r->outgoing=current;r->target=ticket;r->registration=d->slot->registration;r->prepared=1;
 if(extra_entry_begin(d->entry,d->slot,&cap->evidence,thread,request->identity.manager,request->identity.owner,target.selector,&r->entry_token)!=EXTRA_ENTRY_ARMED||
  !ota_enter(d->scope.authority,thread,token,now,&current)){(void)ntr_fail(r,thread);return 0;}
 return 1;
}
/* Legacy caller-rewrite admission retained unchanged for its old diagnostic. */
static inline int ntr_begin(NativeTemporaryReturn* r,NativeActionAdapter* d,const NtrRequest* request,
 uint64_t expected_caller,const NscCapture* cap,const EntityInstance* ball,uint64_t now,uint64_t timeout)
{return ntr_begin_policy(r,d,request,expected_caller,cap,ball,now,timeout,0);}
/* Native state may return before a deferred apply. Neither return alone commits. */
static inline int ntr_wait(NativeTemporaryReturn* r,unsigned thread,uint64_t now)
{
 if(!r||!r->prepared||r->failed||r->completed||thread!=r->departure->scope.identity.thread)return 0;
 if(r->state_returned&&r->apply_finished&&!r->waiting){
  if(!ota_leave(r->departure->scope.authority,thread,r->token,now))return 0;r->waiting=1;
 }
 return 1;
}
static inline int ntr_state_return(NativeTemporaryReturn* r,unsigned thread,uint64_t now)
{
 if(!r||!r->prepared||r->failed||r->state_returned||thread!=r->departure->scope.identity.thread)return 0;
 r->state_returned=1;return ntr_wait(r,thread,now);
}
static inline int ntr_apply_begin(NativeTemporaryReturn* r,const NasIdentity* actual,const NscCapture* cap,
 const EntityInstance* ball,uint64_t now)
{
 NativeActionAdapter* d;OtaEndpoint current={0},target={0};uint32_t magnitude;
 if(!r||!r->prepared||r->failed||r->completed||r->apply_open||r->apply_finished||!actual||!cap||!ball)return 0;
 d=r->departure;magnitude=cap->timer_bits&0x7fffffffu;
 if(!nas_identity(&d->scope.identity,actual)||actual->apply_caller!=d->scope.identity.apply_caller||
  !d->entry->active||d->entry->token!=r->entry_token||d->entry->interrupted||d->slot->registration!=r->registration||
  !extra_slot_current(d->slot,&cap->evidence)||cap->selected!=5||binding_u32(cap->evidence.owner.row+28)!=5||
  cap->held!=ball->entity||binding_u32(cap->evidence.owner.row+16)!=ball->entity||!cap->record_known||cap->mode!=r->target.selector||cap->pending!=r->target.selector||
  cap->phase!=1||!cap->flag47||magnitude>=0x7f800000u||(magnitude&&!(cap->timer_bits&0x80000000u))||
  !ota_native_endpoint(&cap->evidence.owner,5,ball,&current)||!ota_endpoint_equal(&r->outgoing,&current)||
  !ota_extra_endpoint(d->presentation->session->registry,actual->thread,r->target.selector,&d->presentation->handle,&cap->evidence,&target)||!ota_endpoint_equal(&r->target,&target)||
  !ota_live(d->scope.authority,actual->thread,r->token,now))return 0;
 r->apply_open=1;return 1;
}
static inline int ntr_apply_end(NativeTemporaryReturn* r,unsigned thread,uint64_t now)
{
 if(!r||!r->apply_open||r->failed||thread!=r->departure->scope.identity.thread)return 0;
 r->apply_open=0;r->apply_finished=1;return ntr_wait(r,thread,now);
}
static inline int ntr_complete(NativeTemporaryReturn* r,unsigned thread,const NscCapture* cap,uint64_t now)
{
 NativeActionAdapter* d;OtaEndpoint target={0};
 if(!r||!r->prepared||r->failed||r->completed||!r->waiting||r->apply_open||!cap)return 0;
 d=r->departure;
 if(thread!=d->scope.identity.thread||!cap->evidence.settled||!cap->record_known||cap->selected!=r->target.selector||cap->mode!=r->target.selector||cap->phase||cap->timer_bits||cap->flag47||cap->held!=r->target.member.entity||
  !ota_extra_endpoint(d->presentation->session->registry,thread,r->target.selector,&d->presentation->handle,&cap->evidence,&target)||!ota_endpoint_equal(&r->target,&target)||
  !ota_live(d->scope.authority,thread,r->token,now))return 0;
 if(!extra_entry_finish(d->entry,d->slot,&cap->evidence,thread,r->entry_token,cap->selected,cap->held)||
  !ota_commit(d->scope.authority,thread,r->token,now,&r->outgoing,&target)){(void)ntr_fail(r,thread);return 0;}
 r->completed=1;return 1; /* Caller may publish only after independent native admission. */
}
#endif
