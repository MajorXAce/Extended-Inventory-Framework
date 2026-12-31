/* Offline admission for native retirement clearing temporary membership before apply.
 * No SDK/native calls. Producer must supply a coherent fresh capture WITHOUT
 * inventing an outgoing EntityInstance. Old held ID is correlation, not lifetime proof.
 * Does not claim ball destruction or permit effects without the native caller boundary. */
#ifndef USS_NATIVE_CLEARED_RETURN_ADMISSION_H
#define USS_NATIVE_CLEARED_RETURN_ADMISSION_H
#include "native_temporary_return_adapter.h"
static inline int ncr_apply_begin(NativeTemporaryReturn* r,const NasIdentity* actual,
 const NscCapture* cap,uint64_t now)
{
 NativeActionAdapter* d;OtaEndpoint owner={0},target={0};uint32_t magnitude;unsigned shape;
 if(!r||!r->prepared||r->failed||r->completed||r->apply_open||r->apply_finished||!actual||!cap)return 0;
 d=r->departure;if(!d)return 0;magnitude=cap->timer_bits&0x7fffffffu;
 shape=(cap->phase==1&&cap->flag47==1&&magnitude<0x7f800000u&&(!magnitude||(cap->timer_bits&0x80000000u)))||
  (r->retired_origin==1&&cap->phase==0&&!cap->timer_bits&&cap->flag47==1);
 if(!nas_identity(&d->scope.identity,actual)||actual->apply_caller!=d->scope.identity.apply_caller||
  !d->entry->active||d->entry->token!=r->entry_token||d->entry->interrupted||d->slot->registration!=r->registration||
  !extra_slot_current(d->slot,&cap->evidence)||!cap->record_known||cap->selected!=5||
  binding_u32(cap->evidence.owner.row+28)!=5||binding_u32(cap->evidence.owner.row+16)!=0||
  r->outgoing.kind!=OTA_NATIVE||r->outgoing.selector!=5||!r->outgoing.resolved||cap->held!=r->outgoing.member.entity||
  cap->mode!=r->target.selector||cap->pending!=r->target.selector||!shape||
  !ota_native_endpoint(&cap->evidence.owner,5,NULL,&owner)||!ota_owner_equal(&r->outgoing,&owner)||
  !ota_extra_endpoint(d->presentation->session->registry,actual->thread,r->target.selector,&d->presentation->handle,&cap->evidence,&target)||
  !ota_endpoint_equal(&r->target,&target)||atomic_load(&d->presentation->blocked)||atomic_load(&d->presentation->retired)||
  !ota_live(d->scope.authority,actual->thread,r->token,now))return 0;
 r->apply_open=1;return 1;
}
#endif
