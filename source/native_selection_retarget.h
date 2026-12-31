/* Replace software admission only at a platform-proved native request-write
 * boundary, AFTER native pre-store cleanup. No input policy or native effects.
 * This prototype uses the existing single-extra (selector9) coordinator. */
#ifndef EIF_NATIVE_SELECTION_RETARGET_H
#define EIF_NATIVE_SELECTION_RETARGET_H
#include "native_owned_selection_coordinator.h"
typedef enum NsrResult {NSR_REFUSED=0,NSR_ARMED,NSR_NATIVE} NsrResult;
typedef int (*NsrBoundary)(void*,const NscCapture*,uint32_t);
static inline uint32_t nsr_weapon(const NscCapture* cap,uint32_t selector,uint32_t member,uint32_t extra)
{return selector==extra?member:selector>=1&&selector<=3?binding_u32(cap->evidence.owner.row+4*(selector-1)):0;}
/* The callback must prove the actual request identity and pre-store boundary;
 * matching mutable record values alone cannot supply this authority. A refused
 * replacement preserves the prior admission (except a proven old completion).
 * Invoke only inside the NEW request at its proved boundary, never inside an
 * apply or while an OLDER original request remains on the stack. */
static inline NsrResult nsr_at_request_write(NativeOwnedSelection* c,uint32_t requested,NsrBoundary boundary,void* user)
{
 NscCapture cap;ExtraSelectionEntry next;uint64_t token=0,now;uint32_t outgoing,held,target;unsigned decision;
 if(!c||!boundary||c->ops.thread(c->ops.user)!=c->thread||
    (c->state!=NSC_WAITING_NATIVE&&c->state!=NSC_COMMITTED)||
    (requested!=extra_slot_selector(c->slot)&&(requested<1||requested>3)))return NSR_REFUSED;
 if(c->state==NSC_COMMITTED&&c->entry->active)return NSR_REFUSED;
 if(!c->ops.capture(c->ops.user,&cap)||!cap.record_known||
    !extra_slot_current(c->slot,&cap.evidence)||cap.evidence.owner.instance.session!=c->epoch||
    c->slot->registration!=c->registration||cap.evidence.owner.binding.manager!=c->manager||
    cap.evidence.owner.binding.owner!=c->owner||cap.evidence.owner.binding.row!=c->row||
    cap.evidence.member.entity!=c->member)return NSR_REFUSED;
 now=c->ops.now(c->ops.user);
 if(now>UINT64_MAX-c->timeout||!boundary(user,&cap,requested))return NSR_REFUSED;
 if(c->state==NSC_WAITING_NATIVE){
  if(now>c->deadline||nsc_identity(c,&cap)!=NSC_OK)return NSR_REFUSED;
  if(nsc_committed_shape(c,&cap)){
   /* A real admitted apply must precede completion, not just a matching shape. */
   if(c->entries_sync+c->entries_deferred!=1||nsc_commit(c,&cap)!=NSC_OK)return NSR_REFUSED;
  }else if(c->entries_sync+c->entries_deferred||!nsc_outstanding_shape(c,&cap)||
            cap.mode!=c->requested||cap.phase!=1||cap.pending!=c->requested)return NSR_REFUSED;
 }
 outgoing=cap.selected;held=nsr_weapon(&cap,outgoing,c->member,extra_slot_selector(c->slot));target=nsr_weapon(&cap,requested,c->member,extra_slot_selector(c->slot));
 if(!held||held==UINT32_MAX||cap.held!=held||!target||target==UINT32_MAX||
    c->slot->active!=(unsigned)(outgoing==extra_slot_selector(c->slot))||c->entry->serial==UINT64_MAX)return NSR_REFUSED;
 /* Prepare a fresh entry off to the side; no stale token is reused. Readiness
  * comes from this named native boundary, NOT a fabricated settled capture. */
 next=*c->entry;next.active=0;
 decision=extra_entry_begin_ready(&next,c->slot,&cap.evidence,c->thread,c->manager,c->owner,requested,&token,1);
 if(decision==EXTRA_ENTRY_REFUSE)return NSR_REFUSED;
 c->entry->active=0;
 if(decision==EXTRA_ENTRY_NATIVE){
  c->state=NSC_IDLE;c->reason=NSC_CANCELLED;c->requested=requested;c->token=0;++c->requests;return NSR_NATIVE;
 }
 *c->entry=next;c->token=token;c->requested=requested;c->outgoing=outgoing;
 c->request_tick=now;c->deadline=now+c->timeout;c->entries_sync=c->entries_deferred=c->entries_refused=0;
 ++c->requests;c->state=NSC_REQUESTING;c->reason=NSC_OK;return NSR_ARMED;
}
#endif
