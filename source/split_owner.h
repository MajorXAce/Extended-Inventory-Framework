#ifndef EIF_SPLIT_OWNER_H
#define EIF_SPLIT_OWNER_H
#include "split_contract_v1.h"
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
#include "split_wheel_route_private.h"
#endif
#include "pickup_frame_context.h"

/* Provider-owned; static until the existing native owner holds no references.
 * One of these records per accepted boot definition source. */
typedef struct EifSplitOwner {
    CrConsumer ns;
    CrHandle claims[IMR_CAPACITY];
    uint32_t count;
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    EifSplitWheelRoute wheel_route;
#endif
} EifSplitOwner;

static inline int eif_split_register(PickupFrameContexts* frames,EifSplitOwner* owner,
                                    const EifSplitDefinitions* defs)
{
    if(!frames||!owner||!eif_split_valid_defs(defs)||!frames->claims||
       GetCurrentThreadId()!=frames->thread||!frames->registry||
       frames->claims->registry!=frames->registry||frames->registry->retired||
       frames->busy||owner->ns.key)return 0;
    CrCatalog* catalog=frames->claims;
    owner->ns.generation=catalog->generation;
    if(cr_consumer(catalog,&owner->ns)!=CR_OK)return 0;
    for(uint32_t i=0;i<defs->count;++i){
        const EifSplitDefinition* row=&defs->rows[i];
        const CrDefinition def={.local_name=row->local_name,.category=1,
            .resource=row->resource,.selector=row->selector};
        if(cr_request(catalog,&owner->ns,&def,&owner->claims[i])!=CR_OK){
            /* Boot has published no pickup or borrow for this namespace. */
            (void)cr_withdraw(catalog,&owner->ns);
            for(uint32_t j=0;j<i;++j)(void)cr_collect(catalog,owner->claims[j]);
            owner->count=0;
            return 0;
        }
        ++owner->count;
    }
    return 1;
}

static inline int eif_split_current(const PickupFrameContexts* frames,const EifSplitOwner* owner,
                                    EifSplitTicket ticket)
{
    if(!frames||!owner||!frames->claims||!frames->registry||
       frames->thread!=GetCurrentThreadId()||frames->registry->retired||
       frames->claims->registry!=frames->registry||owner->ns.catalog!=frames->claims||
       !cr_source(frames->claims))return 0;
    return ticket.consumer&&ticket.consumer==owner->ns.key&&
           ticket.owner_generation==frames->registry->incarnation;
}

static inline uint32_t eif_split_selector(PickupFrameContexts* frames,EifSplitOwner* owner,
                                          EifSplitTicket ticket,uint32_t local_name)
{
    if(!eif_split_current(frames,owner,ticket)||!owner->ns.open)return 0;
    for(uint32_t i=0;i<owner->count;++i){
        const CrRequest* claim=cr_resolve(frames->claims,owner->claims[i]);
        if(claim&&claim->consumer==&owner->ns&&!claim->closing&&
           claim->consumer_generation==owner->ns.generation&&claim->definition.local_name==local_name)
            return claim->definition.selector;
    }
    return 0;
}

static inline EifSplitStatus eif_split_withdraw(PickupFrameContexts* frames,EifSplitOwner* owner,
                                                EifSplitTicket ticket)
{
    if(!eif_split_current(frames,owner,ticket))return EIF_SPLIT_REFUSED;
    unsigned result=pfc_claim_withdraw(frames,&owner->ns);
    if(result==CR_BUSY)return EIF_SPLIT_BUSY;
    return result==CR_OK?EIF_SPLIT_OK:EIF_SPLIT_REFUSED;
}

/* Invoke from existing exact retirement and borrow-end continuations once
 * new admission is closed. Keep entries while either prerequisite is held. */
static inline void eif_split_collect_closed(PickupFrameContexts* frames,EifSplitOwner* owner,
                                             EifSplitTicket ticket)
{
    if(!eif_split_current(frames,owner,ticket)||owner->ns.open)return;
    for(uint32_t i=0;i<owner->count;++i)
        if(owner->claims[i].serial&&cr_collect(frames->claims,owner->claims[i])==CR_OK)
            owner->claims[i]=(CrHandle){0};
}
#endif
