/* Request-local diagnostic only. Installation must publish forwarding storage
 * before mutation and set ready only after exact site/provider qualification. */
#include "selection_route_observation.h"
enum { SRO_CAPACITY=32 };
typedef struct SelectionRouteRecord {
 uint64_t session,incarnation,serial;uint32_t owner,requested_selector,outgoing_selector;
 uint32_t outgoing_member,requested_member,null_member,recent,weapon;
 unsigned helper,actor;enum SelectionRouteClause clause;
} SelectionRouteRecord;
typedef struct SelectionRouteCapture {
 unsigned ready,busy,count,logged,discarded,saturated;SelectionRouteRecord records[SRO_CAPACITY];
} SelectionRouteCapture;
static SelectionRouteCapture sro;
void* volatile selection_route_original;
static int sro_context(const SelectionRouteFrame* frame)
{
 const HistoryRequestLifetime* l=&hic.lifetime;const HistoryRuntimeAdmission* a=&hic.admission;
 const InventoryMembershipRegistry* registry=a->registry;
 if(!sro.ready||!frame||!cand_api||!cand_api->read||cand.stopped||hic.failed||
  !InterlockedCompareExchange(&hic.enabled,0,0)||!InterlockedCompareExchange(&hic.bound,0,0)||
  GetCurrentThreadId()!=l->thread||!l->active||l->failed||!l->scope.open||l->scope.failed||
  !a->sealed||!a->bound||!atomic_load(&a->ready)||atomic_load(&a->blocked)||
  !a->publication||atomic_load(&a->publication->poisoned)||a->publication->thread!=l->thread||
  a->publication->owner!=l->owner||a->publication->session!=l->session||
  frame->return_address!=a->game+0xa93912||frame->r15!=l->record||
  a->game!=cand_session.runtime.platform.game||a->size!=cand_session.runtime.platform.game_size||
  a->size<0x3483c60||a->session!=cand_session.epoch_cell||l->session!=a->session||
  !l->serial||!l->owner||!l->manager||!registry||registry->retired||registry->thread!=l->thread||
  registry->session!=l->session||registry->incarnation!=a->incarnation||
  registry->owner.instance.entity!=l->owner||a->owner!=l->owner||
  l->scope.identity.record!=l->record||l->scope.identity.manager!=l->manager||
  l->scope.identity.owner!=l->owner||l->scope.identity.thread!=l->thread||
  l->scope.identity.session!=l->session||l->scope.identity.serial!=l->serial||
  l->scope.identity.requested!=l->before.identity.requested)return 0;
 return 1;
}
static void sro_increment(unsigned* value){if(*value!=UINT32_MAX)++*value;}
void selection_route_observe(const SelectionRouteFrame* frame)
{
 SelectionRouteRecord record={0};uint32_t words[4],again[4],null_member,null_again;unsigned admitted=0;
 /* Foreign callbacks never touch owner-thread buffer state. */
 if(GetCurrentThreadId()!=hic.lifetime.thread||sro.busy)return;
 if(sro.count>=SRO_CAPACITY){sro_increment(&sro.saturated);return;}
 if(!sro_context(frame)){sro_increment(&sro.discarded);return;}
 sro.busy=1;
 __try{
  __try{
   record.session=hic.lifetime.session;record.incarnation=hic.admission.incarnation;
   record.serial=hic.lifetime.serial;record.owner=hic.lifetime.owner;
   record.requested_selector=hic.lifetime.before.identity.requested;
   record.outgoing_selector=hic.lifetime.before.words.mode;
   if(cand_api->read((uintptr_t)frame->r15,words,sizeof words)||words[0]!=record.owner||words[1]!=record.requested_selector||
    cand_api->read(hic.admission.game+0x3483c5c,&null_member,sizeof null_member)||
    cand_api->read((uintptr_t)frame->r15,again,sizeof again)||memcmp(words,again,sizeof words)||
    cand_api->read(hic.admission.game+0x3483c5c,&null_again,sizeof null_again)||null_member!=null_again||
    !sro_context(frame)||hic.lifetime.serial!=record.serial||hic.admission.incarnation!=record.incarnation||hic.lifetime.session!=record.session||
    hic.lifetime.owner!=record.owner||hic.lifetime.before.identity.requested!=record.requested_selector)__leave;
   record.outgoing_member=(uint32_t)frame->rbx;record.requested_member=(uint32_t)frame->rsi;
   record.null_member=null_member;record.recent=words[2];record.weapon=words[3];
   record.helper=(uint8_t)frame->rax;record.actor=(uint8_t)frame->rdi;
   record.clause=selection_route_clause(frame,null_member,1);
   sro.records[sro.count++]=record;admitted=1;
  }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){admitted=0;}
 }__finally{sro.busy=0;}
 if(!admitted)sro_increment(&sro.discarded);
}
static void sro_flush(void)
{
 if(GetCurrentThreadId()!=hic.lifetime.thread||sro.busy)return;
 while(sro.logged<sro.count){const SelectionRouteRecord* r=&sro.records[sro.logged++];
  cand_log("SELECTION-ROUTE serial=%llu session=%llu incarnation=%llu owner=%u outgoing_selector=%u requested_selector=%u outgoing_member=%u requested_member=%u null_member=%u helper=%u actor=%u recent=%u weapon=%u clause=%s observational=1",
   r->serial,r->session,r->incarnation,r->owner,r->outgoing_selector,r->requested_selector,
   r->outgoing_member,r->requested_member,r->null_member,r->helper,r->actor,r->recent,r->weapon,selection_route_clause_name(r->clause));
 }
}
