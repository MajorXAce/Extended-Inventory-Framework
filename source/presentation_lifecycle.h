/* Offline slot9 lifecycle composition. ONE immutable registration per object.
 * Initialize before readers, bind once before ready=1, keep storage process-long.
 * The presenter reads atomics + frozen identity only; no state, registry or game reads.
 * Owner callbacks must invalidate BEFORE native effects. Guard is terminal here.
 * native_admitted is a freshly established producer fact, not proved by this API. */
#ifndef USS_PRESENTATION_LIFECYCLE_H
#define USS_PRESENTATION_LIFECYCLE_H
#include "presentation_registry_publication.h"
typedef struct PresentationLifecycle {
 InventoryRegistryDomain domain;InventoryMembershipRegistry registry;
 InventorySlotHandle handle;PresentationRegistryPublication publication;
 unsigned thread,bound_once;uint64_t epoch,registration;uint32_t owner;
 _Atomic unsigned ready,blocked,retired;
} PresentationLifecycle;
static int pl_init(PresentationLifecycle* p,unsigned thread,uint64_t epoch,uint64_t max_age)
{
 if(!p||!thread||!epoch)return 0;
 memset(p,0,sizeof(*p));p->thread=thread;p->epoch=epoch;
 atomic_init(&p->ready,0);atomic_init(&p->blocked,0);atomic_init(&p->retired,0);
 return imr_domain_init(&p->domain,thread,epoch)&&prp_init(&p->publication,thread,max_age);
}
static int pl_before_effect(PresentationLifecycle* p,unsigned thread)
{
 if(!p||thread!=p->thread)return 0;
 atomic_store(&p->ready,0);prp_poison(&p->publication);
 return prp_invalidate(&p->publication,thread);
}
/* Any thread can withdraw/poison; no mutable registry/state is touched. */
static void pl_guard(PresentationLifecycle* p)
{if(p){atomic_store(&p->blocked,1);atomic_store(&p->ready,0);prp_poison(&p->publication);}}
static int pl_bind(PresentationLifecycle* p,unsigned thread,ExtraSlotState* member_state,
 const ExtraSelectionEntry* transition,const ExtraSlotEvidence* current)
{
 if(!p||thread!=p->thread||p->bound_once||atomic_load(&p->blocked)||atomic_load(&p->retired)||!current)return 0;
 /* Binding is single-attempt too; failed preparation cannot recycle visible storage. */
 p->bound_once=1;
 if(!imr_init(&p->registry,&p->domain,&current->owner)||
  !prp_registry_register(&p->publication,&p->registry,thread,EIF163_EXTRA_SELECTOR,member_state,transition,current,&p->handle))return 0;
 p->registration=member_state->registration;p->owner=current->owner.binding.owner;return 1;
}
static int pl_publish(PresentationLifecycle* p,PrpSample before,const ExtraSlotEvidence* current,
 const PresentationMemberQuery* query,unsigned native_admitted)
{
 if(!p||!query||query->thread!=p->thread)return 0;
 atomic_store(&p->ready,0);
 if(!p->bound_once||!native_admitted||atomic_load(&p->blocked)||atomic_load(&p->retired)||
  query->epoch!=p->epoch||query->registration!=p->registration||query->owner!=p->owner||
  !prp_publish(&p->publication,before,&p->registry,&p->handle,current,query)){
  (void)pl_before_effect(p,query->thread);return 0;
 }
 atomic_store(&p->ready,1);return 1;
}
static int pl_consume(const PresentationLifecycle* p,uint32_t mode,uint32_t owner,uint64_t now,uint32_t* output)
{
 if(!p||!atomic_load(&p->ready)||atomic_load(&p->blocked)||atomic_load(&p->retired))return 0;
 return prp_consume(&p->publication,mode,owner,now,p->epoch,p->registration,&p->handle,1,output);
}
static int pl_retire(PresentationLifecycle* p,unsigned thread)
{
 if(!p||thread!=p->thread)return 0;
 atomic_store(&p->retired,1);atomic_store(&p->ready,0);
 if(!p->registry.thread)return pl_before_effect(p,thread);
 return prp_registry_retire(&p->publication,&p->registry,thread);
}
#endif
