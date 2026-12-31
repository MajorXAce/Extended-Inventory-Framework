/* Private owner-side fragment. Include after eif_pair_actor and
 * pair_equip_current are declared. Existing owner publication and retirement
 * call the helpers below after their respective native evidence gates. */
#include "split_owner.h"

#ifdef EIF_SPLIT_RESIDENT_OWNER
typedef struct EifSplitClaims {CrSource source;CrCatalog catalog;EifSplitOwner owner;} EifSplitClaims;
static EifSplitClaims split_provider_claims[2];
#define SPLIT_CLAIMS (split_provider_claims[cand_registry()==&cand_inventory_registry?0:1])
#define split_provider_source (SPLIT_CLAIMS.source)
#define split_provider_catalog (SPLIT_CLAIMS.catalog)
#define split_provider_uss_owner (SPLIT_CLAIMS.owner)
#else
static CrSource split_provider_source;
static CrCatalog split_provider_catalog;
static EifSplitOwner split_provider_uss_owner;
#endif
static PfqPolicy split_provider_positions;
static uint32_t split_provider_slot_positions(uint64_t resource){return est_positions(&eif_slots,resource,NULL);}
static volatile LONG split_provider_thread;

#ifdef EIF_SPLIT_RESIDENT_OWNER
static int split_provider_claims_idle(const InventoryMembershipRegistry* registry)
{
    const EifSplitClaims* bank=&split_provider_claims[registry==&cand_inventory_registry?0:1];
    for(unsigned i=0;i<IMR_CAPACITY;++i)if(bank->catalog.requests[i].borrowing)return 0;
    return 1;
}
#endif

#ifdef EIF_EQUIPMENT_WHEEL
/* The private test and the split client share a native input channel.
 * The first one to acquire it keeps it until the provider owner closes. */
enum {SPLIT_WHEEL_UNUSED,SPLIT_WHEEL_PRIVATE,SPLIT_WHEEL_APPLIED};
enum {SPLIT_WHEEL_BLOCKED,SPLIT_WHEEL_ARMED,SPLIT_WHEEL_HOLDING,SPLIT_WHEEL_DRAINING};
static unsigned split_provider_wheel_lane,split_provider_wheel_phase;
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
static unsigned split_provider_default_owns;
#endif
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
static void dtw_reset(void);
static int ewn_route_idle(void);
static void split_provider_wheel_cancel(void);
#endif
static int split_provider_wheel_ready(void);
static void split_provider_wheel_key(uint32_t phase);
static void ewd_close(void);
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static void ewn_input_lost_dismiss(void);
static void ewn_samples_publish(void);
#endif
static EifSplitStatus split_provider_wheel_offer(EifSplitTicket ticket,const EifSplitWheelRows* rows);
#endif

static inline int split_provider_init_claims(PickupFrameContexts* frames,
    const HfApi* api,HfMod* mod,uint64_t epoch)
{
    if(!frames||!frames->registry||frames->claims||!epoch||
       GetCurrentThreadId()!=frames->thread||
#ifndef EIF_SPLIT_RESIDENT_OWNER
       split_provider_catalog.initialized||
#endif
       !eif_slots.closed||!eif_slots.carried)return 0;
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(split_provider_catalog.initialized){
        for(unsigned i=0;i<IMR_CAPACITY;++i)if(split_provider_catalog.requests[i].borrowing)return 0;
        memset(&SPLIT_CLAIMS,0,sizeof SPLIT_CLAIMS);
    }
    split_provider_source=(CrSource){api,mod,frames->registry->incarnation,1};
#else
    split_provider_source=(CrSource){api,mod,epoch,1};
#endif
    if(cr_init(&split_provider_catalog,&split_provider_source,frames->registry)!=CR_OK)return 0;
    frames->claims=&split_provider_catalog;
    /* One claim per carried slot, held by EIF; the slot table records which mod owns each. */
    split_provider_uss_owner.ns.generation=split_provider_catalog.generation;
    if(cr_consumer(&split_provider_catalog,&split_provider_uss_owner.ns)!=CR_OK)return 0;
    for(uint32_t i=0;i<eif_slots.carried;++i){
        const EstSlot* slot=est_position(&eif_slots,i);
        const CrDefinition def={.local_name=i+1,.category=1,.resource=slot->accepts[0],.selector=slot->number};
        if(cr_request(&split_provider_catalog,&split_provider_uss_owner.ns,&def,
                      &split_provider_uss_owner.claims[i])!=CR_OK)return 0;
        ++split_provider_uss_owner.count;
    }
    split_provider_positions=(PfqPolicy){0,eif_slots.carried,split_provider_slot_positions};
    pickup_raw_slots=split_provider_slot_positions;
    return pfq_set_policy(frames,&split_provider_positions);
}
/* The private USS port and the wheel name USS's slots by their place in its list, from 1. */
static uint32_t split_provider_uss_selector(EifSplitTicket ticket,uint32_t local_name)
{
    if(!local_name||!eif_split_current(&eif_pair_actor.frames,&split_provider_uss_owner,ticket)||
       !split_provider_uss_owner.ns.open)return 0;
    return est_number(&eif_slots,EIF_UTILITY_LOOKUP_ID,NULL,local_name-1);
}

#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
static void eif_offer_utility_owner(void);
#endif
static inline void split_provider_publish_owner(void)
{
    if(eif_pair_actor.published&&!eif_pair_actor.closed&&
       eif_pair_actor.frames.thread==GetCurrentThreadId()&&split_provider_uss_owner.ns.open)
    {
        InterlockedExchange(&split_provider_thread,(LONG)GetCurrentThreadId());
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
        eif_offer_utility_owner();
#endif
    }
}

static inline void split_provider_owner_closed(void)
{
    InterlockedExchange(&split_provider_thread,0);
#ifdef EIF_EQUIPMENT_WHEEL
    ewd_close();
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    if(split_provider_wheel_lane==SPLIT_WHEEL_APPLIED)split_provider_wheel_cancel();
#else
    if(split_provider_wheel_lane==SPLIT_WHEEL_APPLIED)split_provider_wheel_key(EIF_SPLIT_WHEEL_LOST);
    split_provider_wheel_phase=SPLIT_WHEEL_BLOCKED;
#endif
    split_provider_wheel_lane=SPLIT_WHEEL_UNUSED;
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
    split_provider_default_owns=0;
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    dtw_reset();
#endif
#endif
#endif
}

#ifdef EIF_SHIP_TERMINAL_NOTICE
/* Called only in the registered owner tick that consumes the exact local
 * CURRENT shared-row guard. An earlier guard already blocked selection, so the open
 * owner port and its published lifetime are the pre-stop witnesses. */
static void cand_terminal_capture(EifTerminalNotice* notice)
{
    const EifActorStorage* owner=eif_actor_storage;
    const InventoryMembershipRegistry* registry=cand_registry();
    if(!owner||!owner->published||owner->closed||owner->busy||
       owner->session.role>HF_SESSION_JOINER||
       (DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId()||
       eif_slots_mod!=cand_mod||!registry||registry!=owner->frames.registry||
       registry->retired||!registry->incarnation||!registry->session||
       cand.guard_thread!=GetCurrentThreadId()||
       (uint32_t)cand.guard_frame.gpr[XR_RBX]!=registry->owner.binding.owner||
       cand.guard_frame.gpr[XR_R13]!=registry->owner.binding.manager||
       !cand.guard_frame.gpr[XR_R8]||
       cand.guard_frame.gpr[XR_R8]==registry->owner.binding.row||
       !split_provider_uss_owner.ns.open||
       !eif_actor_source_current(owner))return;
    *notice=(EifTerminalNotice){registry->session,registry->incarnation,
                               owner->session.role,EIF_TERMINAL_LOCAL_SHARED_CURRENT};
}

static void cand_terminal_finish(const EifTerminalNotice* notice)
{
    const InventoryMembershipRegistry* registry=cand_registry();
    if(!notice->reason||!cand.stopped||!cand_session.retired||!eif_actor_storage->closed||
       !registry->retired||registry->incarnation!=notice->incarnation||
       registry->session!=notice->session||InterlockedCompareExchange(&split_provider_thread,0,0))
        return;
    /* The callback is executing; only invoke the local intake when the
     * presenter can accept it. The existing STOP log covers all other cases. */
    if(!nh_api||nh_mod!=cand_mod||!nh_ui_ready())return;
    AcquireSRWLockExclusive(&nh_lock);
    (void)ns_report_terminal(&nh_screen,&nh_list);
    ReleaseSRWLockExclusive(&nh_lock);
}
#endif

/* Task addition: collect closed claims through the existing owner lane. cr_collect itself refuses while the member
 * is still bound or a borrow is open, so a call with nothing to collect, or too early, is harmless. */
static inline void split_provider_collect_closed(void)
{
    PickupFrameContexts* frames=&eif_pair_actor.frames;
    if(!frames->registry||!split_provider_uss_owner.ns.key)return;
    const EifSplitTicket ticket={frames->registry->incarnation,split_provider_uss_owner.ns.key};
    eif_split_collect_closed(frames,&split_provider_uss_owner,ticket);
}

static EifSplitStatus split_provider_resolve_uss(EifSplitTicket* out)
{
    if(!out)return EIF_SPLIT_REFUSED;
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SPLIT_NOT_READY;
    PickupFrameContexts* frames=&eif_pair_actor.frames;
    const EifSplitTicket ticket={frames->registry->incarnation,split_provider_uss_owner.ns.key};
    if(!eif_split_current(frames,&split_provider_uss_owner,ticket)||!split_provider_uss_owner.ns.open||
       !est_number(&eif_slots,EIF_UTILITY_LOOKUP_ID,NULL,0))
        return EIF_SPLIT_NOT_READY;
    *out=ticket;
    return EIF_SPLIT_OK;
}

static EifSplitStatus split_provider_draw(EifSplitTicket ticket,uint32_t local_name)
{
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SPLIT_NOT_READY;
    uint32_t selector=split_provider_uss_selector(ticket,local_name);
    return selector&&pair_owner()&&pair_equip_current(selector)?EIF_SPLIT_OK:EIF_SPLIT_REFUSED;
}

/* Any mod draws its own slot by name (eif.h). */
__declspec(dllexport) EifSlotResult eif_draw_v1(const char* mod_id,const char* slot_name)
{
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SLOT_NOT_READY;
    if(!mod_id||!slot_name||!split_provider_uss_owner.ns.open)return EIF_SLOT_REFUSED;
    const uint32_t number=est_number(&eif_slots,mod_id,slot_name,0);
    return number&&pair_owner()&&pair_equip_current(number)?EIF_SLOT_OK:EIF_SLOT_REFUSED;
}

static EifSplitStatus split_provider_withdraw(EifSplitTicket ticket)
{
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SPLIT_NOT_READY;
    const EifSplitStatus status=eif_split_withdraw(&eif_pair_actor.frames,&split_provider_uss_owner,ticket);
    if(status==EIF_SPLIT_OK){
#ifdef EIF_EQUIPMENT_WHEEL
        if(split_provider_wheel_lane==SPLIT_WHEEL_APPLIED)split_provider_wheel_key(EIF_SPLIT_WHEEL_LOST);
        split_provider_wheel_phase=SPLIT_WHEEL_BLOCKED;
#endif
        split_provider_collect_closed(); /* an unbound claim is released at once */
    }
    return status;
}

#ifdef EIF_EQUIPMENT_WHEEL
static void split_provider_wheel_cancel(void)
{
    split_provider_wheel_key(EIF_SPLIT_WHEEL_LOST);
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    ewn_input_lost_dismiss();
#endif
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    split_provider_wheel_phase=SPLIT_WHEEL_DRAINING;
#else
    split_provider_wheel_phase=SPLIT_WHEEL_BLOCKED;
#endif
}

#ifdef EIF_DEDICATED_THROWABLE_ROUTE
static int split_provider_dedicated(void)
{
    return split_provider_uss_owner.wheel_route==EIF_SPLIT_ROUTE_DEDICATED;
}

static int split_provider_route_ready(void)
{
    if(split_provider_wheel_lane==SPLIT_WHEEL_PRIVATE)return 0;
    if(split_provider_wheel_phase!=SPLIT_WHEEL_DRAINING)return 1;
    if(!ewn_route_idle())return 0;
    split_provider_wheel_phase=SPLIT_WHEEL_BLOCKED;
    return 1;
}

HF_MOD_EXPORT EifSplitStatus eif_split_equipment_route_v1(EifSplitTicket ticket,uint32_t route)
{
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SPLIT_NOT_READY;
    if(route>EIF_SPLIT_ROUTE_DEDICATED||!split_provider_uss_owner.ns.open||
       !eif_split_current(&eif_pair_actor.frames,&split_provider_uss_owner,ticket))
        return EIF_SPLIT_REFUSED;
    if(split_provider_uss_owner.wheel_route==(EifSplitWheelRoute)route)return EIF_SPLIT_OK;
    if(split_provider_wheel_lane==SPLIT_WHEEL_PRIVATE && route==EIF_SPLIT_ROUTE_DEDICATED)
        return EIF_SPLIT_BUSY;
    if(split_provider_wheel_lane!=SPLIT_WHEEL_PRIVATE)split_provider_wheel_cancel();
    dtw_reset();
    split_provider_default_owns=0;
    split_provider_uss_owner.wheel_route=(EifSplitWheelRoute)route;
    return EIF_SPLIT_OK;
}
#endif

static EifSplitStatus split_provider_apply_wheel_input(EifSplitTicket ticket,uint32_t phase,
                                                      const EifSplitWheelRows* rows,unsigned from_default)
{
    if((DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return EIF_SPLIT_NOT_READY;
    if(phase>EIF_SPLIT_WHEEL_LOST||!split_provider_uss_owner.ns.open||
       !eif_split_current(&eif_pair_actor.frames,&split_provider_uss_owner,ticket))
        return EIF_SPLIT_REFUSED;
    if(split_provider_wheel_lane==SPLIT_WHEEL_PRIVATE)return EIF_SPLIT_BUSY;
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    const unsigned use_default=(unsigned)!split_provider_dedicated();
    if(from_default!=use_default||!split_provider_route_ready())
        return EIF_SPLIT_NOT_READY;
#elif defined(EIF_DEFAULT_THROWABLE_WHEEL)
    if(split_provider_default_owns&&!from_default)return EIF_SPLIT_OK;
#else
    (void)from_default;
#endif
    split_provider_wheel_lane=SPLIT_WHEEL_APPLIED;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(phase==EIF_SPLIT_WHEEL_HELD)ewn_samples_publish();   /* before any offer, then while held */
#endif
    if(phase==EIF_SPLIT_WHEEL_LOST||!split_provider_wheel_ready()){
        split_provider_wheel_cancel();
        return phase==EIF_SPLIT_WHEEL_LOST?EIF_SPLIT_OK:EIF_SPLIT_NOT_READY;
    }
    if(phase==EIF_SPLIT_WHEEL_RELEASED){
        if(split_provider_wheel_phase==SPLIT_WHEEL_HOLDING)
            split_provider_wheel_key(EIF_SPLIT_WHEEL_RELEASED);
        split_provider_wheel_phase=SPLIT_WHEEL_ARMED;
        return EIF_SPLIT_OK;
    }
    if(split_provider_wheel_phase!=SPLIT_WHEEL_ARMED)return EIF_SPLIT_OK;
    const EifSplitStatus status=split_provider_wheel_offer(ticket,rows);
    split_provider_wheel_phase=status==EIF_SPLIT_OK?SPLIT_WHEEL_HOLDING:SPLIT_WHEEL_BLOCKED;
    return status;
}

static EifSplitStatus split_provider_wheel_input(EifSplitTicket ticket,uint32_t phase,const EifSplitWheelRows* rows)
{
    return split_provider_apply_wheel_input(ticket,phase,rows,0);
}

HF_MOD_EXPORT int eif_split_equipment_wheel_port_v1(uint32_t version,uint32_t bytes,EifSplitWheelPort* out)
{
    if(!out||bytes!=sizeof *out||version!=EIF_SPLIT_VERSION)return 0;
    *out=(EifSplitWheelPort){.version=EIF_SPLIT_VERSION,.size=sizeof *out,.input=split_provider_wheel_input};
    return 1;
}
#endif

HF_MOD_EXPORT int eif_split_owner_port_v1(uint32_t version,uint32_t bytes,EifSplitPort* out)
{
    if(!out||bytes!=sizeof *out||version!=EIF_SPLIT_VERSION)return 0;
    *out=(EifSplitPort){.version=EIF_SPLIT_VERSION,.size=sizeof *out,
        .resolve_uss=split_provider_resolve_uss,.draw=split_provider_draw,.withdraw=split_provider_withdraw};
    return 1;
}

#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
/* Published on the existing owner thread after native actor and claim setup. */
static int eif_utility_bound;

static int eif_verify_utility_owner(const UssInitOrigin* requester,HfMod* mod,HMODULE image)
{
    if (!eif_utility_registration.committed ||
        (DWORD)InterlockedCompareExchange(&split_provider_thread,0,0)!=GetCurrentThreadId())
        return 0;
    EifSplitTicket ticket = {0};
    if (split_provider_resolve_uss(&ticket)!=EIF_SPLIT_OK)
        return 0;
    return eif_combined_verify(&eif_slots,&eif_utility_registration,&eif_utility_registration.provider,
        &eif_pair_actor.frames,&split_provider_uss_owner,ticket,requester,mod,image,cand_api,GetCurrentThreadId());
}

static void eif_offer_utility_owner(void)
{
    if (eif_utility_bound || !eif_utility_registration.committed)
        return;
    const UssInitOrigin request = eif_utility_registration.declaration.origin;
    const UssInitOrigin provider = eif_utility_registration.provider;
    if (!eif_verify_utility_owner(&request,provider.mod,provider.image))
        return;
    FARPROC entry = GetProcAddress(request.image,USS_REQUESTER_HANDOFF_EXPORT);
    HMODULE image = NULL;
    if (!entry || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)(const void*)entry,&image) ||
        image != request.image)
        return;

    UssRequesterHandoff handoff = {
        .size = sizeof handoff,
        .version = USS_REQUESTER_HANDOFF_VERSION,
        .requester = request,
        .provider_image = provider.image,
        .provider = provider.mod,
        .verify_registration = eif_verify_utility_owner,
        .set_route = eif_split_equipment_route_v1,
    };
    if (!eif_split_owner_port_v1(EIF_SPLIT_VERSION,sizeof handoff.port,&handoff.port) ||
        !eif_split_equipment_wheel_port_v1(EIF_SPLIT_VERSION,sizeof handoff.wheel,&handoff.wheel))
        return;
    eif_utility_bound = ((UssBindRequester)(void*)entry)(&handoff);
    if (eif_utility_bound)
        cand_log("EIF combined requester bound to the current owner");
}
#endif
