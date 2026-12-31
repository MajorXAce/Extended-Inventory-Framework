/* One-shot diagnostic over an ALIVE original inner frame. No native calls,
 * writes, allocation, retries or routing decisions. Offsets are pinned-native
 * observations, not an official pickup API. */
#ifndef EIF_PICKUP_ACTIVATION_SNAPSHOT_H
#define EIF_PICKUP_ACTIVATION_SNAPSHOT_H
#include "native_pickup_invocation_scope.h"
enum {PAS_ROLE=1,PAS_FLAG=2,PAS_USER=4,PAS_PREF_PTR=8,PAS_PREF=16,PAS_PICKUP_PTR=32,PAS_KEY=64,PAS_SENTINEL=128};
typedef struct PickupActivationSnapshot {
 unsigned attempted,logged,mask,reads,bytes,failed;uint32_t fault;
 uint32_t actor,member,selected,held,ordinary,temporary,sentinel,role,key;
 unsigned char flag,preference;uint64_t token,parent,user,preference_pointer,pickup;
} PickupActivationSnapshot;
static inline int pas_read(PickupActivationSnapshot* s,SnapshotRead read,void* user,uint64_t address,void* out,unsigned size)
{
 if(!binding_address(address,size)){++s->failed;return 0;}
 ++s->reads;s->bytes+=size;
 if(!read(user,address,out,size)){++s->failed;return 0;}return 1;
}
static inline int pas_take(PickupActivationSnapshot* s,SnapshotRead read,void* user,
 const DpPickupCallFrame* original,const NpsRecord* claim,const DpTransaction* transaction,
 const DpEvidence* before,uint64_t sentinel_address)
{
 uint64_t parent;
 if(!s||s->attempted||!read||!original||!claim||!transaction||!before||
    claim->stage!=NPS_CLAIMED||transaction->phase!=DP_ENTERED||!transaction->current.entered||
    claim->token!=transaction->current.token||claim->original.args[2]!=(uint32_t)original->member||
    claim->original.args[3]!=(uint32_t)original->actor||transaction->current.member_entity!=(uint32_t)original->member||
    transaction->current.actor_entity!=(uint32_t)original->actor||before->actor.entity!=(uint32_t)original->actor||
    before->member.entity!=(uint32_t)original->member||original->original_role!=3||original->route||
    !before->complete)return 0;
 parent=nps_owned_assignment_parent(original);
 if(!parent||parent!=claim->native_stack||!binding_address(parent,0x90))return 0;
 memset(s,0,sizeof(*s));s->attempted=1;s->parent=parent;s->token=claim->token;
 s->actor=(uint32_t)original->actor;s->member=(uint32_t)original->member;
 s->selected=before->active_selector;s->held=before->held;s->ordinary=before->ordinary_member;s->temporary=before->stock[4];
 if(pas_read(s,read,user,parent+0x50,&s->role,4))s->mask|=PAS_ROLE;
 if(pas_read(s,read,user,parent+0x54,&s->flag,1))s->mask|=PAS_FLAG;
 /* Native RBP = bodyRSP+100h, so [rbp-80h]/[rbp-78h] are +80h/+88h. */
 if(pas_read(s,read,user,parent+0x80,&s->user,8)){
  s->mask|=PAS_USER;
  if(binding_address(s->user,0x14030)&&pas_read(s,read,user,s->user+0x14028,&s->preference_pointer,8)){
   s->mask|=PAS_PREF_PTR;
   if(binding_address(s->preference_pointer,0xf8)&&pas_read(s,read,user,s->preference_pointer+0xf7,&s->preference,1))s->mask|=PAS_PREF;
  }
 }
 if(pas_read(s,read,user,parent+0x88,&s->pickup,8)){
  s->mask|=PAS_PICKUP_PTR;
  if(binding_address(s->pickup,0xe8)&&pas_read(s,read,user,s->pickup+0xe4,&s->key,4))s->mask|=PAS_KEY;
 }
 if(pas_read(s,read,user,sentinel_address,&s->sentinel,4))s->mask|=PAS_SENTINEL;
 return 1;
}
#endif
