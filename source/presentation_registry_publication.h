/* OFFLINE registry-backed publication. Full identity tuple is atomic with the member snapshot.
 * expected_epoch/member registration/handle/readiness must come from current session authority,
 * never copied from this payload. No game-memory reads in consumer. */
/* Corrected offline publication policy: single-writer atomic payload, any-thread invalidation counter, current-session binding, enforced policy lifetime. No game/native access. Init-time limit is not a measured game value. */
#ifndef USS_PRESENTATION_REGISTRY_PUBLICATION_H
#define USS_PRESENTATION_REGISTRY_PUBLICATION_H
#include <stdatomic.h>
#include "presentation_registry_adapter.h"
#include "hud_draw_profile.h"
enum {PRP_EPOCH,PRP_REGISTRATION,PRP_CAPTURED,PRP_MAX_AGE,PRP_OWNER_MEMBER,PRP_VALID,PRP_POISON,PRP_INCARNATION,PRP_SERIAL,PRP_INDEX,PRP_SELECTOR,PRP_FIELDS};
typedef struct PresentationRegistryPublication {
    unsigned writer_thread;uint64_t max_age_limit;      /* immutable after init, before readers start */
    _Atomic uint64_t sequence;
    _Atomic uint64_t poison;                             /* ANY thread may increment; never reset */
    _Atomic uint64_t words[PRP_FIELDS];
} PresentationRegistryPublication;
static inline int prp_init(PresentationRegistryPublication* pub,unsigned writer_thread,uint64_t max_age_limit)
{
    unsigned i;
    if(!pub||!writer_thread||!max_age_limit)return 0;
    pub->writer_thread=writer_thread;pub->max_age_limit=max_age_limit;atomic_init(&pub->sequence,0);atomic_init(&pub->poison,0);
    for(i=0;i<PRP_FIELDS;++i)atomic_init(&pub->words[i],0);
    return 1;
}
/* Any thread, lock-free, no ownership: a hook-side guard, a session change seen elsewhere, a retire. Takes effect for every consumer decision after it returns. */
static inline void prp_poison(PresentationRegistryPublication* pub){if(pub)(void)atomic_fetch_add(&pub->poison,1);}
typedef struct PrpSample {uint64_t revision,poison;} PrpSample;
/* The writer samples BOTH counters before it begins a capture. */
static inline PrpSample prp_sample(const PresentationRegistryPublication* pub){PrpSample s;s.revision=atomic_load(&pub->sequence);s.poison=atomic_load(&pub->poison);return s;}
static inline int prp_invalidate(PresentationRegistryPublication* pub,unsigned thread)
{
    uint64_t revision;
    if(!pub||thread!=pub->writer_thread)return 0;
    revision=atomic_load(&pub->sequence);
    if((revision&1)||revision>UINT64_MAX-2){atomic_store(&pub->words[PRP_VALID],0);return 0;}
    atomic_store(&pub->sequence,revision+1);atomic_store(&pub->words[PRP_VALID],0);atomic_store(&pub->sequence,revision+2);
    return 1;
}
static inline int prp_publish(PresentationRegistryPublication* pub,PrpSample before,const InventoryMembershipRegistry* registry,const InventorySlotHandle* handle,
    const ExtraSlotEvidence* current,const PresentationMemberQuery* query)
{
    uint32_t member=0;uint64_t values[PRP_FIELDS];unsigned i;
    if(!pub||!query||query->thread!=pub->writer_thread)return 0;
    if(presentation_registry_resolve(registry,handle,current,query,&member)!=PMR_EXTRA||query->max_age_ticks>pub->max_age_limit){(void)prp_invalidate(pub,query->thread);return 0;}
    if((before.revision&1)||before.revision>UINT64_MAX-2||atomic_load(&pub->sequence)!=before.revision||atomic_load(&pub->poison)!=before.poison)return 0;   /* an event during the capture, from ANY thread, refuses it */
    values[PRP_EPOCH]=query->epoch;values[PRP_REGISTRATION]=query->registration;values[PRP_CAPTURED]=query->captured_tick;values[PRP_MAX_AGE]=query->max_age_ticks;
    values[PRP_OWNER_MEMBER]=((uint64_t)query->owner<<32)|member;values[PRP_VALID]=1;values[PRP_POISON]=before.poison;
    values[PRP_INCARNATION]=handle->incarnation;values[PRP_SERIAL]=handle->serial;values[PRP_INDEX]=handle->index;values[PRP_SELECTOR]=query->mode;
    atomic_store(&pub->sequence,before.revision+1);
    for(i=0;i<PRP_FIELDS;++i)atomic_store(&pub->words[i],values[i]);
    atomic_store(&pub->sequence,before.revision+2);return 1;
}
/* expected_epoch / expected_registration come from the live session identity (atomics the session publishes); 0 means "no session": refuse. */
static inline int prp_consume(const PresentationRegistryPublication* pub,uint32_t mode,uint32_t owner,uint64_t now_tick,uint64_t expected_epoch,uint64_t expected_registration,const InventorySlotHandle* expected_handle,unsigned session_ready,uint32_t* output)
{
    uint64_t first,last,values[PRP_FIELDS];unsigned attempt,i;uint32_t member;
    if(!pub||!output||mode<IMR_FIRST_EXTRA_SELECTOR||mode==UINT32_MAX||!session_ready||!expected_epoch||!expected_registration||!expected_handle||
       expected_handle->session!=expected_epoch||expected_handle->owner!=owner||!expected_handle->incarnation||!expected_handle->serial)PRP_OBS_RET0(10);
    for(attempt=0;attempt<2;++attempt){
        first=atomic_load(&pub->sequence);if(first&1)continue;
        for(i=0;i<PRP_FIELDS;++i)values[i]=atomic_load(&pub->words[i]);
        last=atomic_load(&pub->sequence);if(first!=last||(last&1))continue;
        member=(uint32_t)values[PRP_OWNER_MEMBER];
        if(PRP_OBS_V(last,values,now_tick)values[PRP_INCARNATION]!=expected_handle->incarnation||values[PRP_SERIAL]!=expected_handle->serial||values[PRP_INDEX]!=expected_handle->index||values[PRP_SELECTOR]!=mode)PRP_OBS_RET0(12);
        if(!values[PRP_VALID]||values[PRP_POISON]!=atomic_load(&pub->poison)||values[PRP_EPOCH]!=expected_epoch||values[PRP_REGISTRATION]!=expected_registration||!member||
           (uint32_t)(values[PRP_OWNER_MEMBER]>>32)!=owner||now_tick<values[PRP_CAPTURED]||now_tick-values[PRP_CAPTURED]>values[PRP_MAX_AGE]||values[PRP_MAX_AGE]>pub->max_age_limit)PRP_OBS_RET0(13);
        *output=member;return 1;
    }
    PRP_OBS_RET0(11);
}
/* Once a publication is bound, lifecycle callers must use these entry points (or
 * equivalent BEFORE-effect invalidation). Raw registry changes cannot notify a zero-read consumer. */
static inline int prp_registry_retire(PresentationRegistryPublication* pub,InventoryMembershipRegistry* registry,unsigned thread)
{
    if(!pub||!registry||thread!=pub->writer_thread||thread!=registry->thread)return 0;
    prp_poison(pub);(void)prp_invalidate(pub,thread);return imr_retire(registry,thread);
}
static inline int prp_registry_remove(PresentationRegistryPublication* pub,InventoryMembershipRegistry* registry,unsigned thread,
    InventorySlotHandle handle,const ExtraSlotEvidence* current,uint32_t held)
{
    if(!pub||!registry||thread!=pub->writer_thread||thread!=registry->thread)return 0;
    prp_poison(pub);(void)prp_invalidate(pub,thread);return imr_remove(registry,thread,handle,current,held);
}
static inline int prp_registry_register(PresentationRegistryPublication* pub,InventoryMembershipRegistry* registry,unsigned thread,uint32_t selector,
    ExtraSlotState* member_state,const ExtraSelectionEntry* transition,const ExtraSlotEvidence* current,InventorySlotHandle* output)
{
    if(!pub||!registry||thread!=pub->writer_thread||thread!=registry->thread)return 0;
    prp_poison(pub);(void)prp_invalidate(pub,thread);return imr_register(registry,thread,selector,member_state,transition,current,output);
}
#endif
