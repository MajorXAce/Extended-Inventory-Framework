/* Experimental synchronous stack-local correction. Never use a tick snapshot.
 * Native calls, classification, assignment role and completion stay unchanged. */
#ifndef EIF_PICKUP_ACTIVATION_CORRECTION_H
#define EIF_PICKUP_ACTIVATION_CORRECTION_H
#include "pickup_activation_decision.h"
typedef struct PacCorrection {
 PickupActivationSnapshot snapshot;
 unsigned attempted,write_attempted,applied,uncertain,logged;uint32_t fault;
} PacCorrection;
static inline int pac_claim_current(const PickupActivationSnapshot* s,const DpPickupCallFrame* f,
 const NpsRecord* c,const DpTransaction* t)
{
 return s&&f&&c&&t&&c->stage==NPS_CLAIMED&&c->route&&c->token==s->token&&
 t->phase==DP_ENTERED&&t->current.entered&&t->current.token==s->token&&
 t->current.actor_entity==s->actor&&t->current.member_entity==s->member&&
 (uint32_t)f->actor==s->actor&&(uint32_t)f->member==s->member&&f->original_role==3&&!f->route&&
 c->native_stack==s->parent&&nps_owned_assignment_parent(f)==s->parent&&
 (uint32_t)c->original.args[2]==s->member&&(uint32_t)c->original.args[3]==s->actor;
}
static __declspec(noinline) void pac_correct(PacCorrection* effect,SnapshotRead read,void* user,
 const DpPickupCallFrame* original,const NpsRecord* claim,const DpTransaction* transaction,
 const DpEvidence* before,uint64_t sentinel_address,unsigned destination)
{
 if(!effect||effect->attempted)return;
 effect->attempted=1;
 __try {
  if(!pas_take(&effect->snapshot,read,user,original,claim,transaction,before,sentinel_address)||
     pac_decide(&effect->snapshot,destination)!=PAC_CLEAR_ACTIVE_PLACEMENT||
     !pac_claim_current(&effect->snapshot,original,claim,transaction))return;
  /* Read the live stack directly once more. This is the OWNED original frame,
   * not an SDK-copied image. No injected callback occurs between this and store. */
  if(*(volatile const uint32_t*)(uintptr_t)(effect->snapshot.parent+0x50)!=3||
     *(volatile const unsigned char*)(uintptr_t)(effect->snapshot.parent+0x54)!=1)return;
  effect->write_attempted=1;
  *(volatile unsigned char*)(uintptr_t)(effect->snapshot.parent+0x54)=0;
  if(*(volatile const unsigned char*)(uintptr_t)(effect->snapshot.parent+0x54)!=0){effect->uncertain=1;return;}
  effect->applied=1;
 } __except(EXCEPTION_EXECUTE_HANDLER){
  effect->fault=GetExceptionCode();effect->uncertain=effect->write_attempted;
 }
}
#endif
