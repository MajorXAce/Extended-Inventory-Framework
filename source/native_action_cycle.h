/* Offline per-action storage rearm. Owner authority/domain and registry survive.
 * Owner-thread caller must prove no callbacks reference this action storage.
 * This is not recovery, rollback, native cancellation or session reset. */
#ifndef EIF_NATIVE_ACTION_CYCLE_H
#define EIF_NATIVE_ACTION_CYCLE_H
#include "native_temporary_return_adapter.h"
static inline int nac_cycle_rearm(NativeActionAdapter* d,NativeTemporaryReturn* ret,
 const NscCapture* cap,unsigned thread,unsigned active_callbacks)
{
 OwnerTransitionAuthority* a;OtaEndpoint target={0};
 if(!d||!ret||!cap||!d->slot||!d->entry||!d->presentation||!d->legacy||active_callbacks||!d->completed||d->failed||!ret->completed||ret->failed||ret->departure!=d||
  !ret->state_returned||!ret->apply_finished||ret->apply_open||!ret->waiting||
  !d->scope.returned||d->scope.open||d->scope.apply_open||!d->scope.apply_finished||d->scope.failed||
  !(a=d->scope.authority)||!ota_context(a,thread)||a->phase!=OTA_COMMITTED||!a->publishable||a->return_valid||a->serial>UINT64_MAX-2||d->entry->serial>UINT64_MAX-2||
  d->entry->active||d->entry->interrupted||nsc_outstanding(d->legacy)||!d->slot->active||
  d->slot->registration!=d->registration||ret->registration!=d->registration||!extra_slot_current(d->slot,&cap->evidence)||
  !cap->record_known||!cap->evidence.settled||cap->selected!=ret->target.selector||cap->mode!=ret->target.selector||
  cap->held!=ret->target.member.entity||cap->phase||cap->timer_bits||cap->flag47||
  atomic_load(&d->presentation->blocked)||atomic_load(&d->presentation->retired)||
  !ota_extra_endpoint(d->presentation->session->registry,thread,ret->target.selector,&d->presentation->handle,&cap->evidence,&target)||
  !ota_endpoint_equal(&ret->target,&target)||!ota_endpoint_equal(&a->selected,&target))return 0;
 /* No live users/native calls remain according to the platform's witness.
  * Do NOT reset authority serial/incarnation, entry serial, registry or publication. */
 *ret=(NativeTemporaryReturn){0};*d=(NativeActionAdapter){0};return 1;
}
#endif
