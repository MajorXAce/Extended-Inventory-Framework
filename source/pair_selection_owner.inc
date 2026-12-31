#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
#include "temporary_equip_owner.h"
#endif
/* Configured resident members, one owner request. The installed 163 wrappers are the
 * only native state/apply boundary. Storage is never reassigned to a pickup. */
typedef struct PairSelectionMember {
    PickupMemberContext* pickup;
    InventorySlotHandle handle;
    NativeOwnedSelection selection;
    MemberPresentation presentation;
    MemberPresentation hud_successors[2];
    CurrentPresenterReaders readers;
    uint64_t last_refresh;
} PairSelectionMember;

#ifdef EIF_SPLIT_RESIDENT_OWNER
typedef struct PairSelectionBacking {
    PairSelectionMember members[IMR_CAPACITY];
    MemberPresentationSession presentation;
} PairSelectionBacking;
static PairSelectionBacking pair_backing[2];
static CurrentPresenterReaders pair_resident_readers[IMR_CAPACITY];
static uint32_t pair_resident_selectors[IMR_CAPACITY];
static unsigned pair_resident_count;
static struct {
    PairSelectionMember* members;
    MemberPresentationSession* presentation;
#else
static struct {
    PairSelectionMember members[IMR_CAPACITY];
    MemberPresentationSession presentation;
#endif
    PairSelectionMember* pending;
    unsigned thread,attempted,ticking,capturing,in_state,in_apply,readback,child_returned,started_state;
    unsigned prepickup;   /* EIF_TMP_PREPICKUP only: owner opened with both carried positions empty; cleared at the first completed pickup bind */
    unsigned key[IMR_CAPACITY];
    uint64_t epoch,record;
    volatile LONG ready,blocked;
    /* R438: owner-granted read-only current-HUD lease. 0 = revoked; otherwise the grant generation. Written ONLY by InterlockedExchange64/CompareExchange64; a non-owner native HUD thread reads it atomically
     * and never reads any other owner-mutable field. hud_lease_next is owner-thread only (generation counter, never reused). */
    volatile LONG64 hud_lease;uint64_t hud_lease_next;
} pair_selection
#ifdef EIF_SPLIT_RESIDENT_OWNER
    ={.members=pair_backing[0].members,.presentation=&pair_backing[0].presentation}
#endif
;
#ifdef EIF_SPLIT_RESIDENT_OWNER
#define PAIR_READERS(member) (&pair_resident_readers[(member)-pair_selection.members])
#define PAIR_PRESENTATION_SESSION (pair_selection.presentation)
#else
#define PAIR_READERS(member) (&(member)->readers)
#define PAIR_PRESENTATION_SESSION (&pair_selection.presentation)
#endif

#ifdef EIF_SPLIT_RESIDENT_OWNER
static int eif_pair_storage_idle(const InventoryMembershipRegistry* reuse)
{
 if(hic_action_owner.callbacks||hic.lifetime.active||hic.lifetime.scope.busy||pair_selection.pending||
    pair_selection.ticking||pair_selection.capturing||pair_selection.in_state||pair_selection.in_apply)
    return 0;
 /* Resident readers must finish their own owner handoff before reuse. */
 if((nsx.bound&&nsx.resolver.registry==reuse)||(ael.runtime.bound&&ael.runtime.binding.registry==reuse)||
    (hic.bound&&hic.admission.registry==reuse))return 0;
 const PairSelectionBacking* bank=&pair_backing[reuse==&cand_inventory_registry?0:1];
 for(unsigned i=0;i<pair_resident_count;++i){
    const MemberPresentation* live=pair_resident_readers[i].lifecycle;
    if(live&&live->session==&bank->presentation)return 0;
 }
 return 1;
}
#endif

#ifdef EIF_SPLIT_RESIDENT_OWNER
static void pair_hud_lease_revoke(void);
static int psh_owner_idle(void);
static void psh_release_owner(void);
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
static int pair_tmp_owner_idle(void);
static void pair_tmp_release_owner(const InventoryMembershipRegistry*);
#endif
/* Withdraw the existing readers while their backing still names A. The old
 * guard generation remains resident for delayed pre-admission readers. */
static int eif_pair_release_owner(const InventoryMembershipRegistry* reuse)
{
    PairSelectionBacking* next=&pair_backing[reuse==&cand_inventory_registry?0:1];
    if(!eif_pair_storage_idle(reuse)||InterlockedCompareExchange(&pair_selection.blocked,0,0)||!psh_owner_idle())return 0;
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
    if(!pair_tmp_owner_idle())return 0;
#endif
    pair_hud_lease_revoke();
    hic_pause_owner();
    if(hic.bound&&!hrg_drained(&hic_readers))return 0;
    InterlockedExchange(&nsx.enabled,0);
    if(InterlockedCompareExchange(&nsx.writer,0,0))return 0;
    if(ael.runtime.bound&&(!aer_suspend_owner(&ael.runtime)||!active_call_disable()))return 0;
    for(unsigned i=0;i<pair_resident_count;++i){
        CurrentPresenterReaders* readers=&pair_resident_readers[i];
        if(readers->terminal)return 0;
        if(!cpr_withdraw(readers))return 0;
    }
    for(unsigned i=0;i<pair_resident_count;++i){
        MemberPresentation* p=pair_resident_readers[i].lifecycle;
        if(p&&((!atomic_load(&p->retired)&&!mp_retire(p,GetCurrentThreadId()))||
               !cpr_detach_retired(&pair_resident_readers[i])))return 0;
    }
    InterlockedExchange(&pair_selection.ready,0);
    InterlockedExchange(&cand.registered_owner,0);
    InterlockedExchange64(&cand.registered_manager,0);
    psh_release_owner();   /* its records point into the bank that is about to be replaced */
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
    pair_tmp_release_owner(reuse);
#endif
    memset(next,0,sizeof *next);
    pair_selection.members=next->members;
    pair_selection.presentation=&next->presentation;
    pair_selection.attempted=0;
    pair_selection.prepickup=0;
    pair_selection.record=0;
    return 1;
}

static int eif_pair_retire_readers(const InventoryMembershipRegistry* old,const InventoryMembershipRegistry* next)
{
 if(nsx.bound&&nsx.resolver.registry==old&&!nsx_rebind_owner(next))return 0;
 if(ael.runtime.bound&&ael.runtime.binding.registry==old&&
    (!active_call_detach_retired_owner(old)||!aer_detach_retired_owner(&ael.runtime,old)))return 0;
 if(hic.bound&&hic.admission.registry==old&&!hic_detach_retired_owner(old))return 0;
 return 1;
}
#endif

static int pair_owner(void)
{
    return InterlockedCompareExchange(&pair_selection.ready,0,0)&&
        pair_selection.thread==GetCurrentThreadId();
}

/* R438: any thread. Takes effect for every non-owner HUD decision after it returns. Idempotent; a later grant gets a NEW generation. */
static void pair_hud_lease_revoke(void){InterlockedExchange64(&pair_selection.hud_lease,0);}
static uint64_t pair_hud_lease_snapshot(void)
{return (uint64_t)InterlockedCompareExchange64(&pair_selection.hud_lease,0,0);}

#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
static int pair_identity_at(unsigned* pio_out)   /* R467: the SAME predicate text; each top-level && operand is preceded by its 1-based position (PIO_AT). pio_out may be NULL. */
#else
static int pair_identity(void)
#endif
{
    const EifActorStorage* actor=&eif_pair_actor;
    const InventoryMembershipRegistry* registry=cand_registry();
    /* R572: a member's absence is not owner/session loss. ADS and presenter
     * enable flags belong to their actual consumers, not native draw authority. */
    return PIO_AT(1,pair_owner())&&
#ifdef EIF_SPLIT_RESIDENT_OWNER
        (!eif_resident_owner_unavailable||hic_action_owner.callbacks)&&
#endif
        PIO_AT(2,!cand.stopped)&&PIO_AT(3,!cand_session.runtime.retired)&&
        PIO_AT(4,!InterlockedCompareExchange(&cand_session.retired,0,0))&&
        PIO_AT(5,!InterlockedCompareExchange(&pair_selection.blocked,0,0))&&
        PIO_AT(6,cand_session.epoch_cell==pair_selection.epoch)&&
        PIO_AT(7,eif_actor_storage==actor&&actor->published&&!actor->closed)&&
        PIO_AT(8,eif_actor_source_current(actor))&&
        PIO_AT(9,registry&&!registry->retired&&registry->thread==pair_selection.thread&&
            registry->session==pair_selection.epoch&&registry->incarnation)&&
        PIO_AT(10,actor->frames.registry==registry&&actor->frames.members==actor->members&&
            actor->members&&actor->frames.count==actor->count&&
            actor->count&&actor->count<=IMR_CAPACITY&&
            !actor->frames.admission.closed&&!actor->frames.admission.lost&&
            actor->frames.thread==pair_selection.thread&&actor->thread==pair_selection.thread&&
            actor->frames.context.session==pair_selection.epoch&&actor->frames.context.incarnation==registry->incarnation&&
            actor->raw.epoch==pair_selection.epoch)&&
        PIO_AT(11,actor->raw.actor==registry->owner.binding.owner&&
            actor->raw.inventory_manager==registry->owner.binding.manager&&
            actor->raw.record==pair_selection.record);
}
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
static int pair_identity(void){return pair_identity_at(NULL);}   /* every other caller: unchanged result, no observation */
#endif
/* EIF-SAMPLES-028 receipt (observation only, never a decision input): the SAME eleven operands as pair_identity(), each evaluated on its own; bit n-1 set = operand n is
 * false. A zero mask means pair_identity() is true. Kept next to pair_identity so a change to one is reviewed with the other. */
static unsigned pair_identity_fail_mask(void)
{
    const EifActorStorage* actor=&eif_pair_actor;
    const InventoryMembershipRegistry* registry=cand_registry();
    unsigned m=0;
    if(!pair_owner())m|=1u<<0;
    if(cand.stopped)m|=1u<<1;
    if(cand_session.runtime.retired)m|=1u<<2;
    if(InterlockedCompareExchange(&cand_session.retired,0,0))m|=1u<<3;
    if(InterlockedCompareExchange(&pair_selection.blocked,0,0))m|=1u<<4;
    if(cand_session.epoch_cell!=pair_selection.epoch)m|=1u<<5;
    if(!(eif_actor_storage==actor&&actor->published&&!actor->closed))m|=1u<<6;
    if(!eif_actor_source_current(actor))m|=1u<<7;
    if(!(registry&&!registry->retired&&registry->thread==pair_selection.thread&&registry->session==pair_selection.epoch&&registry->incarnation))m|=1u<<8;
    if(!(registry&&actor->frames.registry==registry&&actor->frames.members==actor->members&&actor->members&&actor->frames.count==actor->count&&actor->count&&
         actor->count<=IMR_CAPACITY&&!actor->frames.admission.closed&&!actor->frames.admission.lost&&actor->frames.thread==pair_selection.thread&&
         actor->thread==pair_selection.thread&&actor->frames.context.session==pair_selection.epoch&&actor->frames.context.incarnation==registry->incarnation&&
         actor->raw.epoch==pair_selection.epoch))m|=1u<<9;
    if(!(registry&&actor->raw.actor==registry->owner.binding.owner&&actor->raw.inventory_manager==registry->owner.binding.manager&&actor->raw.record==pair_selection.record))m|=1u<<10;
    return m;
}
static int pair_session_current(void)
{
    HfSession current={0};
    if(!pair_identity()||!eif_pair_actor.api||!eif_pair_actor.api->session)return 0;
    eif_pair_actor.api->session(cand_mod,&current);
    /* A change of role is not a fault. Unterminated host text is unknown. */
    return pair_identity()&&asr_session_equal(&current,&current)&&current.role<=HF_SESSION_JOINER;
}
#ifndef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
/* The release profile admits Samples creation in solo or host sessions. */
static int pair_session_hosting(void)
{
    HfSession current={0};
    if(!pair_session_current())return 0;
    eif_pair_actor.api->session(cand_mod,&current);
    return current.role<=HF_SESSION_HOST;
}
#endif

static void pair_guard(void)
{
    InterlockedExchange(&pair_selection.blocked,1);
    pair_hud_lease_revoke();   /* R438: stop, fault and every hook-side guard revoke the non-owner HUD lease before closing the members */
#ifdef EIF_SPLIT_RESIDENT_OWNER
    for(unsigned i=0;i<IMR_CAPACITY;++i)cpr_terminal(&pair_resident_readers[i]);
    if(InterlockedCompareExchange(&pair_selection.ready,0,0)&&pair_selection.thread==GetCurrentThreadId())
        for(unsigned i=0;i<eif_pair_actor.count;++i)mp_guard(&pair_selection.members[i].presentation);
#else
    if(InterlockedCompareExchange(&pair_selection.ready,0,0))
        for(unsigned i=0;i<eif_pair_actor.count;++i){
            cpr_terminal(PAIR_READERS(&pair_selection.members[i]));
            mp_guard(&pair_selection.members[i].presentation);
        }
#endif
}

static void pair_fault(const char* reason)
{
    PairSelectionMember* owner=pair_selection.pending;
    pair_guard();
    if(owner&&(nsc_outstanding(&owner->selection)||(pair_selection.started_state&&
       owner->selection.state==NSC_COMMITTED)))
        nsc_retire(&owner->selection,NSC_FAILED,NSC_RETIRED_BY_CALLER);
    pair_selection.pending=NULL;
    cand_stop(reason);
}

static PairSelectionMember* pair_active(void)
{
    PairSelectionMember* active=NULL;
    for(unsigned i=0;i<eif_pair_actor.count;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        if(!member->pickup->runtime.extra.active)continue;
        if(active)return NULL;
        active=member;
    }
    return active;
}

/* Owner-local native association reads the completed current PFC occupant.
 * member->handle remains the retired immutable presentation identity.
 * No sibling capture, active-marker admission or SDK
 * effect. Fresh native owner/member evidence is still obtained by the caller. */
static int pair_member_current(const PairSelectionMember* member)
{
 const PickupMemberContext* p;
 if(!member||!pair_identity()||!member->presentation.bound_once)return 0;
 unsigned found=0,index=IMR_CAPACITY;
 for(unsigned i=0;i<eif_pair_actor.count;++i)if(member==&pair_selection.members[i]){++found;index=i;}
 if(found!=1||!(p=member->pickup)||p->owner!=&eif_pair_actor.frames||
    !p->completion.full_native_returned||!cp_receipt(&p->runtime.adapter,&p->completion,pair_selection.thread)||
    p->selector!=eif_pair_actor.selectors[index]||
    pfc_target(&eif_pair_actor.frames,p->registered)!=p)return 0;
 return p->selector>=IMR_FIRST_EXTRA_SELECTOR&&p->selector!=UINT32_MAX&&
    extra_slot_selector(&p->runtime.extra)==p->selector&&
    cand_registry()->entries[p->registered.index].selector==p->selector&&
    p->runtime.platform.resource==binding_u64(p->operation.evidence.descriptor);
}
static PairSelectionMember* pair_selector(uint32_t);

static int pair_capture_role(PairSelectionMember* member,ExtraPlatformCapture* capture,unsigned outgoing)
{
    volatile int valid=0;InventorySlotHandle observed;
    if(pair_selection.capturing||!capture||!pair_member_current(member))return 0;
    observed=member->pickup->registered;
    pair_selection.capturing=1;
    __try {
        if(!pair_session_current()||
           !pfc_capture_role(&member->pickup->runtime,member->pickup->operation.evidence.member.entity,capture,outgoing))__leave;
        valid=pair_session_current()&&pair_member_current(member)&&
            imr_handle_equal(observed,member->pickup->registered)&&capture->valid&&
            extra_slot_current(&member->pickup->runtime.extra,&capture->evidence)&&
            capture->evidence.parent==capture->inventory.avatar&&
            capture->evidence.owner.binding.owner==capture->inventory.avatar&&
            capture->evidence.owner.binding.manager==capture->inventory.roots[2]&&
            capture->action.action.record==pair_selection.record;
    } __finally {pair_selection.capturing=0;}
    return valid;
}
static int pair_capture(PairSelectionMember* member,ExtraPlatformCapture* capture)
{return pair_capture_role(member,capture,0);}

static int pair_nsc_capture(void* user,NscCapture* output)
{
    PairSelectionMember* member=user;
    ExtraPlatformCapture* cap=&cand_nsc_platform;
    cand_nsc_platform_valid=0;
    if(pair_selection.pending!=member||!pair_capture(member,cap))return 0;
    if(pair_selection.readback&&cap->inventory.active_selector==member->selection.requested&&
       !pair_selection.child_returned)return 0;
    *output=(NscCapture){0};
    output->evidence=cap->evidence;
    output->selected=cap->inventory.active_selector;output->held=cap->inventory.held;
    output->record_known=1;output->mode=u32at(cap->action.row+4);output->phase=u32at(cap->action.row+16);
    output->pending=u32at(cap->action.row+20);output->timer_bits=u32at(cap->action.row+24);
    output->flag47=(u32at(cap->action.flags+12)>>15)&1;
    cand_nsc_platform_valid=1;
    return 1;
}

static int pair_boundary(void* user,const NscCapture* cap,const NscEntryCall* call)
{
    PairSelectionMember* member=user;
    return pair_selection.pending==member&&pair_selection.started_state&&
        cand_boundary(&member->selection,cap,call)&&pair_session_current();
}

/* Owner-only. The HUD and Equipment label borrow successor banks through CPR.
 * Initial presentation remains immutable for the older diagnostic consumers. */
static MemberPresentation* pair_hud_presentation(PairSelectionMember* member)
{return PAIR_READERS(member)->lifecycle?PAIR_READERS(member)->lifecycle:&member->presentation;}

static int pair_pickup_readers_closed(PairSelectionMember* member)
{
 const MemberPresentation* current=pair_hud_presentation(member);
 return current&&cpr_drained(PAIR_READERS(member))&&!atomic_load(&current->ready)&&
    atomic_load(&current->retired);
}

static MemberPresentation* pair_hud_bind_current(PairSelectionMember* member)
{
 PickupMemberContext* pickup=member->pickup;
 MemberPresentation* previous=pair_hud_presentation(member);
 MemberPresentation* next;
 const InventorySlotHandle current=pickup->registered;
 if(imr_handle_equal(previous->handle,current))return previous;
#if UPR_HUD_DRAW
 /* This diagnostic identifies the first immutable presentation by design. */
 return NULL;
#endif
 if(!pair_member_current(member)||!pair_pickup_readers_closed(member)||
    current.serial<=previous->handle.serial||!pickup->ledger.consumed||
    !pickup->generation.previous.released.valid)return NULL;
 /* Old admission remains closed. Only the inactive bank can be reconstructed,
  * with no raw references escaping the drained CPR generation. Neither the
  * transport generation nor the initial presentation is reset. */
 next=previous==&member->hud_successors[0]?&member->hud_successors[1]:&member->hud_successors[0];
 memset(next,0,sizeof *next);
 if(!mp_init(next,PAIR_PRESENTATION_SESSION,pair_selection.thread,pickup->selector,
             previous->publication.max_age_limit))return NULL;
 next->handle=current;
 next->registration=pickup->operation.registration;
 next->registered_entity=pickup->operation.evidence.member.entity;
 next->owner=current.owner;next->bound_once=1;
 if(!cpr_open(PAIR_READERS(member),next,pair_selection.thread,pair_selection.epoch,next->registration))return NULL;
 return next;
}
static int pair_pickup_successor_drained(PickupMemberContext* pickup)
{
 if(!pair_identity()||pair_selection.pending||pair_selection.capturing||pair_selection.in_state||
    pair_selection.in_apply||pair_selection.ticking||ro_depth||hic_action_owner.callbacks||
    cand_presenter_depth||ael.runtime.busy||nsx.writer)return 0;
 for(unsigned i=0;i<eif_pair_actor.count;++i){
  PairSelectionMember* member=&pair_selection.members[i];
  if(member->pickup==pickup){
   const AerRuntime* ads=&ael.runtime;
   if(ads->bound&&i<ads->binding.count&&!InterlockedCompareExchange(&ael.runtime.blocked,0,0)&&
      imr_handle_equal(ads->binding.slots[i].handle,pickup->registered)&&
      (!ads->withdrawn[i]||!imr_handle_equal(ads->retained[i].handle,pickup->registered)))return 0;
   return pair_pickup_readers_closed(member);
  }
 }
 return 0;
}

/* Owner start/publish, shared by the member-readiness path and the pre-pickup branch.
 * Start binds the presentation session and initializes every configured member context
 * (none needs a completed pickup: unopened members are initialized the same way today).
 * Publish makes the owner ready; it is always the last step. */
static int pair_owner_start(InventoryMembershipRegistry* registry,unsigned thread)
{
    if(pair_selection.attempted||!cand_presenter_clean()||!eif_pair_actor.raw.record)return 0;
    pair_selection.attempted=1;
    pair_selection.thread=thread;pair_selection.epoch=cand_session.epoch_cell;
    pair_selection.record=eif_pair_actor.raw.record;
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(!pair_resident_count){
        memcpy(pair_resident_selectors,eif_pair_actor.selectors,sizeof pair_resident_selectors);
        pair_resident_count=eif_pair_actor.count;
    }
#endif
    if(!mps_bind(PAIR_PRESENTATION_SESSION,registry,thread,pair_selection.epoch))return 0;
    for(unsigned i=0;i<eif_pair_actor.count;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        PickupMemberContext* pickup=&eif_pair_actor.members[i];
        NscOps ops={member,pair_nsc_capture,cand_nsc_now,cand_nsc_thread,pair_boundary};
        member->pickup=pickup;pair_selection.key[i]=1;
        if(!nsc_init(&member->selection,&pickup->runtime.extra,&pickup->entry,&ops,
                     thread,pair_selection.epoch,CAND_REQUEST_TIMEOUT_MS)||
           !mp_init(&member->presentation,PAIR_PRESENTATION_SESSION,thread,pickup->selector,1000)||
           (!PAIR_READERS(member)->owner_thread&&!cpr_init(PAIR_READERS(member),thread)))return 0;
    }
    return 1;
}
static void pair_owner_publish(InventoryMembershipRegistry* registry)
{
    InterlockedExchange64(&cand.registered_manager,(LONG64)registry->owner.binding.manager);
    InterlockedExchange(&cand.registered_owner,(LONG)registry->owner.binding.owner);
    InterlockedExchange(&pair_selection.ready,1);
}

#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
static int pair_tmp_read(void* user,uint64_t at,void* out,unsigned bytes)
{(void)user;return cand_api&&cand_api->read((uintptr_t)at,out,bytes)==0;}
/* Pre-pickup qualification: the same actor/session/record identity eif_pair_pickup_handles
 * and pair_identity use, with the completed-pickup count NOT required. Refuses if any member
 * shows a completed or active pickup (those take the member path), and requires the retained
 * owner BoundSnapshot to be a live same-owner native key (entity_instance_capture). It
 * publishes no member, handle or presentation and claims no pickup. */
static int pair_prepickup_actor(InventoryMembershipRegistry* registry)
{
    const EifActorStorage* actor=&eif_pair_actor;
    EifTmpOwner owner={0};
    if(eif_actor_storage!=actor||!actor->published||actor->closed||actor->busy||actor->frames.busy||
       actor->thread!=GetCurrentThreadId()||!registry||registry->retired||actor->frames.registry!=registry||
       actor->frames.members!=actor->members||!actor->count||actor->count>IMR_CAPACITY||
       actor->frames.count!=actor->count||!eif_actor_source_current(actor)||
       registry->thread!=actor->thread||registry->session!=cand_session.epoch_cell||
       actor->raw.epoch!=registry->session||!registry->incarnation||!actor->raw.record||
       actor->raw.actor!=registry->owner.binding.owner||actor->raw.inventory_manager!=registry->owner.binding.manager)return 0;
    for(unsigned i=0;i<actor->count;++i){
        const PickupMemberContext* member=&actor->members[i];
        if(member->selector!=actor->selectors[i]||(!actor->frames.policy&&member->runtime.platform.resource!=actor->resources[i])||
           member->completion.full_native_returned||member->runtime.extra.active)return 0;
    }
    return eif_tmpown_bind(&owner,pair_tmp_read,NULL,&registry->owner,registry->owner.binding.owner,
                           registry->incarnation,(const void*)(uintptr_t)actor->raw.record,0)==EIF_TMPOWN_OK;
}
/* Returns the pair_open result. Not ready yet: open the owner exactly as the member path does,
 * minus the (empty) handle bind. Already ready: nothing to do until a pickup completes. */
static int pair_open_prepickup(InventoryMembershipRegistry* registry,unsigned thread,unsigned ready)
{
    if(ready)return 1;
    if(!pair_prepickup_actor(registry))return 1;      /* unqualified: stay closed, exactly as before */
    if(!pair_owner_start(registry,thread))return 0;
    pair_selection.prepickup=1;
    pair_owner_publish(registry);
    return 1;
}
#endif

/* Selection is owned by the actor registry. Presentation guards exist at
 * startup, but each one is opened once, only on its own completed pickup. */
static int pair_open(void)
{
    const unsigned thread=GetCurrentThreadId();
    InventoryMembershipRegistry* registry=cand_registry();
    InventorySlotHandle handles[IMR_CAPACITY];
    unsigned ready=(unsigned)InterlockedCompareExchange(&pair_selection.ready,0,0);
    unsigned unopened;
    for(unopened=0;unopened<eif_pair_actor.count;++unopened)if(!pair_selection.members[unopened].presentation.bound_once)break;
    if(unopened==eif_pair_actor.count)return 1;
    if(cand.stopped||InterlockedCompareExchange(&pair_selection.blocked,0,0)||
       (ready&&!pair_identity()))return 1;
    if(!eif_pair_pickup_handles(handles,NULL)){
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
        return pair_open_prepickup(registry,thread,ready);
#else
        return 1;
#endif
    }
    if(!ready){
        if(!pair_owner_start(registry,thread))return 0;
    }
    for(unsigned i=0;i<eif_pair_actor.count;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        if(member->presentation.bound_once||!handles[i].serial)continue;
        if(pfc_target(&eif_pair_actor.frames,handles[i])!=member->pickup)return 0;
        member->handle=handles[i];
        member->presentation.handle=handles[i];
        member->presentation.registration=member->pickup->operation.registration;
        member->presentation.registered_entity=member->pickup->operation.evidence.member.entity;
        member->presentation.owner=registry->owner.binding.owner;
        member->presentation.bound_once=1;
        pair_selection.prepickup=0;   /* a real pickup: the member path owns the owner from here */
#ifdef EIF_SPLIT_RESIDENT_OWNER
        if(PAIR_READERS(member)->incarnation&&PAIR_READERS(member)->incarnation!=handles[i].incarnation){
            if(!cpr_rebind_owner(PAIR_READERS(member),&member->presentation,thread,pair_selection.epoch,
                                 member->presentation.registration))return 0;
        }else
#endif
        if(!cpr_open(PAIR_READERS(member),&member->presentation,thread,pair_selection.epoch,
                     member->presentation.registration))return 0;
    }
    if(!ready)pair_owner_publish(registry);
    return 1;
}

#if UPR_HUD_DRAW
static void upr_hud_bind_seam(PairSelectionMember* member,uint32_t request,unsigned draw);
static int pair_start(PairSelectionMember* member,uint32_t request,void** record)
{
    ExtraPlatformCapture before={0};
    PnaResult native={0};
    unsigned draw=request!=3;
    volatile int started=0;
    if(!record||!pair_identity()||pair_selection.pending||pair_selection.capturing||!member||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)||
       InterlockedCompareExchange(&cand.bridge_failed,0,0))return 0;
    if(draw&&(!ael.runtime.bound||!ael.runtime.binding.slots[member-pair_selection.members].selector||
             !nsx.bound||!InterlockedCompareExchange(&nsx.enabled,0,0)||
             InterlockedCompareExchange(&nsx.blocked,0,0)))return 0;
    pair_selection.pending=member;
    pair_hud_lease_revoke();   /* R438: a transition is pending: no non-owner HUD read is admitted from here until the owner publishes again */
    __try {
        if(!pair_capture(member,&before)||!before.evidence.settled||!before.interaction_admissible||
           (draw?(before.inventory.active_selector<1||before.inventory.active_selector>6):
                 (before.inventory.active_selector!=member->pickup->selector||
                  before.inventory.held!=before.evidence.member.entity))||
           !cand_native_pin(cand_session.runtime.platform.game+0xa93e90,extra_state_pin,sizeof extra_state_pin)||
           !pair_identity())__leave;
        if(draw&&!pna_check(cand_presentation_read,NULL,cand_session.runtime.platform.game,
                           cand_session.runtime.platform.game_size,before.evidence.member.entity,
                           binding_u64(before.evidence.descriptor),&native))__leave;
        if(!pair_session_current())__leave;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
        if(draw&&!pfc_claim_draw(&eif_pair_actor.frames,member->pickup,member->pickup->registered,&before.evidence))__leave;
#endif
        for(unsigned i=0;i<eif_pair_actor.count;++i)
            (void)mp_withdraw(&pair_selection.members[i].presentation,pair_selection.thread);
        pair_selection.child_returned=pair_selection.started_state=0;
        if(nsc_request(&member->selection,request)!=NSC_OK||!pair_session_current())__leave;
        *record=(void*)(uintptr_t)pair_selection.record;
        started=1;
        UPR_HUD_BIND_SEAM(member,request,draw);
    } __finally {
        if(!started){
            if(AbnormalTermination()||nsc_outstanding(&member->selection))pair_fault("PAIR_REQUEST_INTERRUPTED");
            else pair_selection.pending=NULL;
        }
    }
    return started;
}

static int pair_equip_prepare(uint32_t selector,void** record)
{
    if(!record)return 0;
    *record=NULL;
    return pair_start(pair_selector(selector),selector,record);
}

#else
/* The requested capture cannot prove another extra is held. Rejoin the
 * existing native owner/row/action to the actual current outgoing member.
 * Only key admission needs settled; the native apply may legitimately defer. */
static int pair_direct_outgoing(PairSelectionMember* requested,const ExtraPlatformCapture* incoming,
                                ExtraPlatformCapture* outgoing,unsigned settled)
{
    PairSelectionMember* held=pair_selector(incoming->inventory.active_selector);
    const InventorySlotHandle handle=requested->pickup->registered;
    return held&&held!=requested&&pair_capture(held,outgoing)&&
        (!settled||outgoing->evidence.settled)&&
        outgoing->inventory.active_selector==incoming->inventory.active_selector&&
        outgoing->inventory.held==incoming->inventory.held&&
        outgoing->inventory.held==outgoing->evidence.member.entity&&
        outgoing->inventory.row_address==incoming->inventory.row_address&&
        !memcmp(&outgoing->action,&incoming->action,sizeof outgoing->action)&&
        pair_member_current(requested)&&imr_handle_equal(handle,requested->pickup->registered);
}

#ifdef EIF_EMPTY_OUTGOING_RETURN
static int pair_empty_outgoing(uint32_t selector);
static unsigned pair_empty_outgoing_bridge(unsigned kind,const ExtraRegisterFrame* frame,uint32_t selector);
#endif
#if !UPR_HUD_DRAW
static int pair_tmp_is_outgoing(const ExtraPlatformCapture* incoming);
/* The outgoing role for a return to a registered utility. A carried member holds the hand: the existing direct-outgoing proof.
 * The held registered TEMPORARY (EIF-TMP) has no PairSelectionMember, so the same role is proven by the adapter's own hold:
 * its token is active in the HELD phase, the owner row selects the registered selector, and the actual hand is the exact
 * temporary. The existing routing then carries the request unchanged; the swap module withdraws that temporary. */
static int pair_outgoing_proof(PairSelectionMember* requested,const ExtraPlatformCapture* incoming,
                               ExtraPlatformCapture* outgoing,unsigned settled)
{
    if(pair_direct_outgoing(requested,incoming,outgoing,settled))return 1;
#ifdef EIF_EMPTY_OUTGOING_RETURN
    if(!valid_id(incoming->inventory.held)&&pair_empty_outgoing(incoming->inventory.active_selector)){
        *outgoing=*incoming;
        return 1;
    }
#endif
    if(!pair_tmp_is_outgoing(incoming)||!pair_member_current(requested)||
       !imr_handle_equal(requested->pickup->registered,requested->pickup->registered))return 0;
    *outgoing=*incoming;return 1;
}
#else
#define pair_outgoing_proof pair_direct_outgoing
#endif

enum PairDrawResult { PAIR_DRAW_REFUSED, PAIR_DRAW_ADMITTED, PAIR_DRAW_ALREADY_HELD };

#ifdef EIF_FRAME_CONTEXT_PREPARATION
static int ngr_wield_reselect(uint32_t selector,uint32_t held);
#else
#define ngr_wield_reselect(selector,held) 0
#endif
static enum PairDrawResult pair_equip_preflight(uint32_t selector,void** record,int allow_held)
{
    PairSelectionMember* member;
    InventorySlotHandle requested;
    ExtraPlatformCapture before={0},outgoing={0};
    PnaResult native={0};
    if(!record)return PAIR_DRAW_REFUSED;
    *record=NULL;
    if(!pair_identity()||pair_selection.in_state||pair_selection.in_apply||pair_selection.capturing||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0))
        return PAIR_DRAW_REFUSED;
    member=pair_selector(selector);
    if(!member)return PAIR_DRAW_REFUSED;
    requested=member->pickup->registered;
    /* The key identifies the current registration. The native requested-member
     * continuation consumes its own actual frame and revalidates membership. */
    if(!pair_capture(member,&before)||!before.interaction_admissible||
       (!allow_held&&before.inventory.active_selector==selector&&!ngr_wield_reselect(selector,before.inventory.held))||
       (before.inventory.active_selector<IMR_FIRST_EXTRA_SELECTOR&&
        (!before.evidence.settled||before.inventory.active_selector<1||before.inventory.active_selector>6))||
       !pna_check(cand_presentation_read,NULL,cand_session.runtime.platform.game,
                  cand_session.runtime.platform.game_size,before.evidence.member.entity,
                  binding_u64(before.evidence.descriptor),&native)||
       !cand_native_pin(cand_session.runtime.platform.game+0xa93e90,extra_state_pin,sizeof extra_state_pin)||
       !pair_session_current()||!pair_member_current(member)||
       !imr_handle_equal(requested,member->pickup->registered)||
       (before.inventory.active_selector>=IMR_FIRST_EXTRA_SELECTOR&&
        before.inventory.active_selector!=selector&&!pair_outgoing_proof(member,&before,&outgoing,1))||
       !nsx.bound||!InterlockedCompareExchange(&nsx.enabled,0,0)||InterlockedCompareExchange(&nsx.blocked,0,0)||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0))
        return PAIR_DRAW_REFUSED;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
    if(!pfc_claim_draw(&eif_pair_actor.frames,member->pickup,requested,&before.evidence))return PAIR_DRAW_REFUSED;
#endif
    if(before.inventory.active_selector==selector&&!ngr_wield_reselect(selector,before.inventory.held))
        return before.evidence.settled&&before.inventory.held==before.evidence.member.entity?
            PAIR_DRAW_ALREADY_HELD:PAIR_DRAW_REFUSED;
    *record=(void*)pair_selection.record;
    return PAIR_DRAW_ADMITTED;
}

static int pair_equip_prepare(uint32_t selector,void** record)
{
    return pair_equip_preflight(selector,record,0)==PAIR_DRAW_ADMITTED;
}
#endif

static void pair_finish(NscReason result)
{
    PairSelectionMember* owner=pair_selection.pending;
    if(!owner)return;
    if(!pair_session_current()||(result!=NSC_OK&&result!=NSC_CANCELLED)||
       (result==NSC_CANCELLED&&pair_selection.child_returned)){
        pair_fault("PAIR_READBACK_REFUSED");return;
    }
    if(result==NSC_OK&&owner->selection.state==NSC_COMMITTED&&
       owner->selection.requested==owner->pickup->selector)
        pfc_confirmed_wield(owner->pickup);
    if(result==NSC_CANCELLED||owner->selection.state==NSC_COMMITTED)pair_selection.pending=NULL;
}

/* Native owns paired temporary request admission, scheduling and completion.
 * EIF checks only the identity needed by its existing history/slot services.
 * Normal return is neither native success nor an EIF deferred action. */
/* Reuse ordinary pair transition publication withdrawal, without a selection
 * request or temporary authority. Only the existing fresh producer may renew. */
static void pair_native_before_effect(void)
{
    pair_hud_lease_revoke();
    for(unsigned i=0;i<eif_pair_actor.count;++i)
        (void)mp_withdraw(pair_hud_presentation(&pair_selection.members[i]),pair_selection.thread);
}
/* A cached EIF selection result must not overrule a newer native selection.
 * This updates only that cache: selected stock1..6 is evidence that this extra
 * is no longer selected, independent of hand animation, pending phase or timer.
 * The interaction/effect gate is not a selection field; full capture identity
 * remains required. No arm completion, entry, effect permit or registration is produced. */
static int pair_note_native_selection(PairSelectionMember* member,const ExtraPlatformCapture* current)
{
    PickupMemberContext* pickup;
    if(!member||!current||!current->valid||
       !pair_identity()||pair_selection.pending||pair_selection.in_state||pair_selection.in_apply||
       pair_selection.capturing||pair_active()!=member||nah.attempted||nar.waiting||ro_native_exception||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0)||
       InterlockedCompareExchange(&cand.guard_record,0,0))return 0;
    pickup=member->pickup;
    if(pickup->entry.active||pickup->entry.interrupted||nsc_outstanding(&member->selection)||
       !imr_handle_equal(pickup->registered,pickup->operation.handle)||
       pickup->operation.state!=&pickup->runtime.extra||pickup->operation.registration!=pickup->runtime.extra.registration||
       pickup->operation.lifetime!=pickup->lifetime||!extra_slot_current(&pickup->runtime.extra,&current->evidence)||
       current->action.action.record!=pair_selection.record||
       current->evidence.owner.binding.row!=current->inventory.row_address||
       current->evidence.owner.binding.owner!=current->inventory.avatar||
       current->inventory.active_selector<1||current->inventory.active_selector>6)return 0;
    /* Withdraw existing readers first. Registration, entry and native state are
     * untouched; only the existing fresh producer may publish a member again. */
    pair_native_before_effect();
    return extra_slot_note_selection(&pickup->runtime.extra,pickup->operation.registration,&current->evidence,0);
}

/* Ordinary callbacks can precede the owner tick. Reuse the same qualified
 * reader there, without a timer or polling. A failed read is not retried by
 * this callback; normal managed mutation preflight still requires fresh data. */
static int pair_refresh_native_selection(PairSelectionMember* member)
{
    ExtraPlatformCapture current={0};int result=0;
    __try {
        if(!pair_capture(member,&current)){pair_native_before_effect();result=-1;}
        else result=pair_note_native_selection(member,&current);
    } __finally {if(AbnormalTermination())pair_fault("PAIR_NATIVE_SELECTION_UNWIND");}
    return result;
}

static unsigned pair_resupply_reason;
static void pair_state_forward(PairSelectionMember*,void*,uint32_t,uint32_t,uint64_t);
static int pair_resupply_state(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
    PairSelectionMember* member=pair_active();
    ExtraPlatformCapture current={0};unsigned use_history=0;
    volatile unsigned native_returned=0;
    pair_resupply_reason=0;
    if(requested!=5||flags){pair_resupply_reason=1;return 0;}
    if(caller!=cand_session.runtime.platform.game+0xa8f89f){pair_resupply_reason=3;return 0;}
    if(pair_selection.pending||pair_selection.in_state||pair_selection.in_apply||nah.attempted||nar.waiting||
       (cand.nsc_ready&&nsc_outstanding(&cand_nsc))){pair_resupply_reason=4;return 0;}
    pair_native_before_effect();
    /* These checks qualify only EIF's history/expanded-slot input. The caller
     * already offered a native request; unavailable extension data must not
     * turn into a temporary EIF action or consume that request. */
    if(!member)pair_resupply_reason=2;
    else if(cand.stopped||hic_history_suspended()||!hic.setup_ok||hic.failed||!ro_owner_thread())pair_resupply_reason=6;
    else if(!pair_capture(member,&current)||!current.interaction_admissible||!current.valid)pair_resupply_reason=7;
    else if(current.action.action.record!=(uintptr_t)record)pair_resupply_reason=8;
    else if(!hic_owner_common(record,&current))pair_resupply_reason=9;
    else use_history=1;
    __try {
        if(use_history)pair_state_forward(member,record,requested,flags,caller);
        else ro_state_with_caller(record,requested,flags,caller);
        native_returned=1;
    } __finally {if(!native_returned)pair_fault("NATIVE_TEMPORARY_STATE_UNWIND");}
    if(use_history){hic.last_mode=hic.lifetime.before.words.mode;hic.last_recent=hic.memory.recent.selector;hic.last_weapon=hic.memory.weapon.selector;}
    return 1;
}

/* R338: forward a paired draw/return state request through the history request lifetime when history can be bound; otherwise forward directly (sealed behaviour).
 * pair_history_forward tells hic_original to call the native state directly: the pair dispatcher already admitted this request through its own selection coordinator. */
static unsigned pair_history_wrapped;
/* R338: periodic history refresh evidence for the paired owner. Prefer the active member, then the member the history memory names as recent, then the first resident member. */
static int pair_refresh_capture(const InventoryHistory* view,ExtraPlatformCapture* output,ExtraSlotEvidence* evidence)
{
 ExtraPlatformCapture other={0};unsigned captured=0;
 if(!pair_owner()||!view||!output||!evidence)return 0;
 for(unsigned field=0;field<2;++field){
  const InventoryHistoryRef* ref=field?&view->weapon:&view->recent;PairSelectionMember* member=NULL;
  ExtraPlatformCapture* current=captured?&other:output;
  if(!ref->extra)continue;
  if(ih_ref_departed(cand_registry(),ref))continue;
  if(field&&view->recent.extra&&imr_handle_equal(ref->handle,view->recent.handle)&&ref->registration==view->recent.registration){evidence[1]=evidence[0];continue;}
  for(unsigned i=0;i<eif_pair_actor.count;++i)if(imr_handle_equal(ref->handle,pair_selection.members[i].pickup->registered)&&ref->registration==pair_selection.members[i].pickup->operation.registration)member=&pair_selection.members[i];
  if(!member||!pair_capture(member,current)||!current->valid)return 0;
  if(captured&&(!entity_instance_same_lifetime(&output->evidence.owner.instance,&current->evidence.owner.instance)||
     !snapshot_binding_equal(&output->evidence.owner.binding,&current->evidence.owner.binding)))return 0;
  evidence[field]=current->evidence;++captured;
 }
 return captured!=0;
}
static void pair_history_invoke(void* record,uint32_t requested,uint32_t flags)
{
    Reader reader={0};
    ++pair_history_wrapped;pair_history_forward=1;
    __try {
        ++hic.requests;hic.last_request=requested;hic.helper.services.now_ms=CAND_NOW();reader.api=cand_api;reader.slot=-1;
        (void)hrl_invoke(&hic.lifetime,&reader,record,requested,flags,cand_session.epoch_cell);
    } __finally {pair_history_forward=0;}
}

static void pair_state_forward(PairSelectionMember* owner,void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
    ExtraPlatformCapture current={0};
    if(!pair_history_enabled||!hic.setup_ok||hic.failed||cand.stopped||hic_history_suspended()||!ro_owner_thread()||nah.attempted||
       !pair_capture(owner,&current)||!current.valid||current.action.action.record!=(uintptr_t)record||!hic_owner_common(record,&current)){
        ro_state_with_caller(record,requested,flags,caller);return;
    }
    pair_history_invoke(record,requested,flags);
}
/* R342: same-member paired cancel. Only a COMPLETED synchronous arm that still holds its own unconsumed history receipt (R340) and is waiting for a return (nar.waiting) may
 * reach the existing nrr/nhr/ntr contract, using the member context pinned at the arm. The receipt is consumed when the return is claimed (one return per arm, no repeat, no rearm here).
 * pair_return_reason: 0 claimed; 1 requested!=departing selector; 2 caller not a cancel/return caller; 3 no waiting arm; 4 no valid receipt; 5 busy/not owner thread; 6 admission refused. */
static unsigned pair_return_reason,pair_return_claims,pair_return_applies;
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
/* R399: copy already-owned scalars of the return adapter. No native read, no predicate re-evaluation, no pointer retained. */
static void upr_status_fill(UprStatus* st)
{
    st->token=nrr.adapter.entry_token;st->claims=pair_return_claims;st->state_calls=nrr.boundary.state_calls;st->apply_calls=nrr.boundary.apply_calls;
    st->bits=(nrr.adapter.prepared?UPR_B_PREPARED:0)|(nrr.adapter.apply_open?UPR_B_APPLY_OPEN:0)|(nrr.adapter.apply_finished?UPR_B_APPLY_FINISHED:0)|
             (nrr.adapter.failed?UPR_B_FAILED:0)|(nrr.adapter.completed?UPR_B_COMPLETED:0)|(nah_member.slot&&nar.waiting?UPR_B_ASSOC_KNOWN:0);
}
/* R399 fixed owner sequence (compile-time ON only), the paired analogue of R388: arm window 0 (trigger 5) is opened once before the arm; window 1 (trigger = the extra selector)
 * only when window 0 is FINAL, the arm settled, the arm-pinned member context and its unconsumed receipt are still live and the envelope rebuilt from owned state is byte-identical.
 * Anything else ends the sequence with one capped refusal line. No original, no native work, no SDK read, no clock widening; the envelope names the member, never "whichever is active later". */
enum {UPR_CUE_IDLE=0,UPR_CUE_ARM_OPEN,UPR_CUE_CANCEL_OPEN,UPR_CUE_STOPPED};
static unsigned upr_cue_state,upr_refusals_logged;
static int upr_sink(void* user,const char* line){(void)user;cand_log("%s",line);return 1;}
#if !UPR_HUD_DRAW
static int upr_owner_envelope(UprEnvelope* e)
{
    const ExtraSlotState* slot;const InventorySlotHandle* h;PairSelectionMember* member;
    memset(e,0,sizeof(*e));
    if(!pair_owner()||cand.stopped||cand_session.thread!=GetCurrentThreadId()||!cand.registered_manager||!cand.registered_owner||!pair_selection.record)return 0;
    if(nah_member.slot){slot=nah_member.slot;h=nah_member.handle;}
    else{member=pair_active();if(!member||member->pickup->selector!=EIF163_EXTRA_SELECTOR)return 0;slot=&member->pickup->runtime.extra;h=&member->handle;}
    e->session=cand_session.epoch_cell;e->incarnation=h->incarnation;e->serial=h->serial;e->registration=slot->registration;
    e->record=(uint64_t)pair_selection.record;e->manager=(uint64_t)cand.registered_manager;e->apply_caller=cand_session.runtime.platform.game+0xb7d7e5;
    e->owner=h->owner;e->index=h->index;e->member=slot->evidence.member.entity;e->thread=cand_session.thread;e->attempt=1;e->source=UPR_SRC_RESUPPLY_ARM_CANCEL;
    return upr_envelope_complete(e);
}
static void upr_cue_stop(unsigned window,unsigned trigger,unsigned reason)
{
    upr_cue_state=UPR_CUE_STOPPED;
    if(upr_refusals_logged<2){++upr_refusals_logged;cand_log("UPSTREAM-READOUT-REFUSED window=%u trigger=%u reason=%u",window,trigger,reason);}
}
static void upr_ready_marker(void)
{
    if(upr_refusals_logged<2){++upr_refusals_logged;cand_log("UPSTREAM-READOUT-READY w=1 trig=%u att=%u env=%08x w0hash=%08x w0rows=%u",upr.s.trigger,upr.s.envelope.attempt,upr.s.env_hash,upr.s.preserved[UPR_W_ARM].hash,upr.s.preserved[UPR_W_ARM].count);}
}
#endif
#if UPR_HUD_DRAW
/* R431 HUD_DRAW owner tick: closure only. No arm opener, no cue progression, no READY/cancel. It rebuilds the bound member's envelope from RESIDENT metadata (never "whichever member is active"),
 * flags identity loss if it no longer matches, logs one capped refusal line if the seam open failed, then runs the existing seal/drain/closure. No SDK read, no clock beyond the existing CAND_NOW(). */
static PairSelectionMember* upr_hud_member;static unsigned upr_hud_spent,upr_hud_open_failed;
static int upr_hud_envelope(UprEnvelope* e,PairSelectionMember* member)
{
    const NativeOwnedSelection* sel;memset(e,0,sizeof(*e));
    if(!member||!pair_selection.record||!cand.registered_manager)return 0;
    sel=&member->selection;
    e->session=cand_session.epoch_cell;e->incarnation=member->handle.incarnation;e->serial=member->handle.serial;e->registration=sel->registration;
    e->record=(uint64_t)pair_selection.record;e->manager=sel->manager;e->apply_caller=cand_session.runtime.platform.game+0xb7d7e5;
    e->owner=member->handle.owner;e->index=member->handle.index;e->member=sel->member;e->thread=pair_selection.thread;e->attempt=1;e->source=UPR_HUD_SOURCE;
    return upr_envelope_complete(e);
}
static void upr_hud_bind_seam(PairSelectionMember* member,uint32_t request,unsigned draw)
{
    UprEnvelope e;
    if(!draw||request!=EIF163_EXTRA_SELECTOR||upr_hud_spent)return;                      /* one diagnostic attempt per process: no retry on a later draw, no reset/reopen */
    upr_hud_spent=1;upr_hud_member=member;
    if(!upr_hud_envelope(&e,member)){upr.s.refused_reason=UPR_REFUSE_INCOMPLETE_ENVELOPE;upr_hud_open_failed=1;return;}
    if(!upr_hud_bind(&e,member->selection.token,member->selection.request_tick,request,member->selection.outgoing,e.apply_caller))upr_hud_open_failed=1;
}
#endif
static void upr_owner_tick(void)
{
#if UPR_HUD_DRAW
    UprEnvelope envelope;
    if(GetCurrentThreadId()!=cand_session.thread)return;
    if(upr_hud_open_failed&&upr_refusals_logged<2){++upr_refusals_logged;upr_hud_open_failed=0;cand_log("UPSTREAM-READOUT-REFUSED window=0 trigger=%u reason=%u profile=HUD_DRAW",EIF163_EXTRA_SELECTOR,(unsigned)upr.s.refused_reason);}
    if(upr.s.state==UPR_S_OPEN&&(!upr_hud_envelope(&envelope,upr_hud_member)||memcmp(&envelope,&upr.s.envelope,sizeof(envelope))))upr_invalidate_identity();
    upr_tick(CAND_NOW(),upr_sink,NULL);
    if(upr.s.state!=UPR_S_OPEN)InterlockedExchange(&upr_hud_live,0);   /* sealed/drained/preserved or never opened: the taps stay idle */
    return;
}
#else
    UprEnvelope envelope;
    if(GetCurrentThreadId()!=cand_session.thread)return;
    if(upr.s.state==UPR_S_OPEN&&(!upr_owner_envelope(&envelope)||memcmp(&envelope,&upr.s.envelope,sizeof(envelope))))upr_invalidate_identity();
    if(upr_cue_state==UPR_CUE_IDLE){
        PairSelectionMember* member=pair_owner()?pair_active():NULL;
        if(!cand.stopped&&member&&member->pickup->selector==EIF163_EXTRA_SELECTOR&&!pair_selection.pending&&!nah.attempted&&!nar.waiting&&hic.setup_ok&&!hic.failed&&hic.applied>=1){
            if(upr_owner_envelope(&envelope)&&upr_open(UPR_W_ARM,&envelope,5,CAND_NOW()))upr_cue_state=UPR_CUE_ARM_OPEN;else upr_cue_stop(UPR_W_ARM,5,upr.s.refused_reason?upr.s.refused_reason:UPR_REFUSE_NO_ENVELOPE);
        }
    }else if(upr_cue_state==UPR_CUE_ARM_OPEN&&upr.s.state==UPR_S_PRESERVED&&upr.s.window==UPR_W_ARM){
        if(cand.stopped||!nah.adapter.completed||!nar.waiting||!nah_member.slot||!nah_receipt.valid)upr_cue_stop(UPR_W_CANCEL,EIF163_EXTRA_SELECTOR,UPR_REFUSE_ARM_NOT_SETTLED);
        else if(!upr_final_ok(UPR_W_ARM))upr_cue_stop(UPR_W_CANCEL,EIF163_EXTRA_SELECTOR,UPR_REFUSE_FIRST_NOT_FINAL);
        else if(!upr_owner_envelope(&envelope)||memcmp(&envelope,&upr.s.envelope,sizeof(envelope)))upr_cue_stop(UPR_W_CANCEL,EIF163_EXTRA_SELECTOR,UPR_REFUSE_ENVELOPE_DIFFERS);
        else if(upr_open(UPR_W_CANCEL,&envelope,EIF163_EXTRA_SELECTOR,CAND_NOW())){upr_cue_state=UPR_CUE_CANCEL_OPEN;upr_ready_marker();}
        else upr_cue_stop(UPR_W_CANCEL,EIF163_EXTRA_SELECTOR,upr.s.refused_reason);
    }
    upr_tick(CAND_NOW(),upr_sink,NULL);
}
#endif
#endif
/* R350: retire FINISHED return-observation state after a proven ordinary (selector 3) departure of the same member, before the obsolete observation timeout.
 * Success-only: every gate below must hold on a fresh capture, then be rechecked immediately before release. Anything else leaves the existing policy (timeouts, STOP) untouched.
 * nah_stock_cleanup_reason: 0 cleaned; 1 not a completed closed return; 2 latch/stop/busy/thread; 3 NSC not a strictly newer committed ordinary3 of this registration;
 * 4 no fresh coherent ordinary3 capture; 5 identity/session drift; 6 rechecked busy/stop at release. Issues no native work, clears no STOP, republishes nothing. */
static int nah_member_stock_cleanup(void)
{
    ExtraPlatformCapture cap={0};PairSelectionMember* member=NULL;NativeOwnedSelection* nsc=nah_member.selection;
    uint32_t row_member;
    nah_stock_cleanup_reason=0;
    if(!nah_return_stamp.valid||!nrr.adapter.prepared||!nrr.adapter.completed||nrr.adapter.failed||!nah.adapter.completed||nah.adapter.failed||
       !nrr.adapter.state_returned||!nrr.adapter.apply_finished||!nrr.adapter.waiting||nrr.adapter.apply_open||nar.terminal){nah_stock_cleanup_reason=1;return 0;}
    if(cand.stopped||!ro_owner_thread()||hic_action_owner.callbacks||ro_native_exception||hic.failed||!nah_member.slot||!nsc){nah_stock_cleanup_reason=2;return 0;}
    for(unsigned i=0;i<eif_pair_actor.count;++i)if(nah_member.selection==&pair_selection.members[i].selection)member=&pair_selection.members[i];
    if(!member){nah_stock_cleanup_reason=5;return 0;}
    if(nsc->state!=NSC_COMMITTED||nsc->reason!=NSC_OK||nsc->requested!=3||nsc->outgoing!=EIF163_EXTRA_SELECTOR||nsc->commits<=nah_return_stamp.commits||
       nsc->token<=nah_return_stamp.token||nsc->registration!=nah_return_stamp.registration||nsc_outstanding(nsc)||pair_selection.pending||
       nah_member.slot->registration!=nrr.adapter.registration){nah_stock_cleanup_reason=3;return 0;}
    if(nah_return_session!=cand_session.epoch_cell||!pair_session_current()){nah_stock_cleanup_reason=5;return 0;}
    {   /* completed, nonbusy authority with no remaining return permit; entry idle (same conditions nac_cycle_rearm requires, minus the still-held Silo target) */
        OwnerTransitionAuthority* a=nah.adapter.scope.authority;
        if(!a||!ota_context(a,GetCurrentThreadId())||a->phase!=OTA_COMMITTED||!a->publishable||a->return_valid||!nah.adapter.entry||nah.adapter.entry->active||nah.adapter.entry->interrupted||
           !nah.adapter.scope.returned||nah.adapter.scope.open||nah.adapter.scope.apply_open||!nah.adapter.scope.apply_finished||nah.adapter.scope.failed||nah.adapter.slot!=nah_member.slot){nah_stock_cleanup_reason=1;return 0;}
    }
    if(!pair_capture(member,&cap)||!cap.valid||!cap.evidence.settled||cap.inventory.active_selector!=3||
       (row_member=binding_u32(cap.inventory.row+8))==0||cap.inventory.held!=row_member||
       binding_u32(cap.action.row+4)!=3||binding_u32(cap.action.row+16)!=0||binding_u32(cap.action.row+24)!=0||((binding_u32(cap.action.flags+12)>>15)&1)){nah_stock_cleanup_reason=4;return 0;}
    /* immediately before release: stop/session/busy/thread again; a transient busy defers, anything else leaves the existing policy */
    if(cand.stopped||hic_action_owner.callbacks||!ro_owner_thread()||nah_return_session!=cand_session.epoch_cell||ro_native_exception){nah_stock_cleanup_reason=6;return 0;}
    nah=(NativeActionHandoff){0};nrr=(NativeRestoreWork){0};nar=(NativeReturnObservation){0};nah_member=(NahMemberContext){0};
    hic_apply_capture=(NativeActionCapture){0};hic_prepare_capture=(NativeActionCapture){0};
    hic_apply_caller=hic_prepare_caller=0;hic_apply_seen=hic_apply_logged=hic_prepare_seen=hic_prepare_logged=0;
    memset(&nah_receipt,0,sizeof nah_receipt);nah_return_session=0;memset(&nah_return_stamp,0,sizeof nah_return_stamp);++nah_stock_cleanups;
    cand_log("HISTORY-STOCK-CLEANUP completed=%u cycles=%u observation_retired=1 no_native_work=1",nah_stock_cleanups,hic_action_owner.cycles);
    return 1;
}
/* R344: publish the completed member's own presentation (existing pair_publish, existing freshness and native-presentation checks) from the return observation window. */
static void pair_publish(PairSelectionMember*);
static void nah_member_publish(void)
{
    for(unsigned i=0;i<eif_pair_actor.count;++i)if(nah_member.presentation==&pair_selection.members[i].presentation&&!pair_selection.pending&&pair_identity())pair_publish(&pair_selection.members[i]);
}
static int pair_return_state(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
#if defined(NAH_RETURN_OBSERVER)&&defined(NAH_RETURN_RESTORE)
    uint64_t game=cand_session.runtime.platform.game;
    pair_return_reason=0;UPR_REASON(0)
    if(requested!=EIF163_EXTRA_SELECTOR){pair_return_reason=1;UPR_REASON(1)return 0;}
    if(caller!=game+0xa8fea2&&caller!=game+0xa980ce){pair_return_reason=2;UPR_REASON(2)return 0;}
    if(!nar.waiting||cand.stopped||!nah_member.slot||nrr.adapter.prepared){pair_return_reason=3;UPR_REASON(3)return 0;}
    if(!nah_receipt_current()){pair_return_reason=4;UPR_REASON(4)return 0;}
    if(pair_selection.pending||pair_selection.capturing||pair_selection.in_state||pair_selection.in_apply||!ro_owner_thread()){pair_return_reason=5;UPR_REASON(5)return 0;}
    {const char* closed=nar_window_terminal(CAND_NOW());if(closed){nah_receipt.valid=0;nar.terminal=closed;pair_return_reason=7;UPR_REASON(7)return 1;}}   /* R355: window already terminal before any tick: permit consumed, no ticket, no original; nar_tick logs/stops */
    nah_receipt.valid=0;++pair_return_claims;nah_return_session=cand_session.epoch_cell;        /* permit consumed at claim: a second cancel finds no receipt */
    if(!nrr_state(record,requested,flags,caller)){pair_return_reason=6;UPR_REASON(6)return 1;}
    nah_return_stamp.token=nrr.adapter.entry_token;nah_return_stamp.registration=nrr.adapter.registration;nah_return_stamp.commits=nah_member.selection->commits;nah_return_stamp.valid=1;
    return 1;
#else
    (void)record;(void)requested;(void)flags;(void)caller;pair_return_reason=3;UPR_REASON(3)return 0;
#endif
}
/* Native offers name selectors. Existing current mapping supplies the live
 * member; remembered predecessor provenance is not request authority. */
static PairSelectionMember* pair_selector(uint32_t selector)
{
 PairSelectionMember* found=NULL;
 for(unsigned i=0;i<eif_pair_actor.count;++i)if(pair_selection.members[i].pickup->selector==selector){if(found)return NULL;found=&pair_selection.members[i];}
 return pair_member_current(found)?found:NULL;
}
#ifdef EIF_SPLIT_NATIVE_RETURN_OWNER
#include "native_return_owner.h"
#include "return_owner_adapter.h"
static __declspec(thread) EifReturnOwner* eif_return_owner_scope;

void eif_return_owner_enter(EifReturnOwner* scope,EifReturnProducer producer,uint32_t key)
{
    *scope=(EifReturnOwner){eif_return_owner_scope,producer,key,0};
    eif_return_owner_scope=scope;
}

void eif_return_owner_leave(EifReturnOwner* scope)
{
    eif_return_owner_scope=scope->previous;
}

static EifReturnProducer pair_return_producer(uint64_t caller)
{
    const uintptr_t game=cand_session.runtime.platform.game;
    if(caller==game+0xa980ce)return EIF_RETURN_THROW;
    if(caller==game+0xa8fea2)return EIF_RETURN_CANCEL;
    return 0;
}

static int pair_return_owner_current(EifReturnProducer producer,void* record)
{
    EifReturnOwner* scope=eif_return_owner_scope;
    InventoryMembershipRegistry* registry;
    UssActionState action={0};
    Reader read={0};
    uint32_t key;
    uint64_t incarnation;
    if(!scope||scope->producer!=producer||scope->used)return 0;
    /* Claim this exact call before the first potentially reentrant SDK read. */
    scope->used=1;
    key=scope->key;
    if(!valid_id(key)||!pair_identity())return 0;
    registry=cand_registry();
    incarnation=registry->incarnation;
    if(key!=registry->owner.binding.owner)return 0;
    read.api=cand_api;
    read.slot=-1;
    /* The existing native lookup checks the matched key, descriptor name and
     * record owner. Rechecking the live binding after lookup guards reentry. */
    return action_record(&read,cand_session.runtime.platform.game+0x3326d20,key,&action)&&
        action.record==(uintptr_t)record&&eif_return_owner_scope==scope&&pair_identity()&&
        registry==cand_registry()&&incarnation==registry->incarnation&&
        key==registry->owner.binding.owner;
}
#endif



#if !UPR_HUD_DRAW
/* EIF-TMP: provider-owned create-on-equip entries. The registry and one-shot
 * ingress ticket are shared by the wheel gate (pair_wheel_draw_temporary) and the
 * state gate (pair_temporary_state); neither names a consumer, a selector or a resource. */
#include "temporary_equip_entry.h"
static EifTmpRegistry pair_tmp_registry;
static EifTmpIngress pair_tmp_ingress;
static EifTmpBinder pair_tmp_binder;
#ifdef EIF_TMP_PREPICKUP
static EifTmpOwner pair_tmp_owner;   /* one live same-owner key bind per admitted request */
#endif
#include "temporary_equip_adapter.h"
/* The switch adapter the binder must be. A counters-only private binder is not it. */
static EifTmpAdapter* pair_tmp_adapter;
#ifdef EIF_TMP_PREPICKUP
/* EIF-SAMPLES-022: 1 only after the ONE provider startup plan (managed bridges + remaining private windows) fully succeeded. Written once by
 * pair_tmp_startup_plan (temporary_equip_provider_sites.inc, from cand_install_hooks); read by F6 (pair_tmp_adapter_try) and by the three routed bridges.
 * It is this mod's own record of its own startup outcome. It is never derived from, and never re-inspects, an installed hook chain. */
static volatile LONG pair_tmp_startup_published;
#endif
#if !UPR_HUD_DRAW
static int pair_tmp_is_outgoing(const ExtraPlatformCapture* incoming)
{
    const EifTmpAdapter* a=pair_tmp_adapter;
    return a&&incoming&&a->bound&&a->cfg.valid&&a->tok.active&&a->tok.phase==EIF_SMP_PHASE_HELD&&eif_smp_usable(a->tok.temp)&&
        incoming->inventory.active_selector==a->cfg.sample_selector&&incoming->inventory.held==a->tok.temp.id;
}
#endif
/* Is the owner's current NON-empty hand a supported member? Reuses the existing owner-qualified capture (real inventory row,
 * held entity, descriptor evidence) for a CURRENT registered member; never a selector list. hand_key 0 = gate use (selector only). */
static int pair_tmp_held_supported(void* user,uint32_t selector,uint32_t hand_key)
{
    PairSelectionMember* member;
    ExtraPlatformCapture current={0};
    (void)user;
    if(selector<IMR_FIRST_EXTRA_SELECTOR||selector==UINT32_MAX||!pair_identity())return 0;
    member=pair_selector(selector);
    return member&&pair_member_current(member)&&pair_capture(member,&current)&&current.interaction_admissible&&
        current.evidence.settled&&current.inventory.active_selector==selector&&current.inventory.held&&
        current.inventory.held==current.evidence.member.entity&&(!hand_key||current.inventory.held==hand_key);
}
#ifdef EIF_TMP_PREPICKUP
/* Native-backed read side for the adapter (temporary_equip_native_reads.h). Fresh provider
 * state on every read; no identity cache. The owner lane fills it, the adapter arms it. */
static int pair_tmp_live(void* user,EifTmpRdLive* out)
{
    InventoryMembershipRegistry* registry=cand_registry();
    (void)user;
    if(!out||!registry||!InterlockedCompareExchange(&pair_selection.ready,0,0))return 0;
    out->record=(const void*)(uintptr_t)pair_selection.record;
    out->incarnation=registry->incarnation;
    out->session=pair_selection.epoch;
    out->owner_thread=pair_selection.thread;
    out->current_thread=GetCurrentThreadId();
    out->retired=(registry->retired||cand.stopped||cand_session.runtime.retired||
                  InterlockedCompareExchange(&cand_session.retired,0,0))?1:0;
    return 1;
}
static EifTmpReads pair_tmp_reads;
/* Fresh manager roots on every use, under the existing actor identity. Offsets are the ones
 * constructor_native_context already pins: game+3326738 inventory manager (must be the registered
 * owner's manager), game+3326DC0 weapon/member manager, game+3326420 owner-keyed held manager,
 * exe+1B135B8 registry (must be the retained owner's registry). Reads only; any mismatch or read
 * failure returns 0 so the member and hand data stay unavailable and the readers refuse. */
static int pair_tmp_roots(void* user,uint64_t* member,uint64_t* held)
{
    const EifActorStorage* actor=&eif_pair_actor;
    const InventoryMembershipRegistry* registry=cand_registry();
    uint64_t game,exe,inventory=0,m=0,h=0,reg=0;
    (void)user;
    if(!member||!held||!pair_identity()||!registry||eif_actor_storage!=actor)return 0;
    game=actor->raw.game;exe=actor->raw.exe;
    if(!game||!exe||actor->raw.game_size<0x347cef8||actor->raw.exe_size<0x1b135c0)return 0;
    if(!pair_tmp_read(NULL,game+0x3326738,&inventory,8)||!pair_tmp_read(NULL,game+0x3326dc0,&m,8)||
       !pair_tmp_read(NULL,game+0x3326420,&h,8)||!pair_tmp_read(NULL,exe+0x1b135b8,&reg,8))return 0;
    if(inventory!=registry->owner.binding.manager||reg!=registry->owner.instance.registry||!m||!h)return 0;
    *member=m;*held=h;return 1;
}
/* Local-actor authority is the existing one: asr_capture proved the local avatar and
 * eif_actor_owner_tick bound this owner and record; pair_identity re-joins them with the session
 * and registry. The reads add the exact key, record and epoch the owner gate is bound to. */
static int pair_tmp_is_local(void* user,uint32_t actor_key,const void* record,uint64_t session)
{
    const EifActorStorage* actor=&eif_pair_actor;
    (void)user;
    return pair_identity()&&eif_actor_storage==actor&&actor->thread==GetCurrentThreadId()&&
        actor_key&&actor_key==actor->raw.actor&&actor_key==(uint32_t)cand_registry()->owner.binding.owner&&
        record&&(uintptr_t)record==(uintptr_t)actor->raw.record&&session==actor->raw.epoch;
}
#ifdef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
#include "joined_samples_admission.inc"
#endif

/* Owner lane. Object/parent/resource proof and hand data exist only while pair_tmp_roots succeeds. */
static EifTmpReads* pair_tmp_native_reads(void)
{
    if(!pair_owner()||pair_tmp_reads.owner.live)return NULL;
    pair_tmp_reads.read=pair_tmp_read;
    pair_tmp_reads.read_user=NULL;
    pair_tmp_reads.retained=&cand_registry()->owner;
    pair_tmp_reads.live=pair_tmp_live;
    pair_tmp_reads.live_user=NULL;
    pair_tmp_reads.roots=pair_tmp_roots;
    pair_tmp_reads.roots_user=NULL;
    pair_tmp_reads.local=pair_tmp_is_local;
    pair_tmp_reads.local_user=NULL;
    return &pair_tmp_reads;
}
#endif

/* Owner lane. Fails closed on a malformed, duplicate, colliding or unsupported entry. */
static EifTmpRegResult pair_tmp_register(EifEquipEntry entry)
{
    if(!pair_owner())return EIF_TMP_REG_BAD_FIELDS;
    return eif_tmp_register(&pair_tmp_registry,entry,pair_selector(entry.selector)!=NULL);
}
static int pair_tmp_set_binder(EifTmpBinder binder)
{
    if(!pair_owner()||!binder.bind||pair_tmp_binder.bind)return 0;
    pair_tmp_binder=binder;return 1;
}

/* Owner lane, once. Fails closed unless every switch-adapter operation has a pinned
 * contract (eif_tmpad_ready) and the adapter's own binder can be installed. */
static int pair_tmp_install_adapter(EifTmpAdapter* adapter)
{
    if(!pair_owner()||!adapter||pair_tmp_adapter||pair_tmp_binder.bind)return 0;
#ifdef EIF_TMP_PREPICKUP
    /* Only the provider's own read side may back the adapter's native reads. */
    if(adapter->native.reads&&adapter->native.reads!=&pair_tmp_reads)return 0;
#else
    if(adapter->native.reads)return 0;
#endif
    if(!eif_tmpad_ready(adapter))return 0;
    if(!pair_tmp_set_binder(eif_tmpad_binder(adapter)))return 0;
    pair_tmp_adapter=adapter;return 1;
}

#ifdef EIF_TMP_PREPICKUP
/* Assembly of the real switch adapter over the provider's native reads, nothing else. Operations without a
 * pinned native contract (child row, displaced original, site installer) stay absent, so eif_tmpad_ready
 * refuses and no native call is ever made; the diagnostic mask names exactly what is still closed.
 * Owner lane. Safe to call repeatedly: it installs at most once and never retries a refused install while a
 * hold is open. Split providers forward the carried utility selectors assigned at table close. */
void eif_tmpsite_original_fresh(uint8_t* record);      /* temporary_equip_sites.asm: displaced A93949..A93955 */
void eif_tmpsite_original_existing(uint8_t* record);   /* displaced A954A5..A954AD */
#ifdef EIF_TMP_OBSERVE
static void pair_tmp_obs_flush(void);                  /* temporary_equip_provider_sites.inc */
#endif
static void pair_tmp_original(void* ctx,uint8_t* record,SwPath path)
{
    (void)ctx;
#ifdef EIF_TEST_TMP_ORIGINAL
    EIF_TEST_TMP_ORIGINAL(record,path);   /* HOST only: stands for the displaced stock request code, which cannot run outside the game */
#else
    if(path==SW_PATH_FRESH)eif_tmpsite_original_fresh(record);else eif_tmpsite_original_existing(record);
#endif
}
static EifTmpAdapter pair_tmp_adapter_store;
static unsigned pair_tmp_adapter_missing=~0u;   /* eif_tmpad_missing_mask at the last attempt (diagnostics only) */
static unsigned pair_tmp_adapter_attempts;
static int pair_tmp_adapter_try(void)
{
    EifTmpAdNative native;
    EifTmpReads* reads;
    if(!pair_owner())return 0;
    if(pair_tmp_adapter)return 1;
#ifdef EIF_SPLIT_PROVIDER
    if(!eif_slots.closed)return 0;
#endif
    reads=pair_tmp_native_reads();
    if(!reads)return 0;
    ++pair_tmp_adapter_attempts;
    memset(&native,0,sizeof native);
    native.reads=reads;
    native.held_supported=pair_tmp_held_supported;
    native.child_optional=1;            /* generic entry: no attached child is required, read or counted */
    native.original=pair_tmp_original;
#ifdef EIF_SPLIT_PROVIDER
    eif_tmpad_init(&pair_tmp_adapter_store,native,eif_wheel_number[0],eif_wheel_number[1]);
#else
    eif_tmpad_init(&pair_tmp_adapter_store,native,9u,10u);
#endif
    pair_tmp_adapter_missing=eif_tmpad_missing_mask(&pair_tmp_adapter_store);
    /* EIF-SAMPLES-022: F6 NEVER installs, claims, enumerates or re-inspects any hook or window. The site requirement is met only by the provider startup plan having
     * published readiness (managed bridges + remaining private windows, once, in cand_install_hooks). Otherwise the bit stays missing and the adapter is not ready. */
    if(pair_tmp_adapter_missing==EIF_TMPAD_BIT(EIF_TMPAD_NEED_SITE_INSTALL)&&InterlockedCompareExchange(&pair_tmp_startup_published,0,0)){
        pair_tmp_adapter_store.native.sites_installed=1;
        pair_tmp_adapter_missing=eif_tmpad_missing_mask(&pair_tmp_adapter_store);
    }
    return pair_tmp_install_adapter(&pair_tmp_adapter_store);
}
#endif

#ifdef EIF_TMP_PREPICKUP
/* EIF-SAMPLES-022: the existing XR_IN (9AAC2D), XR_LABEL (9AACBC) and XR_PENDING (A94D5B) managed bridges own these three transitions for the admitted
 * temporary; the raw Samples windows at 9AAC33, 9AACBC and A94D62 are NOT written (retired from the private write plan). Reached only from pair_bridge_prepare,
 * only when the stock operand names the adapter's registered temporary selector and no carried member (so a utility selector 9/10, a foreign extra selector and
 * anything below 9 never get here). Owner lane = the thread the actor bound.
 * Operands are reconstructed exactly as the registered extra reconstructs them at the same entry (BEFORE the displaced LEA/ADD ran):
 *   XR_IN      selector=EBP  manager=R13 owner=EBX  row=RDX+RCX            -> member to RDI, row to RDX, continue 9AAC5F (the existing XR_EXTRA continuation)
 *   XR_PENDING selector=ECX  manager=RDI owner=binding  row=RDX+rows(arrays+16) -> member to RBX, row to RDX, continue A94D96 (the existing XR_EXTRA continuation)
 *   XR_LABEL   selector=EBP  manager=R13 owner=EBX  row=R15  EDI==key      -> no register change, XR_TEMPORARY, continue 9AAE35 (event table skipped)
 * Every kind requires the published startup plan, the retained owner binding's manager, owner and row, the current actor thread, a current session and identity
 * (before and after), and the adapter's own exact member witness for the held-slot key at row+0x10. Anything else: refuse with the frame unchanged. */
/* *ordinary is 1 for every refusal that only says "this observation is not an admitted Samples step" (not published, no/foreign adapter state, other thread, other row or
 * owner, held slot or EDI not the exact temporary): the caller then refuses to the stock target WITHOUT recording a guard or setting cand.bridge_failed. It is 0 only
 * for a shared-integrity fault (session or identity lost during the call, or after the witness). The result is XR_REFUSE with the frame unchanged either way. */
/* EIF-SAMPLES-023: desired-member lookup inside A93430 (bridge at A93589, BEFORE its displaced LEA ECX,[RBP-1]; CMP ECX,5; JA A935F4). Stock handles selector 11 here as an
 * out-of-range value: ESI=0 at A935F4, then A935F6 compares ESI with the invalid-member global and, when equal and the request is nonzero, calls 9A84A0, rewrites record+4 and
 * returns before any creation (code interpretation; the global's value is unread). Stock selectors 4 and 5 never perform this lookup: they branch at A934FD/A93506 and reach
 * A936BF with ESI = EDX (the invalid-member global loaded at A934F0). This path gives the admitted temporary that same state: ESI=EDX, continue at A936B1 (XR_TEMPORARY).
 * Admission is the adapter's state-gate witness (begun, state taken, not poisoned, record R15 == the gated record, selector == the dedicated one; eif_tmpad_admitted is armed only for the LATER original call, so it cannot serve here) on the owner thread with a current session and identity, and
 * the inventory row in R10 must be the retained owner binding's row. Anything else is ordinary (the stock lookup continues unchanged). */
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
static void pair_tmp_trace_desired(const void* record,uint32_t invalid_member);   /* scalar observation, defined with the trace */
#define TMP_DESIRED_TRACE(record,edx) pair_tmp_trace_desired((record),(edx))
#else
#define TMP_DESIRED_TRACE(record,edx) ((void)0)
#endif
/* EIF-SAMPLES-029 receipt (observation only, never a decision input): per bridge kind, how the registered private selector was observed during the admitted creation call.
 * step (pair_bridge_temporary): 1 startup/adapter/selector/kind gate 2 not the actor thread 3 desired branch 4 session/identity false before 5 operand shape (rdi/rdx)
 * 6 owner register differs from the retained owner 7 manager/row differs from the retained binding or the row+0x10 read failed 8 consumer/label refused (key 0)
 * 9 session/identity false after 10 accepted. result is the XR_* value returned to the native frame. */
static struct PairTmpBridgeTrace{unsigned entered,calls,result,ordinary,step,slot,owner_reg;uint64_t manager,row;}pair_tmp_bt[XR_BRIDGE_COUNT];
#define PBT_STEP(n) (pair_tmp_bt[kind].step=(n))
static unsigned pair_bridge_temporary_desired(ExtraRegisterFrame* frame,uint32_t selector,unsigned* ordinary)
{
    EifTmpAdapter* a=pair_tmp_adapter;
    const InventoryMembershipRegistry* registry=cand_registry();
    if(!a||!registry||!eif_tmpad_state_admitted(a,(const void*)(uintptr_t)frame->gpr[XR_R15],selector))return XR_REFUSE;   /* R15 = the action record the state gate took */
    if(!pair_session_current()||!pair_identity()){*ordinary=0;return XR_REFUSE;}
    if(frame->gpr[XR_R10]!=registry->owner.binding.row)return XR_REFUSE;
    if((uint32_t)frame->gpr[XR_RBP]!=selector)return XR_REFUSE;
    if(!pair_session_current()||!pair_identity()){*ordinary=0;return XR_REFUSE;}
    TMP_DESIRED_TRACE((const void*)(uintptr_t)frame->gpr[XR_R15],(uint32_t)frame->gpr[XR_RDX]);   /* observation only: EDX is the invalid-member global at A934F0 */
    frame->gpr[XR_RSI]=frame->gpr[XR_RDX];   /* ESI = EDX, the state stock selector 5 reaches; the loop at A93525 clobbered ESI */
    return XR_TEMPORARY;
}
static unsigned pair_bridge_temporary(unsigned kind,ExtraRegisterFrame* frame,uint32_t selector,unsigned* ordinary)
{
    EifTmpAdapter* a=pair_tmp_adapter;
    const InventoryMembershipRegistry* registry=cand_registry();
    uint64_t manager,row;uint32_t owner,slot=0,key;
    *ordinary=1;
    if(kind<XR_BRIDGE_COUNT){pair_tmp_bt[kind].step=1;pair_tmp_bt[kind].owner_reg=frame?(uint32_t)frame->gpr[XR_RBX]:0u;}
    if(!InterlockedCompareExchange(&pair_tmp_startup_published,0,0)||!a||!registry||!frame||!a->bound||!a->cfg.valid||selector!=a->cfg.sample_selector||
       (kind!=XR_IN&&kind!=XR_LABEL&&kind!=XR_PENDING&&kind!=XR_DESIRED))return XR_REFUSE;
    PBT_STEP(2);
    if(eif_pair_actor.thread!=GetCurrentThreadId())return XR_REFUSE;
    PBT_STEP(3);
    if(kind==XR_DESIRED)return pair_bridge_temporary_desired(frame,selector,ordinary);
    PBT_STEP(4);
    if(!pair_session_current()||!pair_identity()){*ordinary=0;return XR_REFUSE;}
    owner=(uint32_t)registry->owner.binding.owner;
    PBT_STEP(5);
    if(kind==XR_PENDING){
        uint64_t rows;
        if(frame->gpr[XR_RDI]!=registry->owner.binding.manager)return XR_REFUSE;
        manager=frame->gpr[XR_RDI];rows=binding_u64(registry->owner.binding.arrays+16);
        if(frame->gpr[XR_RDX]>UINT64_MAX-rows)return XR_REFUSE;
        row=rows+frame->gpr[XR_RDX];
    }else{
        manager=frame->gpr[XR_R13];
        PBT_STEP(6);
        if((uint32_t)frame->gpr[XR_RBX]!=owner)return XR_REFUSE;
        PBT_STEP(5);
        if(kind==XR_IN){if(frame->gpr[XR_RDX]>UINT64_MAX-frame->gpr[XR_RCX])return XR_REFUSE;row=frame->gpr[XR_RDX]+frame->gpr[XR_RCX];}
        else row=frame->gpr[XR_R15];
    }
    pair_tmp_bt[kind].manager=manager;pair_tmp_bt[kind].row=row;
    PBT_STEP(7);
    if(manager!=registry->owner.binding.manager||row!=registry->owner.binding.row||row>UINT64_MAX-0x10u||
       !pair_tmp_read(NULL,row+0x10u,&slot,4))return XR_REFUSE;
    pair_tmp_bt[kind].slot=slot;
    PBT_STEP(8);
    key=kind==XR_LABEL?eif_tmpad_event_member(a,selector,slot):eif_tmpad_consumer(a,selector,slot,kind==XR_PENDING);
    /* At 9AACBC the native incoming member is already in EDI (it resolved the entity at 9AACAB, before the 9AACA3/9AACB6 skips reach 9AAE35): the event
     * may be skipped only for exactly the adapter's temporary. */
    if(!key||(kind==XR_LABEL&&(uint32_t)frame->gpr[XR_RDI]!=key))return XR_REFUSE;
    PBT_STEP(9);
    if(!pair_session_current()||!pair_identity()){*ordinary=0;return XR_REFUSE;}   /* the witness held, then shared state moved: a real fault */
    PBT_STEP(10);
    if(kind==XR_IN){frame->gpr[XR_RDI]=key;frame->gpr[XR_RDX]=row;}
    else if(kind==XR_PENDING){frame->gpr[XR_RBX]=key;frame->gpr[XR_RDX]=row;}
    return kind==XR_LABEL?XR_TEMPORARY:XR_EXTRA;
}
#endif

#if defined(EIF_W033_PUBLISH_HELD) && defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
#ifndef EIF_W032_HELD_RULE
#error EIF_W033_PUBLISH_HELD needs the held rule that compares the hand with row+0x10 (EIF_W032_HELD_RULE)
#endif
/* EIF-SAMPLES-033: the held-item lookup for the listeners (bridge at B7D8AF, inside B7D530 after 9AAA50 applied the selection). Stock selectors 4 and 5 load row+0x10 here and
 * B7D833 passes it to the publisher B4D890; an out-of-range selector passes 0 ("nothing held"). For the admitted temporary this supplies the same field stock reads for
 * a ball, and only when native state already agrees: owner, manager, row, selector, row+0x10 and the actual hand all name that one live temporary.
 * Native still calls the publisher itself. Any disagreement returns XR_NATIVE, which is the behaviour without this route; it never refuses (B7D864 would skip the publisher
 * and leave the listeners on the previous item) and never sets a stop. Operands: EBX owner, R13 manager, RDX row displacement before the base is added, EBP selector. */
static unsigned pair_tmp_publish_why;   /* which check declined last (1 selector/thread/session, 2 manager/owner, 3 row arithmetic, 4 row/slot read, 5 not the admitted item, 6 session moved, 7 hand/row disagree, 8 entity not live); 0 = published */
static unsigned pair_bridge_temporary_publish(ExtraRegisterFrame* frame,uint32_t selector)
{
    EifTmpAdapter* a=pair_tmp_adapter;
    const InventoryMembershipRegistry* registry=cand_registry();
    eif_smp_held_row held;eif_smp_ident live={0,0};
    uint64_t rows,row;uint32_t slot=0,key;unsigned from_hold=0u;
    if(!InterlockedCompareExchange(&pair_tmp_startup_published,0,0)||!a||!registry||!a->bound||!a->cfg.valid||!a->native.reads||selector!=a->cfg.sample_selector||
       eif_pair_actor.thread!=GetCurrentThreadId()||!pair_session_current()||!pair_identity()){pair_tmp_publish_why=1;return XR_NATIVE;}
    if(frame->gpr[XR_R13]!=registry->owner.binding.manager||(uint32_t)frame->gpr[XR_RBX]!=(uint32_t)registry->owner.binding.owner){pair_tmp_publish_why=2;return XR_NATIVE;}
    rows=binding_u64(registry->owner.binding.arrays+16);
    if(frame->gpr[XR_RDX]>UINT64_MAX-rows){pair_tmp_publish_why=3;return XR_NATIVE;}
    row=rows+frame->gpr[XR_RDX];
    if(row!=registry->owner.binding.row||row>UINT64_MAX-0x10u||!pair_tmp_read(NULL,row+0x10u,&slot,4)){pair_tmp_publish_why=4;return XR_NATIVE;}
    key=eif_tmpad_event_member(a,selector,slot);   /* the admitted creation or the open hold names exactly this slot value */
    /* Outside any request the witness above is closed by design (it needs a live record). A native re-apply while the item is simply being held must still name it,
     * or the listeners would be told the hand is empty: accept the open hold's own token, matched to this slot and, below, to the exact generation. */
    if(!key&&!a->begun&&a->hold_open&&a->tok.active&&a->tok.phase==EIF_SMP_PHASE_HELD&&eif_smp_eq(a->tok.owner,a->owner)&&
       a->world.key_from_ident(a->world.ctx,a->tok.temp)==slot){key=slot;from_hold=1u;}
    memset(&held,0,sizeof held);
    if(!key){pair_tmp_publish_why=5;return XR_NATIVE;}
    if(!a->ops.read_held_row(a->ops.ctx,a->owner,&held)||!held.row_valid||held.empty||held.selected!=selector||held.member.id!=key){pair_tmp_publish_why=7;return XR_NATIVE;}
    if(!a->world.entity_from_key(a->world.ctx,key,&live)||!eif_smp_eq(live,held.member)||(from_hold&&!eif_smp_eq(live,a->tok.temp))){pair_tmp_publish_why=8;return XR_NATIVE;}
    if(!pair_session_current()||!pair_identity()){pair_tmp_publish_why=6;return XR_NATIVE;}
    frame->gpr[XR_RDX]=key;
    pair_tmp_publish_why=0;return XR_EXTRA;   /* continue B7D833 with EDX = item */
}
#if defined(EIF_TEST_TEMP_AIM_LOOKUP) || defined(EIF_TEST_TEMP_CURRENT_RETURN)
/* Supply the same held member stock reads for selectors 4 and 5. */
static uint32_t pair_tmp_held_member(uint32_t selector, uintptr_t row)
{
    const InventoryMembershipRegistry* registry;
    EifTmpAdapter* a=pair_tmp_adapter;
    uint32_t member=0;
    if(!a||!a->bound||!a->cfg.valid||selector!=a->cfg.sample_selector||
       !a->hold_open||!a->tok.active||a->tok.phase!=EIF_SMP_PHASE_HELD||
       !a->native.reads||eif_pair_actor.thread!=GetCurrentThreadId()||
       !InterlockedCompareExchange(&pair_tmp_startup_published,0,0))return 0;
    registry=cand_registry();
    if(!registry||!row||row!=registry->owner.binding.row||row>UINTPTR_MAX-0x10u||
       !pair_session_current()||!pair_identity()||!eif_tmpad_joined(a)||
       !pair_tmp_read(NULL,row+0x10u,&member,4)||member!=a->tok.temp.id||
       !pair_session_current()||!pair_identity())return 0;
    return member;
}
#endif

#ifdef EIF_TEST_TEMP_AIM_LOOKUP
static uint32_t pair_tmp_aim_member(uint32_t selector, uintptr_t row)
{
    static unsigned logged;
    const uint32_t member=pair_tmp_held_member(selector,row);
    if(member&&!logged){
        logged=1;
        cand_log("TMP-AIM resolved selector=%u member=%u generation=%u",selector,member,pair_tmp_adapter->tok.temp.generation);
    }
    return member;
}
#endif
#endif

/* State gate. Reached only for a request >= 9 that names no current carried member.
 * No ticket from the wheel gate, wrong record/selector/owner, flags, or a held or
 * non-stock outgoing selection: refused before any original call. */
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
/* Scalar observations only. No stored pointer is dereferenced after the original request. */
static struct {
    uintptr_t record;
    volatile LONG thread;
    ULONGLONG deadline;
    unsigned state,paths,fresh_phase,existing_phase;
    unsigned state_logged,paths_logged;
    unsigned desired_hits,desired_invalid,desired_logged;   /* 024: the admitted desired-member bridge (A93589) was reached; EDX there is the invalid-member global */
} pair_tmp_trace;
static int pair_tmp_trace_on_thread(void)
{
    return (DWORD)InterlockedCompareExchange(&pair_tmp_trace.thread,0,0)==GetCurrentThreadId();
}
static int pair_tmp_trace_matches(const void* record)
{
    return pair_tmp_trace_on_thread()&&pair_tmp_trace.record==(uintptr_t)record&&
           GetTickCount64()<pair_tmp_trace.deadline;
}
static void pair_tmp_trace_state(const void* record,unsigned stage)
{
    if(pair_tmp_trace_matches(record))pair_tmp_trace.state=stage;
}
static void pair_tmp_trace_desired(const void* record,uint32_t invalid_member)
{
    if(pair_tmp_trace_matches(record)&&!pair_tmp_trace.desired_hits){pair_tmp_trace.desired_invalid=invalid_member;pair_tmp_trace.desired_hits=1;}
}
static void pair_tmp_trace_flush(void)
{
    if(pair_tmp_trace_on_thread()&&
       (pair_tmp_trace.state!=pair_tmp_trace.state_logged||pair_tmp_trace.paths!=pair_tmp_trace.paths_logged||pair_tmp_trace.desired_hits!=pair_tmp_trace.desired_logged)){
        cand_log("TMP-STATE-TRACE state=%u paths=%u fresh_phase=%u existing_phase=%u desired_bridge=%u invalid_member=%08x",
                 pair_tmp_trace.state,pair_tmp_trace.paths,pair_tmp_trace.fresh_phase,pair_tmp_trace.existing_phase,pair_tmp_trace.desired_hits,pair_tmp_trace.desired_invalid);
        pair_tmp_trace.state_logged=pair_tmp_trace.state;
        pair_tmp_trace.paths_logged=pair_tmp_trace.paths;
        pair_tmp_trace.desired_logged=pair_tmp_trace.desired_hits;
    }
}
#define TMP_STATE_TRACE(stage) pair_tmp_trace_state(record,stage)
#else
#define TMP_STATE_TRACE(stage) ((void)0)
#endif
static int pair_temporary_state(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
    EifEquipEntry entry;uint32_t selected=0,owner_key=0;
    TMP_STATE_TRACE(1);
    if(flags||!pair_identity()||!pair_tmp_adapter||
       !eif_tmp_take(&pair_tmp_ingress,&pair_tmp_registry,requested,record,
                     cand_registry()->incarnation,pair_selector(requested)!=NULL,&entry)){TMP_STATE_TRACE(2);return 0;}
    /* Same registration, actual owner key and record the wheel gate bound; spent once. */
    if(!eif_tmpad_record_owner(record,&owner_key)||owner_key!=(uint32_t)cand_registry()->owner.binding.owner||
#ifdef EIF_TMP_PREPICKUP
       eif_tmpown_confirm(&pair_tmp_owner,pair_tmp_read,NULL,&cand_registry()->owner,owner_key,
                          cand_registry()->incarnation,record,0)!=EIF_TMPOWN_OK||
#endif
       !eif_tmpad_state_take(pair_tmp_adapter,&entry,record,requested,owner_key,cand_registry()->incarnation)){TMP_STATE_TRACE(3);return 0;}
    /* Same actual-hand rule as the wheel gate: a stock selector 1..6, or the current registered member that is really in hand. */
    if(!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected)||
       !((selected>=1&&selected<=6)||pair_tmp_held_supported(NULL,selected,0))||!pair_identity()){TMP_STATE_TRACE(4);return 0;}
    TMP_STATE_TRACE(5);
    ro_state_with_caller(record,requested,flags,caller);
    TMP_STATE_TRACE(6);
    return 1;
}
#endif
#if !UPR_HUD_DRAW
typedef struct PairDrawReceipt {
    const void* record;
    uint32_t selector;
    unsigned entered, admitted;
} PairDrawReceipt;
static PairDrawReceipt* pair_draw_receipt;
#endif

static int pair_native_state(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
 PairSelectionMember* target=NULL,*outgoing=NULL;ExtraPlatformCapture cap={0};uint32_t selected=0;
 if(requested>=9){
  target=pair_selector(requested);
#if !UPR_HUD_DRAW
  if(!target)return pair_temporary_state(record,requested,flags,caller); /* EIF-TMP */
#endif
  if(!target||!pair_capture(target,&cap))return 0; /* no unknown/retired fixed-slot indexing */
  selected=cap.inventory.active_selector;
 }else if(!pair_session_current()){ro_state_with_caller(record,requested,flags,caller);return 0;}
 /* Outgoing is a native role. The sibling's capture is not its identity. */
 if((!target&&!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected))||!pair_identity()){
  if(requested<9)ro_state_with_caller(record,requested,flags,caller);
  return 0;
 }
 outgoing=pair_selector(selected);
#if !UPR_HUD_DRAW
 if(target&&selected>=IMR_FIRST_EXTRA_SELECTOR&&selected!=requested){
  ExtraPlatformCapture held={0};
  if(!pair_outgoing_proof(target,&cap,&held,0))return 0;
  cap=held;
 }else
#endif
 if(outgoing&&outgoing!=target&&!pair_capture(outgoing,&cap)){
  ro_state_with_caller(record,requested,flags,caller);return 0;
 }
 /* Existing history binding may observe the target before its first native
  * draw, while history is stock. Raw stock calls need no member capture. */
 if((outgoing||target)&&!InterlockedCompareExchange(&hic.bound,0,0)&&hic.setup_ok&&!hic.failed&&!hic_history_suspended())
  (void)hic_owner_common(record,&cap);
 if(!outgoing){
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
  /* A support or grenade reset can occur with a stock item selected. Only
   * reuse a history binding that is already current for this record. */
  HistoryRequestLifetime* history=&hic.lifetime;
  if(lw_native_ready&&(requested==3||requested==4)&&pair_history_enabled&&hic.enabled&&
     !hic_history_suspended()&&!history->active&&!history->failed&&history->ready&&history->ready(history->user)&&
     history->record==(uintptr_t)record&&history->thread==GetCurrentThreadId()&&history->session==cand_session.epoch_cell){
   pair_history_invoke(record,requested,flags);
   return target!=NULL;
  }
#endif
  ro_state_with_caller(record,requested,flags,caller);return target!=NULL;
 }
 /* This flag protects only the existing extra-writer observation. It is not
  * acquired around ordinary no-extra originals. Nested writer ownership stays
  * a separately identified limitation; no new permission is manufactured. */
 pair_selection.in_state=1;
 __try {pair_state_forward(outgoing,record,requested,flags,caller);}
 __finally {pair_selection.in_state=0;}
 return target!=NULL;
}
#ifdef EIF_FRAME_CONTEXT_PREPARATION
#endif
#ifdef EIF_EMPTY_SLOT_RETURN
static uint32_t err_request(const void*,uint32_t,uint64_t); /* empty_slot_return.inc */
static unsigned err_released(unsigned,const ExtraRegisterFrame*);
#endif
static int pair_state(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
    PairSelectionMember* owner;
    volatile unsigned normal=0;
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
    unsigned upr_pr=0,upr_pk=0; /* No legacy return-controller evaluation. */
#endif
    if(!pair_owner()||(uintptr_t)record!=pair_selection.record)UPR_PAIR_RET(UPR_X_DELEGATE,0);
#ifdef EIF_EMPTY_SLOT_RETURN
    requested=err_request(record,requested,caller); /* an empty added slot: the primary, as the game does */
#endif
#ifdef EIF_FRAME_CONTEXT_PREPARATION
#endif
#if !UPR_HUD_DRAW
    /* Claim the first matching entry before provider calls can reenter this hook. */
    PairDrawReceipt* receipt=pair_draw_receipt;
    if(!receipt||receipt->entered||receipt->record!=record||
       receipt->selector!=requested||flags)receipt=NULL;
    if(receipt)receipt->entered=1;
#endif
    /* The registered hook identifies a nested invocation before optional pair
     * checks or SDK capture. Even an ordinary identity-unavailable passthrough
     * must not let its helper borrow the parent's still-active observation. */
    if(!pair_selection.pending&&hic.lifetime.active&&(uintptr_t)record==hic.lifetime.record&&GetCurrentThreadId()==hic.lifetime.thread)
        hic.lifetime.scope.open=0;
#ifdef EIF_SPLIT_NATIVE_RETURN_OWNER
    /* Until both producer adapters are armed this check does not exist: returns behave as without the switch. */
    EifReturnProducer producer=eif_return_adapter_armed()?pair_return_producer(caller):0;
    if(producer&&!pair_return_owner_current(producer,record)){
        if(requested<9){
            ro_state_with_caller(record,requested,flags,caller);
            UPR_PAIR_RET(UPR_X_STOCK_DELEGATE,1);
        }
        UPR_PAIR_RET(UPR_X_IDENTITY_CONSUME,1);
    }
#endif

#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(eif_resident_owner_unavailable&&hic_action_owner.callbacks<=1){
        if(requested<9){ro_state_with_caller(record,requested,flags,caller);UPR_PAIR_RET(UPR_X_STOCK_DELEGATE,1);}
        UPR_PAIR_RET(UPR_X_IDENTITY_CONSUME,1);
    }
#endif
    /* Native return is not routed through the legacy temporary controller. */
    /* Native temporary requests use the same operand-driven route below. */
    if(!pair_identity()){
        if(requested<9&&!pair_selection.pending){ro_state_with_caller(record,requested,flags,caller);UPR_PAIR_RET(UPR_X_STOCK_DELEGATE,1);}
        UPR_PAIR_RET(UPR_X_IDENTITY_CONSUME,1);
    }
    owner=pair_selection.pending;
    if(pair_selection.capturing||pair_selection.in_state||pair_selection.in_apply||
       (!owner&&hic.lifetime.active&&(uintptr_t)record==hic.lifetime.record)){
        /* A raw ordinary original is not part of a pending/writer observation.
         * A provider reentry may invalidate the outer capture, not swallow it. */
        if(!owner){
            /* A real nested native invocation cannot borrow its parent's
             * history observation. Withdraw DATA only; never restart/reuse it. */
            if(requested>=9){
                PairSelectionMember* target=pair_selector(requested);ExtraPlatformCapture current={0};
                if(!target||!pair_capture(target,&current))UPR_PAIR_RET(UPR_X_IDENTITY_CONSUME,1);
            }
            ro_state_with_caller(record,requested,flags,caller);UPR_PAIR_RET(UPR_X_STOCK_DELEGATE,1);
        }
        UPR_PAIR_RET(UPR_X_BUSY_CONSUME,1);
    }
    if(!owner){
        int admitted=pair_native_state(record,requested,flags,caller);
#if !UPR_HUD_DRAW
        if(receipt)receipt->admitted=(unsigned)admitted;
#else
        (void)admitted;
#endif
        UPR_PAIR_RET(UPR_X_PAIR_FORWARD_RETURN,1);
    }
    if(owner->selection.requested!=requested||owner->selection.state!=NSC_REQUESTING||
       pair_selection.started_state||(requested>=9&&flags))UPR_PAIR_RET(UPR_X_SELECTION_CONSUME,1);
    pair_selection.in_state=1;pair_selection.started_state=1;
    __try {
        pair_state_forward(owner,record,requested,flags,caller);
        if(pair_selection.pending==owner&&pair_identity()){
            pair_selection.readback=1;
            pair_finish(nsc_state_returned(&owner->selection));
        }else pair_fault("PAIR_STATE_DRIFT");
        normal=1;
    } __finally {
        pair_selection.readback=pair_selection.in_state=0;
        if(!normal)pair_fault("PAIR_STATE_UNWIND");
    }
    UPR_PAIR_RET(UPR_X_PAIR_FORWARD_RETURN,1);
}

static void pair_enter_equip(void* record,uint32_t requested)
{
    volatile unsigned normal=0;
    uintptr_t site=cand_session.runtime.platform.game+0xa93e90;
    __try {
#ifdef EIF_TEST_STATE_TARGET
        {UssSelectStateFn call=EIF_TEST_STATE_TARGET(site);call(record,requested,0);}
#else
        ((UssSelectStateFn)site)(record,requested,0);
#endif
#if UPR_HUD_DRAW
        if(pair_selection.pending&&!pair_selection.started_state)pair_fault("PAIR_STATE_WRAPPER_OMITTED");
#endif
        normal=1;
    } __finally {
#if UPR_HUD_DRAW
        if(!normal&&pair_selection.pending)pair_fault("PAIR_STATE_ENTRY_UNWIND");
#else
        if(!normal)pair_fault("PAIR_STATE_ENTRY_UNWIND");
#endif
    }
}

static int pair_equip_current(uint32_t requested)
{
    void* record=NULL;
    if(!cand_equip_prepare(requested,&record))return 0;
    pair_enter_equip(record,requested);
    return 1;
}

static void pair_equip(uint32_t requested)
{
    (void)pair_equip_current(requested);
}

#ifdef EIF_SPLIT_PROVIDER
#include "split_provider_owner.inc"
#else
#ifdef EIF_PRIVATE_CLAIM_TRIAL
/* Consumer port ingress. Existing owner selection performs the current-member
 * checks and issues the same native state continuation as selector input. */
static inline int pair_uss_draw(void* context,unsigned local_name)
{
    PickupFrameContexts* frames=context;
    uint32_t selector;
    return frames==&eif_pair_actor.frames&&pair_owner()&&
        (selector=eif_claim_utility_selector(frames,local_name))!=0&&pair_equip_current(selector);
}
#endif

#ifdef EIF_PRIVATE_CLAIM_TRIAL
/* Maps a dedicated-key selector to the USS definition that owns it, then draws through the port above. */
static void pair_uss_key_press(uint32_t selector)
{
    for(unsigned i=0;i<sizeof USS_DEFINITIONS/sizeof USS_DEFINITIONS[0];++i){
        int accepted,owner_ok;uint32_t claimed;
        if(USS_DEFINITIONS[i].selector!=selector)continue;
        /* Both stage values are pure reads that pair_uss_draw repeats; they only name which stage refused. */
        owner_ok=pair_owner()!=0;claimed=eif_claim_utility_selector(&eif_pair_actor.frames,USS_DEFINITIONS[i].local_name);
        accepted=pair_uss_draw(&eif_pair_actor.frames,USS_DEFINITIONS[i].local_name);
        cand_log("INVENTORY-CAND USS_KEY_DRAW local=%u selector=%u owner=%d claim_selector=%u accepted=%d",
            USS_DEFINITIONS[i].local_name,selector,owner_ok,claimed,accepted);
        return;
    }
}
#endif
#endif /* EIF_SPLIT_PROVIDER */

#if !UPR_HUD_DRAW
/* The wheel can observe admission of its own native request, including defer.
 * The existing dedicated entry does not participate in the receipt. */
static enum PairDrawResult pair_wheel_draw(uint32_t selector)
{
    void* record=NULL;
    enum PairDrawResult preflight;
    PairDrawReceipt receipt={0};

    if(!pair_owner()||pair_draw_receipt)return PAIR_DRAW_REFUSED;
    pair_draw_receipt=&receipt;
    __try {
        preflight=pair_equip_preflight(selector,&record,1);
        if(preflight==PAIR_DRAW_ADMITTED){
            receipt.record=record;
            receipt.selector=selector;
            pair_enter_equip(record,selector);
            if(!receipt.admitted)preflight=PAIR_DRAW_REFUSED;
        }
    } __finally {pair_draw_receipt=NULL;}
    return preflight;
}

/* EIF-TMP: wheel gate for a registered create-on-equip entry. The selector names no
 * carried member and no carried member is captured or required. The confirmation
 * carries only a registration identity; the resource is the registered one, and the
 * offered resource must match it. Native state entry is the existing pair_enter_equip. */
#ifdef EIF_TMP_PREPICKUP
/* EIF-SAMPLES-025: one queued dedicated-selector request in flight. The record's own words (the same words the REQUEST-ORIGIN observation reads): +4 requested,
 * +0x10 phase, +0x14 pending. A queued request is mode == pending == the dedicated selector with phase 1 after the state call returned. It is verified from the
 * native record, never assumed, and it is not a held temporary (no member exists, nothing is spent, nothing is created). */
#define PAIR_TMP_DEFER_ABORT_MS 30000u   /* a queued request that natively neither completes nor moves on within this window is closed (and, only in an abort build, aborted once, never retried) */
#ifndef EIF_SAMPLES_DEFERRED_ABORT
#define EIF_SAMPLES_DEFERRED_ABORT 0   /* 0 = observe and close only (this package); 1 = also issue the ONE stock-selector request below. The request is a new native effect that no live run has qualified. */
#endif
static int pair_tmp_record_words(const void* record,uint32_t* mode,uint32_t* phase,uint32_t* pending)
{
    return record&&pair_tmp_read(NULL,(uint64_t)(uintptr_t)record+4,mode,4)&&pair_tmp_read(NULL,(uint64_t)(uintptr_t)record+0x10,phase,4)&&
           pair_tmp_read(NULL,(uint64_t)(uintptr_t)record+0x14,pending,4);
}
static int pair_tmp_defer_try_open(const EifEquipEntry* entry,const void* record,uint32_t owner_key,uint32_t previous)
{
    uint32_t mode=0,phase=0,pending=0;
    if(!pair_tmp_adapter||!entry||!pair_identity()||!pair_tmp_record_words(record,&mode,&phase,&pending))return 0;
    if(mode!=entry->selector||pending!=entry->selector||phase!=1u)return 0;      /* not a queued request: ordinary failed draw */
    return eif_tmpad_defer_open(pair_tmp_adapter,entry,record,owner_key,cand_registry()->incarnation,previous>=1u&&previous<=6u?previous:0u,CAND_NOW());
}
static void pair_tmp_defer_log(const char* what,uint32_t mode,uint32_t phase,uint32_t pending)
{
    const EifTmpAdapter* a=pair_tmp_adapter;
    cand_log("TMP-DEFERRED %s selector=%u previous=%u mode=%u phase=%u pending=%u opened=%u retired=%u aborted=%u seen[out=%u in=%u label=%u action=%u desired=%u current=%u pending=%u apply_current=%u apply_requested=%u]",what,
             a?a->deferred.selector:0u,a?a->deferred.previous:0u,mode,phase,pending,a?a->deferred.opened_total:0u,a?a->deferred.retired_total:0u,a?a->deferred.aborted_total:0u,
             a?a->deferred.seen[XR_OUT]:0u,a?a->deferred.seen[XR_IN]:0u,a?a->deferred.seen[XR_LABEL]:0u,a?a->deferred.seen[XR_ACTION]:0u,a?a->deferred.seen[XR_DESIRED]:0u,
             a?a->deferred.seen[XR_CURRENT]:0u,a?a->deferred.seen[XR_PENDING]:0u,a?a->deferred.seen[XR_APPLY_CURRENT]:0u,a?a->deferred.seen[XR_APPLY_REQUESTED]:0u);
}
/* Owner tick. The queued request ends in exactly one of: (retired) native moved on - another selector was requested, or the request is gone - (aborted) native left the
 * dedicated selector pending past the window or settled on it with no member: ONE ordinary stock request for the stock selector that was in hand, then the record closes;
 * (lost) the record, owner or session no longer matches: close without any native call. No retry, no creation, no stratagem, no throw, no counts. */
#ifdef EIF_SAMPLES_BLINK_OBSERVE
#include "samples_blink_read.h"

typedef struct {
    EifTmpAdapter* adapter;
    int departure;
} PairBlinkProof;

static BlinkEdges pair_blink_edges;
static uint64_t pair_blink_sequence;

static int pair_blink_scope(void* context,const BlinkScope* scope,BlinkEdge edge)
{
    PairBlinkProof* proof=context;
    EifTmpAdapter* a=proof->adapter;
    if(!pair_identity()||!pair_session_current()||scope->thread!=GetCurrentThreadId()||
       scope->session!=pair_selection.epoch)return 0;
    if(edge==BL_WITHDRAW)return proof->departure;
    return a->native.reads&&a->hold_open&&!a->begun&&a->tok.active&&
           a->owner.id==scope->actor&&a->owner.generation==scope->actor_generation&&
           a->tok.temp.id==scope->member&&a->tok.temp.generation==scope->member_generation&&
           a->entry.resource==scope->resource&&eif_smp_eq(a->held_temp,a->tok.temp)&&eif_tmpad_joined(a);
}

static int pair_blink_read(void* context,uint64_t at,void* out,size_t bytes)
{
    return bytes<=UINT32_MAX&&pair_tmp_read(context,at,out,(unsigned)bytes);
}

static uint64_t pair_blink_manager(void* context)
{
    uint64_t manager=0;
    uintptr_t cell=cand_api->global(cand_mod,"AbilityManager");
    uintptr_t game=cand_session.runtime.platform.game;
    if(!cell||cell!=game+0x3326640u||!pair_blink_read(context,cell,&manager,sizeof manager))return 0;
    return manager;
}

static uint32_t pair_blink_build(void)
{
    const HfApi* api=cand_api;
    uintptr_t game=cand_session.runtime.platform.game;
    if(!api||api->size<offsetof(HfApi,global)+sizeof api->global||!api->global||
       !api->code_matches||!api->build_id||!api->build_id()||
       strcmp(api->build_id(),"25480438")||!game||
       cand_session.runtime.platform.game_size<=0x3326648u)return 0;
    return api->code_matches(game+0x7caf40u,"4c 8b dc 49 89 5b 18 55 56 57 41 55 41 56 48 81")&&
           api->code_matches(game+0x7caf88u,"44 8b 41 20 44 8b 49 28 33 c9 44 0f af cb 41 8d 78 ff 45 85 c0 74 36 4c 8b 56 18 44 8b 5e 24")&&
           api->code_matches(game+0x7cb01fu,"80 7c 2f 10 00 0f 84 c4 00 00 00")&&
           api->code_matches(game+0x7c8887u,"41 39 45 0c 0f 86 ef 0c 00 00")&&
           api->code_matches(game+0x7c8921u,"49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0")?BLINK_BUILD:0;
}

static void pair_blink_record(BlinkScope scope,BlinkSample sample,BlinkEdge edge)
{
    if(sample.status==BL_DUPLICATE)return;
    cand_log("TMP-BLINK edge=%u status=%u seq=%llu session=%llu thread=%u actor=%u.%llu member=%u.%llu resource=%llx row=%u ability=%u active=%u",
             (unsigned)edge,(unsigned)sample.status,(unsigned long long)scope.sequence,
             (unsigned long long)scope.session,scope.thread,scope.actor,
             (unsigned long long)scope.actor_generation,scope.member,
             (unsigned long long)scope.member_generation,(unsigned long long)scope.resource,
             sample.index,sample.ability,sample.active);
}

#if defined(EIF_SAMPLES_HIP_LOCATOR) || defined(EIF_SAMPLES_A43_ONE_START)
#include "samples_private_review.h"

static uintptr_t pair_samples_named(const char* name,uintptr_t expected)
{
    const HfApi* api=cand_api;
    if(!expected||api->size<offsetof(HfApi,function)+sizeof api->function||!api->function)
        return 0;
    uintptr_t addr=api->function(cand_mod,name);
    return addr==expected?addr:0;
}
#endif

#if defined(EIF_SAMPLES_A43_ONE_START) && EIF_SAMPLES_A43_ONE_START
#include "samples_a43_effects.inc"

/* Included at the existing, opt-in A43 equip boundary. */
typedef uint64_t (*PairSamplesStart)(void*,uint32_t,uint32_t,uint32_t,float,uint64_t,uint64_t);
typedef uint8_t* (*PairA43Descriptor)(uint32_t);

static const char* pair_a43_effects(const BlinkReader* blink_reader, const BlinkScope* scope,
                                   uintptr_t game, uint32_t* index)
{
    PairA43Descriptor get = (PairA43Descriptor)pair_samples_named("EntityDescriptor", game + 0xfd9d40u);
    uintptr_t descriptor = get ? (uintptr_t)get(scope->member) : 0;
    unsigned char identity[16], closing[16];
    if (!effect_read(descriptor, identity, sizeof identity) ||
        blink_u64(identity) != scope->resource || blink_u32(identity + 8) != scope->member)
        return "effects-descriptor-missing-or-stale";
    int ready = effect_lookup(effect_manager(), scope->member, descriptor, index);
    if (!ready) return "effects-row-missing";
    if (ready != 1 || (uintptr_t)get(scope->member) != descriptor ||
        !effect_read(descriptor, closing, sizeof closing) || memcmp(identity, closing, sizeof identity))
        return "effects-row-invalid-or-stale";
    if (!blink_reader->current(blink_reader->context, scope, BL_EQUIP)) return "stale-equip";
    return NULL;
}

static void pair_samples_a43(const BlinkReader* blink_reader, const BlinkScope* scope, BlinkSample sample,
                             EifTmpAdapter* a)
{
    if (sample.status == BL_DUPLICATE) return;
    uintptr_t game = cand_session.runtime.platform.game;
    uint64_t manager = 0;
    uint32_t index = UINT32_MAX;
    const char* reason = NULL;
    PairSamplesStart start = NULL;
    if (pair_blink_edges.closed || !blink_same_scope(pair_blink_edges.equip, *scope))
        reason = "stale-equip";
    else if (sample.status != BL_PRESENT || sample.active)
        reason = "ability-not-idle";
    else if (!(start = (PairSamplesStart)pair_samples_named("StartAbility", game + 0x7caf40u)) ||
             !cand_api->code_matches(game + 0x7cafffu, "f6 41 14 01 74 1a 41 83 fd 01 75 14"))
        reason = "start-binding";
    else if (!eif_tmprd_is_local(a->native.reads, a->owner) ||
             !samples_idle_authority(blink_reader, scope, sample.index, &manager))
        reason = "held-authority";
    else
        reason = pair_a43_effects(blink_reader, scope, game, &index);
    if (reason) {
        cand_log("TMP-A43 decline reason=%s seq=%llu member=%u.%llu", reason,
                 (unsigned long long)scope->sequence, scope->member,
                 (unsigned long long)scope->member_generation);
        return;
    }
    (void)start((void*)(uintptr_t)manager, scope->member, 0xa43u, 1u, 1.0f, 0, 0);
    cand_log("TMP-A43 issued reason=exact-effects-row seq=%llu member=%u.%llu effects-index=%u",
             (unsigned long long)scope->sequence, scope->member,
             (unsigned long long)scope->member_generation, index);
}
#endif

#ifdef EIF_SAMPLES_HIP_LOCATOR
#include "samples_hip_trial.h"
typedef uint32_t* (*PairSamplesNetwork)(uint32_t*,uint32_t);
typedef uint8_t* (*PairSamplesDescriptor)(uint32_t);
typedef void* (*PairSamplesUnitFromHandle)(uint32_t);
typedef void (*PairSamplesVisibility)(uint32_t,uint8_t,uint8_t);

static int pair_hip_owner(const BlinkScope* scope)
{
    return scope->thread==GetCurrentThreadId()&&scope->session==pair_selection.epoch&&
           pair_session_current()&&
           pair_tmp_is_local(NULL,scope->actor,(const void*)pair_selection.record,scope->session)&&
           cand_registry()->owner.instance.generation==scope->actor_generation;
}

static const char* pair_hip_locate(const BlinkReader* reader,const BlinkScope* scope,
                                  BlinkEdge edge,SamplesHipIdentity* out)
{
    const HfApi* api=cand_api;
    const uintptr_t game=cand_session.runtime.platform.game,exe=cand_session.runtime.platform.exe;
    const size_t game_size=cand_session.runtime.platform.game_size;
    uint32_t compact=0,closing_compact=0;
    uint64_t manager=0,manager_again=0;
    SamplesHipLink first={0},again={0};
    EntityInstance life={0},closing={0};
    uint32_t key=UINT32_MAX,key_again=UINT32_MAX,unit;
    unsigned char desc[16],last[16];
    if(reader->build!=BLINK_BUILD)return "build";
    if(scope->resource!=BLINK_RESOURCE)return "held-resource";
    if(!exe)return "exe";
    if(!reader->current(reader->context,scope,edge))return "scope";
    if(!pair_hip_owner(scope))return "local-owner";
    if(!api->code_matches(game+0x11abb0au,"4c 8b 2d 0f b2 17 02 4c 89 bc 24 60 01 00 00 45 8b 9d 00 01 00 00 45 8b b5 08 01 00 00"))return "pin-root";
    if(!api->code_matches(game+0x11abb3bu,"49 8b 9d f8 00 00 00 41 8b b5 04 01 00 00"))return "pin-map";
    if(!samples_hip_compact_base(reader,game,game_size,&compact))return "pin-compact";
    uintptr_t cell=api->global(cand_mod,"AvatarManager");
    if(cell!=game+0x3326d20u)return "avatar-cell";
    if(!blink_read(reader,cell,0,&manager,sizeof manager)||!manager)return "avatar-manager";
    int facade=api->size>=offsetof(HfApi,entity_of_network)+sizeof api->entity_of_network&&api->entity_of_network;
    PairSamplesNetwork network=facade?NULL:(PairSamplesNetwork)pair_samples_named("EntityOfNetwork",game+0xfd9ba0u);
    if(!facade&&!network)return "bind-network";
    PairSamplesDescriptor descriptor=(PairSamplesDescriptor)pair_samples_named("EntityDescriptor",game+0xfd9d40u);
    if(!descriptor)return "bind-descriptor";
    PairSamplesUnitFromHandle unit_from_handle=(PairSamplesUnitFromHandle)
        pair_samples_named("UnitFromHandle",exe+0x9d8c0u);
    if(!unit_from_handle)return "bind-unit-handle";
    MEMORY_BASIC_INFORMATION target;
    if(!VirtualQuery((const void*)(uintptr_t)unit_from_handle,&target,sizeof target)||
       target.State!=MEM_COMMIT||target.AllocationBase!=(void*)exe||
       (target.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !((target.Protect&0xffu)==PAGE_EXECUTE||(target.Protect&0xffu)==PAGE_EXECUTE_READ||
         (target.Protect&0xffu)==PAGE_EXECUTE_READWRITE||(target.Protect&0xffu)==PAGE_EXECUTE_WRITECOPY))
        return "unit-handle-code";
    const char* why=samples_hip_link(reader,manager,scope->actor,compact,&first);
    if(why)return why;
    if(facade)key=api->entity_of_network(cand_mod,first.network);
    else if(network(&key,first.network)!=&key)return "network-return";
    if(!key||key==UINT32_MAX||key==scope->actor||key==scope->member)return "network-key";
    const EntityInstance owner=cand_registry()->owner.instance;
    if(!entity_instance_capture(pair_tmp_read,NULL,owner.session,owner.registry,key,&life))return "pouch-lifetime";
    uintptr_t entity_desc=(uintptr_t)descriptor(key);
    if(!blink_read(reader,entity_desc,0,desc,sizeof desc))return "descriptor-read";
    if(blink_u64(desc)!=UINT64_C(0xA9936CBE561E8180))return "pouch-resource";
    unit=blink_u32(desc+0xc);
    if(!unit_from_handle(unit))return "unit-dead";
    if(!blink_read(reader,cell,0,&manager_again,sizeof manager_again)||manager_again!=manager)return "avatar-changed";
    if(samples_hip_link(reader,manager,scope->actor,compact,&again))return "link-reread";
    if(first.index!=again.index||first.network!=again.network)return "link-changed";
    if(facade)key_again=api->entity_of_network(cand_mod,again.network);
    else if(network(&key_again,again.network)!=&key_again)return "network-reread";
    if(key_again!=key)return "network-changed";
    if((uintptr_t)descriptor(key)!=entity_desc||!blink_read(reader,entity_desc,0,last,sizeof last))return "descriptor-reread";
    if(memcmp(desc,last,sizeof desc))return "descriptor-changed";
    if(!unit_from_handle(unit))return "unit-retired";
    if(!entity_instance_capture(pair_tmp_read,NULL,owner.session,owner.registry,key,&closing))return "lifetime-reread";
    if(!entity_instance_same_lifetime(&life,&closing))return "lifetime-changed";
    if(!reader->current(reader->context,scope,edge)||!pair_hip_owner(scope))return "scope-changed";
    if(!samples_hip_compact_base(reader,game,game_size,&closing_compact)||
       compact!=closing_compact)return "compact-changed";
    if(!blink_read(reader,cell,0,&manager_again,sizeof manager_again)||manager_again!=manager)
        return "avatar-changed";
    if(samples_hip_link(reader,manager,scope->actor,closing_compact,&again)||
       first.index!=again.index||first.network!=again.network)return "link-changed";
    *out=(SamplesHipIdentity){*scope,life,manager,entity_desc,first.index,first.network,unit};
    return NULL;
}

#if defined(EIF_SAMPLES_HIP_HIDE_TRIAL) && EIF_SAMPLES_HIP_HIDE_TRIAL
static SamplesHipTicket pair_hip_ticket;

static int pair_hip_living(const BlinkReader* reader,const BlinkScope* scope)
{
    uintptr_t game=cand_session.runtime.platform.game;
    if(!cand_api->code_matches(game+0x92706fu,"44 8b 89 38 10 00 00 45 33 c0 8b 99 40 10 00 00")||
       !cand_api->code_matches(game+0x9270e4u,"48 69 c8 b8 01 00 00 49 8b 82 58 10 00 00 83 bc 01 9c 01 00 00 02"))return 0;
    uintptr_t cell=cand_api->global(cand_mod,"HealthManager");
    uint64_t manager=0,records=0,desc=0,descs=0;
    uint32_t row=0,count=0,owner=0,life=UINT32_MAX;
    return cell==game+0x3326688u&&blink_read(reader,cell,0,&manager,8)&&
           !samples_hip_index(reader,manager,0x1030,scope->actor,&row)&&
           blink_read(reader,manager,0x1020,&count,4)&&row<count&&
           blink_read(reader,manager,0x1048,&descs,8)&&blink_read(reader,descs,(uint64_t)row*8,&desc,8)&&
           blink_read(reader,desc,8,&owner,4)&&owner==scope->actor&&
           blink_read(reader,manager,0x1058,&records,8)&&
           blink_read(reader,records,(uint64_t)row*0x1b8+0x19c,&life,4)&&life==0;
}

#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
static const char* pair_gauge_hip(const BlinkReader*,const BlinkScope*,BlinkEdge,int,
                                  const SamplesHipIdentity*,const char*);
#else
#include "samples_visibility_bridge.h"

static const char* pair_hip_setter(PairSamplesVisibility* setter,SamplesSetterRoute* route)
{
    const HfApi* api=cand_api;
    uintptr_t exe=cand_session.runtime.platform.exe;
    size_t extent=0;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    MEMORY_BASIC_INFORMATION page;
    unsigned char bytes[sizeof samples_visibility_entry];
    *setter=NULL;
    *route=SAMPLES_SETTER_REFUSED;
    if(!api->module_base||!api->build_id||!api->build_id()||
       strcmp(api->build_id(),"25480438")||!exe||
       api->module_base("helldivers2.exe",&extent)!=exe||
       extent!=SAMPLES_VISIBILITY_IMAGE_SIZE||
       cand_session.runtime.platform.exe_size!=extent||
       exe>UINTPTR_MAX-extent)return "setter-module";
    if(!pair_tmp_read(NULL,exe,&dos,(unsigned)sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||
       dos.e_lfanew<(LONG)sizeof dos||(size_t)dos.e_lfanew>extent-sizeof nt||
       !pair_tmp_read(NULL,exe+(size_t)dos.e_lfanew,&nt,(unsigned)sizeof nt)||
       nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
       nt.OptionalHeader.SizeOfImage!=extent||
       nt.FileHeader.TimeDateStamp!=SAMPLES_VISIBILITY_IMAGE_STAMP)return "setter-image";
    const uintptr_t target=exe+SAMPLES_VISIBILITY_RVA;
    if(!VirtualQuery((const void*)target,&page,sizeof page)||page.State!=MEM_COMMIT||
       page.Type!=MEM_IMAGE||page.AllocationBase!=(void*)exe||
       page.Protect&(PAGE_GUARD|PAGE_NOACCESS)||target<(uintptr_t)page.BaseAddress||
       page.RegionSize<sizeof bytes||
       target-(uintptr_t)page.BaseAddress>page.RegionSize-sizeof bytes||
       !((page.Protect&0xffu)==PAGE_EXECUTE||(page.Protect&0xffu)==PAGE_EXECUTE_READ||
         (page.Protect&0xffu)==PAGE_EXECUTE_READWRITE||(page.Protect&0xffu)==PAGE_EXECUTE_WRITECOPY))
        return "setter-executable";
    if(!pair_tmp_read(NULL,target,bytes,(unsigned)sizeof bytes)||
       memcmp(bytes,samples_visibility_entry,sizeof bytes))return "setter-bytes";
    if(api->size<offsetof(HfApi,function)+sizeof api->function||!api->function)
        return "setter-sdk";
    uintptr_t named=api->function(cand_mod,"UnitSetUnitVisibility");
    *route=samples_setter_route(named,target,1,1,1);
    if(*route==SAMPLES_SETTER_REFUSED)return "setter-name-mismatch";
    *setter=(PairSamplesVisibility)target;
    return NULL;
}

static void pair_hip_visibility(void* context,uint32_t unit,unsigned visible)
{
    PairSamplesVisibility setter=*(PairSamplesVisibility*)context;
    setter(unit,(uint8_t)visible,1);
}
#endif
#endif

#ifdef EIF_SAMPLES_CONFIRMED_THROW
static int pair_hip_throw_ready(void);
#endif

static void pair_samples_hip(const BlinkReader* reader,const BlinkScope* scope,BlinkEdge edge,int confirmed_throw)
{
    SamplesHipIdentity current={0};
    const char* why=pair_hip_locate(reader,scope,edge,&current);
    (void)confirmed_throw;
#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
    why=pair_gauge_hip(reader,scope,edge,confirmed_throw,&current,why);
#elif defined(EIF_SAMPLES_HIP_HIDE_TRIAL) && EIF_SAMPLES_HIP_HIDE_TRIAL
    PairSamplesVisibility setter=NULL;
    SamplesSetterRoute route=SAMPLES_SETTER_REFUSED;
#ifdef EIF_SAMPLES_CONFIRMED_THROW
    if(!why&&!pair_hip_ticket.disabled&&edge==BL_EQUIP&&!pair_hip_throw_ready())
        why="throw-witness-unavailable";
#endif
    if(!why&&!pair_hip_ticket.disabled){
        uint32_t selector=UINT32_MAX;
        why=pair_hip_setter(&setter,&route);
        if(!why&&edge==BL_WITHDRAW&&!confirmed_throw&&
                (!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selector)||
                 selector<1||selector>6))why="nonordinary-return";
        else if(!why&&!pair_hip_living(reader,scope))why="owner-life";
        else if(!why&&(!pair_hip_owner(scope)||!reader->current(reader->context,scope,edge)))why="write-scope";
    }
    const int issued=samples_hip_trial_edge(&pair_hip_ticket,scope,edge,why?NULL:&current,!why,
                                           pair_hip_visibility,&setter);
    if(!why&&!issued)why="trial-disabled-or-ticket";
#endif
    if(why){
        cand_log("TMP-HIP seq=%llu edge=%u refused=%s",
                 (unsigned long long)scope->sequence,(unsigned)edge,why);
        return;
    }
    cand_log("TMP-HIP seq=%llu edge=%u session=%llu thread=%u actor=%u.%llu index=%u network=%u hip=%u.%u resource=a9936cbe561e8180 unit=%u",
             (unsigned long long)scope->sequence,(unsigned)edge,(unsigned long long)scope->session,scope->thread,
             scope->actor,(unsigned long long)scope->actor_generation,current.index,current.network,
             current.life.entity,(unsigned)current.life.generation,current.unit);
#if defined(EIF_SAMPLES_HIP_HIDE_TRIAL) && EIF_SAMPLES_HIP_HIDE_TRIAL && !defined(EIF_SAMPLES_HIP_GAUGE_TRIAL)
    cand_log("TMP-HIP-VIS seq=%llu issued=%s setter=%s close=%s",(unsigned long long)scope->sequence,
             edge==BL_EQUIP?"hide":"show",route==SAMPLES_SETTER_NAMED?"named":"pinned",
             confirmed_throw?"confirmed-throw":edge==BL_EQUIP?"equip":"ordinary");
#endif
}
#endif

#ifdef EIF_SAMPLES_FILL_OBSERVE
#include "samples_fill_observer.inc"
#endif

#ifdef EIF_SAMPLES_CONFIRMED_THROW
#include "samples_confirmed_throw.inc"
#endif

#ifdef EIF_SAMPLES_MATERIAL_IDENTITY
#include "samples_material_observe.inc"
#endif

#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
#include "samples_hip_gauge.inc"
#endif

/* True only for a confirmed zero sample count in the local hip pouch. An
 * unreadable pouch or an unknown build answers false, which leaves the wheel's
 * earlier behaviour in place. */
#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
static int pair_samples_count_current(void* context,const BlinkScope* scope,BlinkEdge edge)
{
    (void)context;(void)edge;
    return pair_hip_owner(scope);
}

static int ewn_samples_empty(void)
{
    if(!pair_identity()||!pair_session_current())return 0;
    const uintptr_t game=cand_session.runtime.platform.game;
    const EntityInstance owner=cand_registry()->owner.instance;
    const BlinkReader reader={NULL,pair_samples_count_current,pair_blink_manager,pair_blink_read,pair_blink_build()};
    const BlinkScope scope={1,pair_selection.epoch,owner.generation,0,BLINK_RESOURCE,GetCurrentThreadId(),
                            cand_registry()->owner.binding.owner,0};
    SamplesHipIdentity pouch={0};
    uint64_t count=0;
    unsigned char mode=0xff;
    return !pair_hip_locate(&reader,&scope,BL_EQUIP,&pouch)&&
           cand_api->code_matches(game+0x9d4901u,"4c 8b 1d a0 20 95 02 45 33 c9 45 8b c1")&&
           cand_api->code_matches(game+0x9d49bdu,"4c 6b c1 4c 4d 03 43 40 45 85 f6 75 25")&&
           cand_api->code_matches(game+0x9d4e01u,"80 7c 01 48 00")&&
           samples_count_read_mode(&reader,game+0x33269a8u,pouch.life.entity,&count,&mode)==SAMPLES_ZERO&&
           mode==0;
}
#else
static int ewn_samples_empty(void){return 0;}
#endif

static void pair_blink_equip(EifTmpAdapter* a)
{
    PairBlinkProof proof={a,0};
    BlinkReader reader={&proof,pair_blink_scope,pair_blink_manager,pair_blink_read,pair_blink_build()};
    BlinkScope scope={++pair_blink_sequence,pair_selection.epoch,a->owner.generation,
        a->tok.temp.generation,a->entry.resource,GetCurrentThreadId(),a->owner.id,a->tok.temp.id};
    if(pair_blink_edges.equip.sequence&&pair_blink_edges.equip.session!=scope.session)
        memset(&pair_blink_edges,0,sizeof pair_blink_edges);
    BlinkSample sample=blink_observe(&reader,&pair_blink_edges,scope,BL_EQUIP);
    pair_blink_record(scope,sample,BL_EQUIP);
#ifdef EIF_SAMPLES_FILL_OBSERVE
    if(sample.status!=BL_DUPLICATE&&reader.build==BLINK_BUILD&&pair_blink_scope(&proof,&scope,BL_EQUIP))
        pair_fill_edge(scope,BL_EQUIP);
#endif
#ifdef EIF_SAMPLES_HIP_LOCATOR
#ifdef EIF_SAMPLES_CONFIRMED_THROW
    pair_throw_close.active=0;
#endif
    pair_samples_hip(&reader,&scope,BL_EQUIP,0);
#ifdef EIF_SAMPLES_MATERIAL_IDENTITY
    pair_material_observe(&reader,&scope);
#endif
#endif
#if defined(EIF_SAMPLES_A43_ONE_START) && EIF_SAMPLES_A43_ONE_START
    pair_samples_a43(&reader,&scope,sample,a);
#endif
}

static void pair_blink_departure(EifTmpAdapter* a,eif_smp_ident old_member,eif_smp_ident old_owner)
{
    BlinkScope scope=pair_blink_edges.equip;
    PairBlinkProof proof={a,eif_tmprd_departure_witnessed(a->departure)};
    BlinkReader reader={&proof,pair_blink_scope,pair_blink_manager,pair_blink_read,BLINK_BUILD};
    if(!scope.sequence||pair_blink_edges.closed||scope.member!=old_member.id||
       scope.member_generation!=old_member.generation||scope.actor!=old_owner.id||
       scope.actor_generation!=old_owner.generation)return;
#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
    InterlockedExchange(&pair_gauge_owner_thread,0);
#endif
    BlinkSample sample=blink_observe(&reader,&pair_blink_edges,scope,BL_WITHDRAW);
    pair_blink_record(scope,sample,BL_WITHDRAW);
#ifdef EIF_SAMPLES_FILL_OBSERVE
    if(sample.status==BL_RETIRED)pair_fill_edge(scope,BL_WITHDRAW);
#endif
#if defined(EIF_SAMPLES_HIP_HIDE_TRIAL) && EIF_SAMPLES_HIP_HIDE_TRIAL
    if(pair_hip_ticket.open){
        if(sample.status==BL_RETIRED){
            reader.build=pair_blink_build();
#ifdef EIF_SAMPLES_CONFIRMED_THROW
            pair_hip_close_departure(&reader,&scope);
#else
            pair_samples_hip(&reader,&scope,BL_WITHDRAW,0);
#endif
        }else samples_hip_trial_edge(&pair_hip_ticket,&scope,BL_WITHDRAW,NULL,0,NULL,NULL);
    }
#endif
}
#endif

#if defined(EIF_SPLIT_RESIDENT_OWNER) && defined(EIF_TMP_PREPICKUP)
/* A creation call still on the stack uses the adapter's owner fields. */
static int pair_tmp_owner_idle(void)
{return !pair_tmp_adapter||(!pair_tmp_adapter->begun&&!pair_tmp_adapter->window_open);}

/* The body has changed. Native owns the old body's item and its cleanup, so this makes no native call: it only
 * forgets the hold, request and effect records, and points the reads at the new body's registry. A hip ticket
 * that an earlier refusal disabled stays disabled. */
static void pair_tmp_release_owner(const InventoryMembershipRegistry* fresh)
{
    EifTmpAdapter* a=pair_tmp_adapter;
    eif_tmp_disarm(&pair_tmp_ingress);
    eif_tmpown_release(&pair_tmp_owner);
    if(a){
        eif_tmpad_defer_close(a,0);
        memset(&a->tok,0,sizeof a->tok);
        a->hold_open=0;
        a->settled_receipt_due=0;
#ifdef EIF_W032_HELD_RULE
        a->hook.last_bound_valid=false;
#endif
        eif_tmpad_unbind(a,NULL);
    }
    if(pair_tmp_reads.retained)pair_tmp_reads.retained=&fresh->owner;
#ifdef EIF_SAMPLES_BLINK_OBSERVE
    memset(&pair_blink_edges,0,sizeof pair_blink_edges);   /* the sequence keeps counting, so no old scope can match */
#endif
#ifdef EIF_SAMPLES_CONFIRMED_THROW
    memset(&pair_throw_close,0,sizeof pair_throw_close);
#endif
#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
    InterlockedExchange(&pair_gauge_owner_thread,0);
    memset(&pair_gauge_trial.drawn,0,sizeof pair_gauge_trial.drawn);
    memset(&pair_held_gauge,0,sizeof pair_held_gauge);
#endif
#if defined(EIF_SAMPLES_HIP_HIDE_TRIAL) && EIF_SAMPLES_HIP_HIDE_TRIAL
    memset(&pair_hip_ticket.hidden,0,sizeof pair_hip_ticket.hidden);
    pair_hip_ticket.open=0;
#endif
}
#endif

static void pair_tmp_deferred_tick(void)
{
    EifTmpAdapter* a=pair_tmp_adapter;uint32_t mode=0,phase=0,pending=0,previous;
    void* record;
    if(!a)return;
    /* EIF-SAMPLES-026: a hold ends by native departure, which also happens outside the two creation windows. Observed here, no native call. */
    if(a->settled_receipt_due&&a->hold_open&&!a->begun&&pair_identity()&&pair_session_current()){   /* once, on the first owner tick after a creation: what native left in the record after the call returned */
        a->settled_receipt_due=0;
        if(pair_selection.record&&pair_tmp_record_words((const void*)pair_selection.record,&mode,&phase,&pending)){
            uint32_t selected=UINT32_MAX;(void)cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected);
            cand_log("TMP-CREATION settled record(mode=%u phase=%u pending=%u) selected=%u identity_fail_mask=0x%x (phase 0 after a created item = no draw phase/timer was set; 2 = native started a draw phase)",mode,phase,pending,selected,pair_identity_fail_mask());}
    }
#ifdef EIF_SAMPLES_BLINK_OBSERVE
    if(a->hold_open&&!a->begun&&pair_identity()&&pair_session_current()){
        eif_smp_ident old_member=a->tok.temp,old_owner=a->owner;
        if(eif_tmpad_observe_departure(a))pair_blink_departure(a,old_member,old_owner);
    }
#else
    if(a->hold_open&&!a->begun&&pair_identity()&&pair_session_current())(void)eif_tmpad_observe_departure(a);
#endif
    if(!a->deferred.open)return;
    if(!pair_identity()||!pair_session_current()||pair_selection.record!=(uintptr_t)a->deferred.record||
       !eif_tmpad_defer_matches(a,(const void*)pair_selection.record,(uint32_t)cand_registry()->owner.binding.owner,cand_registry()->incarnation)||
       !pair_tmp_record_words(a->deferred.record,&mode,&phase,&pending)){pair_tmp_defer_log("lost",mode,phase,pending);eif_tmpad_defer_close(a,0);return;}
    if(mode!=a->deferred.last_mode||phase!=a->deferred.last_phase||pending!=a->deferred.last_pending){   /* one line per change of the record words while in flight */
        a->deferred.last_mode=mode;a->deferred.last_phase=phase;a->deferred.last_pending=pending;pair_tmp_defer_log("progress",mode,phase,pending);}
    /* EIF-SAMPLES-026: the request stays in flight for as long as native WANTS the dedicated selector (mode). pending alone proves nothing: an interrupting state clears
     * it (phase 0, pending 0) and native asks again when that state ends. Only a different wish, or the record leaving, retires it. */
    if(mode!=a->deferred.selector){pair_tmp_defer_log("retired",mode,phase,pending);eif_tmpad_defer_close(a,0);return;}
    if(a->deferred.refused){
        /* A creation call was refused before any native effect (the module's own checks): the weapon was already stowed, so ask ONCE for the item that was in hand. */
        previous=a->deferred.previous;record=(void*)a->deferred.record;
        cand_log("TMP-DEFERRED creation call refused before any native effect: step=%u windows=%u",a->deferred.refuse_step,a->deferred.windows);
        pair_tmp_defer_log(previous?"refused_restore":"refused_unavailable",mode,phase,pending);
        eif_tmpad_defer_close(a,1);   /* closed BEFORE the request: the ordinary state entry for the stock selector must find no in-flight record */
        if(previous&&!pair_selection.pending&&!pair_selection.in_state&&!pair_selection.in_apply&&!InterlockedCompareExchange(&cand.bridge_failed,0,0)&&pair_identity()&&pair_session_current())
            pair_enter_equip(record,previous);
        return;
    }
    if(CAND_NOW()-a->deferred.started<PAIR_TMP_DEFER_ABORT_MS)return;   /* still natively in flight */
    pair_tmp_defer_log("expired_not_aborted",mode,phase,pending);   /* native kept asking for the dedicated selector for 30 s without creating; nothing is requested or reversed */
    eif_tmpad_defer_close(a,0);
}
/* EIF-SAMPLES-026: ADMISSION FOR ONE ACTUAL CREATION CALL (A94340 from A93950 FRESH or A954A8 EXISTING) while a delayed request is in flight. The request is the only thing
 * that survives the stow delay (registration, owner key, incarnation, exact record, selector). Everything call-local - the owner-read gate, begin/state_take, the
 * same-owner bind - is opened here for THIS invocation and closed in pair_tmp_creation_end. Returns 1 only when this exact invocation is the in-flight request's. */
static int pair_tmp_creation_begin(void* record,SwPath path)
{
    EifTmpAdapter* a=pair_tmp_adapter;uint32_t mode=0,phase=0,pending=0,owner_key=0,requested,selected=0;uint64_t inc;
    if(!a||!a->deferred.open||a->deferred.refused||a->begun||a->tok.active||a->hold_open||!a->bound||!a->cfg.valid||!record)return 0;
    /* Only the in-flight request's own record is "ours": any other record (another owner) is not this request and is never marked refused. */
    if((const void*)a->deferred.record!=record||!pair_tmp_record_words(record,&mode,&phase,&pending))return 0;
    requested=path==SW_PATH_FRESH?mode:pending;   /* FRESH: A9394C writes +14 after the window, +4 is the request; EXISTING: +14 is already written */
    if(requested!=a->deferred.selector)return 0;
    memset(pair_tmp_bt,0,sizeof pair_tmp_bt);   /* EIF-SAMPLES-029 receipt: the bridge observations below belong to this admitted creation call */   /* the player asked for something else: the request is retired by the tick, this window is an ordinary one */
    /* From here this IS the creation call of the request. Any refusal below happens before a native effect: the weapon is already stowed, the tick restores once. */
    ++a->deferred.windows;
    inc=cand_registry()->incarnation;
#define PAIR_TMP_CREATION_REFUSE(step) do{a->deferred.refuse_step=(step);a->deferred.refused=1;return 0;}while(0)
    if(!pair_owner())PAIR_TMP_CREATION_REFUSE(1);
#ifdef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
    if(!pair_identity())PAIR_TMP_CREATION_REFUSE(2);
#else
    if(!pair_identity()||!pair_session_hosting())PAIR_TMP_CREATION_REFUSE(2);
#endif
    if(pair_selection.record!=(uintptr_t)record||mode!=a->deferred.selector)PAIR_TMP_CREATION_REFUSE(3);
    if(!eif_tmpad_record_owner(record,&owner_key)||owner_key!=(uint32_t)cand_registry()->owner.binding.owner)PAIR_TMP_CREATION_REFUSE(4);
#ifdef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
    if(!pair_joined_samples_owner(owner_key,record,pair_selection.epoch,inc))PAIR_TMP_CREATION_REFUSE(2);
#endif
    if(!eif_tmpad_defer_matches(a,record,owner_key,inc))PAIR_TMP_CREATION_REFUSE(5);
    if(!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected)||
       !(selected==0u||(selected>=1u&&selected<=6u)||(selected>6u&&selected==a->deferred.hand_selected)))PAIR_TMP_CREATION_REFUSE(6);   /* the hand the request was admitted against; the held-row check below pins the member */
    if(eif_tmpown_bind(&pair_tmp_owner,pair_tmp_read,NULL,&cand_registry()->owner,owner_key,inc,record,0)!=EIF_TMPOWN_OK)PAIR_TMP_CREATION_REFUSE(7);
    if(!eif_tmpad_begin(a,&a->entry,record,owner_key,inc)){eif_tmpown_release(&pair_tmp_owner);PAIR_TMP_CREATION_REFUSE(8);}
    if(!eif_tmpad_state_take(a,&a->entry,record,requested,owner_key,inc)){
        (void)eif_tmpad_finish(a,&a->entry,record,owner_key,inc,0);eif_tmpown_release(&pair_tmp_owner);PAIR_TMP_CREATION_REFUSE(9);}
#undef PAIR_TMP_CREATION_REFUSE
    ++a->deferred.creations;
    a->window_open=1;
    return 1;
}
static void pair_tmp_creation_end(void* record,SwPath path,int armed)
{
    EifTmpAdapter* a=pair_tmp_adapter;uint32_t owner_key=0,mode=0,phase=0,pending=0,selected=0;unsigned ran;
    if(!a||!armed)return;
    ran=a->hook.original_calls!=a->calls0;
    (void)eif_tmpad_record_owner(record,&owner_key);
#ifdef EIF_SAMPLES_BLINK_OBSERVE
    if(eif_tmpad_finish(a,&a->entry,record,owner_key,cand_registry()->incarnation,1))pair_blink_equip(a);
#else
    (void)eif_tmpad_finish(a,&a->entry,record,owner_key,cand_registry()->incarnation,1);
#endif
    a->window_open=0;
    eif_tmpown_release(&pair_tmp_owner);
    /* One bounded receipt per admitted creation call (at most one per request): which caller, what the module did, and what the record and the hand look like afterwards.
     * The record is read INSIDE the window, before the native caller writes its post-return draw phase; the settled values come in the one TMP-CREATION settled line below. */
    (void)pair_tmp_record_words(record,&mode,&phase,&pending);
    if(!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected))selected=UINT32_MAX;
    cand_log("TMP-CREATION path=%s originals=%u status=%u why=%u token=%u hold=%u record(mode=%u phase=%u pending=%u) selected=%u windows=%u creations=%u identity_fail_mask=0x%x",path==SW_PATH_FRESH?"FRESH":"EXISTING",
             a->hook.original_calls-a->calls0,(unsigned)a->hook.last_status,(unsigned)a->hook.last_why,(unsigned)a->tok.active,a->hold_open,mode,phase,pending,selected,a->deferred.windows,a->deferred.creations,pair_identity_fail_mask());
    {   /* what the native call left behind and which post-creation check refused (module verification detail; spawn/handoff witnesses valid only inside the invocation, so read the receipts) */
        const eif_samples_result* vr=&a->hook.last_result;
        cand_log("TMP-CREATION verify valid=%u owner_status=%u auth=%u child_status=%u read_ok=%u row_valid=%u empty=%u held(selected=%u member=%u.%u) temp=%u.%u spawn(issued=%u key=%u resource_ok=%u conflict=%u) last_bound=%u.%u(valid=%u) incoming_seen=%u final_seen=%u equip_issued=%u",
                 (unsigned)vr->vf.valid,vr->vf.owner_status,vr->vf.auth,vr->vf.child_status,(unsigned)vr->vf.read_ok,(unsigned)vr->vf.row_valid,(unsigned)vr->vf.empty,
                 vr->vf.selected,vr->vf.member_id,vr->vf.member_generation,vr->vf.temp_id,vr->vf.temp_generation,
                 (unsigned)a->hook.spawn_issued,a->hook.spawn_key,(unsigned)(a->hook.spawn_resource==a->cfg.container_resource),(unsigned)a->hook.spawn_conflict,
                 a->hook.last_bound.id,a->hook.last_bound.generation,(unsigned)a->hook.last_bound_valid,a->incoming_seen,a->final_seen,(unsigned)vr->equip_issued);
    }
    {   /* EIF-SAMPLES-030: the exact auth operands (auth 3 = temp is child/owner, owner differs, or resource differs; attached=0 with resource=0 = the member read failed) */
        const eif_samples_result* ar=&a->hook.last_result;
        cand_log("TMP-CREATION auth resolved=%u alive=%u attached=%u entity_owner=%u.%u retained_owner=%u.%u entity_resource=%llx configured_resource=%llx child=%u",
                 (unsigned)ar->vf.ent_resolved,(unsigned)ar->vf.ent_alive,(unsigned)ar->vf.ent_attached,ar->vf.ent_owner_id,ar->vf.ent_owner_generation,
                 a->owner.id,a->owner.generation,(unsigned long long)ar->vf.ent_resource,(unsigned long long)a->cfg.container_resource,a->child_before.child.id);
    }
    {   /* EIF-SAMPLES-029 receipts, taken before anything is cleared: the spawn witness as the invocation unwound, each consumer's deciding step, and how each bridge saw selector 11 */
        unsigned k;
        cand_log("TMP-CREATION witness spawn(valid=%u issued=%u key=%u resource_ok=%u conflict=%u) consumer_in(calls=%u step=%u flags=0x%x slot=%u key=%u) consumer_final(calls=%u step=%u flags=0x%x slot=%u key=%u) binding(manager=%llx row=%llx owner=%u)",
                 a->hook.last_spawn_valid,a->hook.last_spawn_issued,a->hook.last_spawn_key,a->hook.last_spawn_resource_ok,a->hook.last_spawn_conflict,
                 a->consumer_calls[0],a->consumer_step[0],a->consumer_flags[0],a->consumer_slot[0],a->consumer_key[0],
                 a->consumer_calls[1],a->consumer_step[1],a->consumer_flags[1],a->consumer_slot[1],a->consumer_key[1],
                 (unsigned long long)cand_registry()->owner.binding.manager,(unsigned long long)cand_registry()->owner.binding.row,(unsigned)cand_registry()->owner.binding.owner);
        {   /* Hypothesis receipt (029): native may move the owner's table/row arrays while it adds the new member, leaving the retained binding (and the row it names) stale.
             * Re-resolve the SAME manager/owner now and compare every binding field with the retained one; read selected/held slot at BOTH rows. Read-only, no decision input. */
            const SnapshotBinding* ob=&cand_registry()->owner.binding;SnapshotBinding fresh;uint32_t fsel=UINT32_MAX,fheld=UINT32_MAX,osel=UINT32_MAX,oheld=UINT32_MAX;unsigned diff=0,ok;
            memset(&fresh,0,sizeof fresh);
            ok=snapshot_binding_resolve(pair_tmp_read,NULL,ob->manager,ob->owner,&fresh)?1u:0u;
            if(ok){
                diff=(ob->row!=fresh.row?1u:0u)|(ob->descriptor!=fresh.descriptor?2u:0u)|(ob->index!=fresh.index?4u:0u)|(memcmp(ob->table,fresh.table,20)?8u:0u)|
                     (memcmp(ob->arrays,fresh.arrays,24)?16u:0u)|(memcmp(ob->identity,fresh.identity,24)?32u:0u);
                if(!pair_tmp_read(NULL,fresh.row+28u,&fsel,4))fsel=UINT32_MAX;
                if(!pair_tmp_read(NULL,fresh.row+0x10u,&fheld,4))fheld=UINT32_MAX;
            }
            if(!pair_tmp_read(NULL,ob->row+28u,&osel,4))osel=UINT32_MAX;
            if(!pair_tmp_read(NULL,ob->row+0x10u,&oheld,4))oheld=UINT32_MAX;
            cand_log("TMP-CREATION rebind fresh_ok=%u diff=0x%x(1 row 2 descriptor 4 index 8 table 16 arrays 32 identity) retained_row=%llx fresh_row=%llx retained(selected=%u held=%u) fresh(selected=%u held=%u) arrays_retained=%llx/%llx/%llx arrays_fresh=%llx/%llx/%llx",
                     ok,diff,(unsigned long long)ob->row,(unsigned long long)fresh.row,osel,oheld,fsel,fheld,
                     (unsigned long long)binding_u64(ob->arrays),(unsigned long long)binding_u64(ob->arrays+8),(unsigned long long)binding_u64(ob->arrays+16),
                     (unsigned long long)binding_u64(fresh.arrays),(unsigned long long)binding_u64(fresh.arrays+8),(unsigned long long)binding_u64(fresh.arrays+16));
        }
        for(k=0;k<XR_BRIDGE_COUNT;++k)if(pair_tmp_bt[k].entered||pair_tmp_bt[k].calls)
            cand_log("TMP-CREATION bridge kind=%u entered=%u calls=%u result=%u ordinary=%u step=%u owner_reg=%u manager=%llx row=%llx held_slot=%u",k,pair_tmp_bt[k].entered,pair_tmp_bt[k].calls,pair_tmp_bt[k].result,pair_tmp_bt[k].ordinary,
                     pair_tmp_bt[k].step,pair_tmp_bt[k].owner_reg,(unsigned long long)pair_tmp_bt[k].manager,(unsigned long long)pair_tmp_bt[k].row,pair_tmp_bt[k].slot);
    }
    a->settled_receipt_due=a->tok.active?1u:0u;
    if(a->tok.active||ran)eif_tmpad_defer_close(a,0);   /* native created something (held or not): the request is complete; the hold, if any, keeps the configuration */
    else a->deferred.refused=1;                         /* refused before any native effect: the tick restores the previous item once */
}
#endif /* EIF_TMP_PREPICKUP (deferred request helpers) */
#ifndef EIF_TEST_DRAW_TRACE
#define PAIR_TMP_TRACE(n) ((void)0)   /* HOST only seam: names the refusal point of the temporary wheel gate */
#else
#define PAIR_TMP_TRACE(n) EIF_TEST_DRAW_TRACE(n)
#endif
static enum PairDrawResult pair_wheel_draw_temporary(EifEquipConfirm confirm,uint64_t offered_resource)
{
    EifEquipEntry entry;
    PairDrawReceipt receipt={0};
    uint32_t selected=0,owner_key=0;
    volatile enum PairDrawResult result=PAIR_DRAW_REFUSED;
    volatile unsigned bound=0;
    void* record;
    if(!pair_owner()||pair_draw_receipt||pair_tmp_ingress.armed||!pair_tmp_binder.bind){PAIR_TMP_TRACE(1);return PAIR_DRAW_REFUSED;}
    /* A state receipt is not an equip: without the real switch adapter as the installed
     * binder nothing is armed and no native call is made. */
    if(!pair_tmp_adapter||pair_tmp_binder.bind!=eif_tmpad_bind||pair_tmp_binder.ctx!=pair_tmp_adapter){PAIR_TMP_TRACE(2);return PAIR_DRAW_REFUSED;}
    if(eif_tmp_qualify(&pair_tmp_registry,confirm,cand_registry()->incarnation,
                       pair_selector(confirm.selector)!=NULL,&entry)!=EIF_DRAW_TEMPORARY||
       entry.resource!=offered_resource){PAIR_TMP_TRACE(3);return PAIR_DRAW_REFUSED;}
    if(!pair_identity()||pair_selection.pending||pair_selection.in_state||pair_selection.in_apply||pair_selection.capturing||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0)||
#ifndef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
       !pair_session_hosting()||
#endif
       !cand_native_pin(cand_session.runtime.platform.game+0xa93e90,extra_state_pin,sizeof extra_state_pin)||
       !cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected)||
       !((selected>=1&&selected<=6)||pair_tmp_held_supported(NULL,selected,0)))
        {PAIR_TMP_TRACE(4);return PAIR_DRAW_REFUSED;}
    record=(void*)pair_selection.record;
    /* The record's own owner key must be the registered owner; read before any state call. */
    if(!record||!eif_tmpad_record_owner(record,&owner_key)||!owner_key||
       owner_key!=(uint32_t)cand_registry()->owner.binding.owner){PAIR_TMP_TRACE(5);return PAIR_DRAW_REFUSED;}
#ifdef EIF_JOINED_SAMPLES_PRIVATE_TRIAL
    if(!pair_joined_samples_owner(owner_key,record,pair_selection.epoch,cand_registry()->incarnation)){
        PAIR_TMP_TRACE(4);return PAIR_DRAW_REFUSED;
    }
#endif
#ifdef EIF_TMP_PREPICKUP
    /* Same-owner native key: the retained BoundSnapshot's full key is live and is this record's owner. */
    if(eif_tmpown_bind(&pair_tmp_owner,pair_tmp_read,NULL,&cand_registry()->owner,owner_key,
                       cand_registry()->incarnation,record,0)!=EIF_TMPOWN_OK){PAIR_TMP_TRACE(6);return PAIR_DRAW_REFUSED;}
#endif
    if(!pair_tmp_binder.bind(pair_tmp_binder.ctx,&entry)){
#ifdef EIF_TMP_PREPICKUP
        eif_tmpown_release(&pair_tmp_owner);
#endif
        {PAIR_TMP_TRACE(7);return PAIR_DRAW_REFUSED;}
    }
    bound=1;
    if(!eif_tmpad_begin(pair_tmp_adapter,&entry,record,owner_key,cand_registry()->incarnation)){
        if(pair_tmp_binder.unbind)pair_tmp_binder.unbind(pair_tmp_binder.ctx,&entry);
#ifdef EIF_TMP_PREPICKUP
        eif_tmpown_release(&pair_tmp_owner);
#endif
        {PAIR_TMP_TRACE(8);return PAIR_DRAW_REFUSED;}
    }
    pair_draw_receipt=&receipt;
    __try {
        if(eif_tmp_arm(&pair_tmp_ingress,&entry,cand_registry()->incarnation,record)){
            receipt.record=record;
            receipt.selector=entry.selector;
            pair_enter_equip(record,entry.selector);
            /* Admitted only if the exact temporary reached the module and both consumers. */
            if(eif_tmpad_finish(pair_tmp_adapter,&entry,record,owner_key,cand_registry()->incarnation,receipt.admitted?1:0)){
                result=PAIR_DRAW_ADMITTED;
#ifdef EIF_SAMPLES_BLINK_OBSERVE
                pair_blink_equip(pair_tmp_adapter);
#endif
            }
        }
    } __finally {
        eif_tmp_disarm(&pair_tmp_ingress);
#ifdef EIF_TMP_PREPICKUP
        eif_tmpown_release(&pair_tmp_owner);
#endif
        if(pair_tmp_adapter&&pair_tmp_adapter->begun)(void)eif_tmpad_finish(pair_tmp_adapter,&entry,record,owner_key,cand_registry()->incarnation,0);
        pair_draw_receipt=NULL;
        if(result!=PAIR_DRAW_ADMITTED&&bound){
            /* EIF-SAMPLES-025: native may have QUEUED the request (state call returned, selection pending, no creation). Then the configuration must outlive this call:
             * the later observations of the dedicated selector (APPLY_REQUESTED and the others) belong to this request. One bounded in-flight record, no member. */
#ifdef EIF_TMP_PREPICKUP
            if(!pair_tmp_defer_try_open(&entry,record,owner_key,selected))
#endif
            if(pair_tmp_binder.unbind)pair_tmp_binder.unbind(pair_tmp_binder.ctx,&entry);
        }
    }
    return result;
}
#endif

static int pair_apply(void* manager,uint32_t owner,uint32_t selection,uint64_t caller)
{
    PairSelectionMember* member;
    NscAdmission admission;
    NscEntryCall call={(uintptr_t)manager,owner,selection,caller};
    volatile unsigned normal=0;
    if(owner!=(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0)||
       (uintptr_t)manager!=(uintptr_t)InterlockedCompareExchange64(&cand.registered_manager,0,0)||!owner)
        LAP_RETV(LAP_D_PAIR_DELEGATE_OWNER,0)
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(eif_resident_owner_unavailable&&hic_action_owner.callbacks<=1)return selection>=9;
#endif
    if(!pair_owner()){
        if(selection<9)return PAIR_APPLY_NATIVE_FORWARD;
        LAP_NOTE(LAP_D_PAIR_DELEGATE_NOT_OWNER) pair_guard();return 0;
    }
    /* Ordinary effects require no optional pair capture/session or entry data.
     * A genuine outstanding EIF request still takes its own child path. */
    if(selection<9&&!pair_selection.pending){pair_native_before_effect();return PAIR_APPLY_NATIVE_FORWARD;}
    if(InterlockedCompareExchange(&cand.snapshot_pending,0,0))return 1;
#if defined(NAH_RETURN_OBSERVER)&&defined(NAH_RETURN_RESTORE)
    if(nar.waiting&&nrr.adapter.prepared&&nah_member.slot&&selection==EIF163_EXTRA_SELECTOR&&!pair_selection.pending){++pair_return_applies;if(LAP_NOTE_IF(nrr_apply(manager,owner,selection,caller),LAP_D_PAIR_CLAIM_RETURN))return 1;}
#endif
    if(!pair_identity())LAP_RET2(LAP_D_PAIR_CONSUME_IDENTITY,LAP_D_PAIR_DELEGATE_IDENTITY,selection>=9||pair_selection.pending!=NULL)
    member=pair_selection.pending;
    if(!member){
        ExtraPlatformCapture cap={0};
        if(pair_selection.capturing||pair_selection.in_apply)return 1;
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
        /* EIF-SAMPLES-030: the registered private temporary selector is not a registered extra member, so the path below answered "handled" (return 1) and the
         * game's own 9AAA50 never ran for it: the selected member stayed stock, the incoming consumer (9AAC2D) was never reached and verification failed (live 028/029).
         * Forward the game's own call, unchanged, only for that exact selector while its creation is inside the admitted invocation or its hold is open; the
         * existing XR_IN / XR_LABEL bridges own what native does for it. Anything else keeps the old result. */
        {const EifTmpAdapter* ta=pair_tmp_adapter;
         if(ta&&ta->cfg.valid&&selection==ta->cfg.sample_selector&&(ta->hook.current_record||ta->tok.active||ta->hold_open)){
             pair_native_before_effect();return PAIR_APPLY_NATIVE_FORWARD;}}
#endif
        if(selection>=9){
            member=pair_selector(selection);
            if(!member||!pair_capture(member,&cap))return 1;
#if !UPR_HUD_DRAW
            if(cap.inventory.active_selector>=IMR_FIRST_EXTRA_SELECTOR&&cap.inventory.active_selector!=selection){
                ExtraPlatformCapture outgoing={0};
                if(!pair_outgoing_proof(member,&cap,&outgoing,0))return 1;
            }
#endif
        }
        /* Reuse the existing native delegation disposition: it skips BOTH the
         * transaction admission and registered-unadmitted second apply guard.
         * It carries no permission beyond this actual callback. */
        pair_native_before_effect();return PAIR_APPLY_NATIVE_FORWARD;
    }
    if(pair_selection.capturing||pair_selection.in_apply||!pair_selection.started_state||
       selection!=member->selection.requested)LAP_RETV(LAP_D_PAIR_CONSUME_BUSY,1)
    pair_selection.in_apply=1;
    __try {
        admission=nsc_entry_begin(&member->selection,&call);
        if(admission.disposition!=NSC_DISP_ADMITTED_CONTEXT||!pair_identity()||
           InterlockedCompareExchange(&cand.snapshot_pending,0,0)||
           InterlockedCompareExchange(&cand.bridge_failed,0,0)){
            LAP_NOTE(LAP_D_PAIR_REFUSED) pair_fault("PAIR_APPLY_REFUSED");
        }else{
            LAP_NOTE(LAP_D_PAIR_STOCK_FORWARDED) PAIR_NATIVE_APPLY_CALL(0,manager,owner,selection,caller,UPR_ORIG_CALL(UPR_P_PAIR_STOCK_APPLY,selection,LAP_ORIG(LAP_O_PAIR_STOCK,((UssSelectWeaponFn)extra_select_original)(manager,owner,selection))));
            if(!pair_session_current()||pair_selection.pending!=member)pair_fault("PAIR_APPLY_DRIFT");
            else{
                nsc_entry_end(&member->selection);
                pair_selection.child_returned=1;
            }
        }
        normal=1;
    } __finally {
        pair_selection.in_apply=0;
        if(!normal)pair_fault("PAIR_APPLY_UNWIND");
    }
    return 1;
}

static void pair_native_apply_begin(PairNativeApplyScope* c,unsigned enabled,void* manager,uint32_t owner,uint32_t selection,uint64_t caller)
{
 memset(c,0,sizeof *c);c->previous=pair_native_apply_scope;c->live=1;
 /* Every original shadows its parent, including an owned/non-target original.
  * No SDK call or target read is added at this boundary. */
 if(enabled&&selection==5&&caller==cand_session.runtime.platform.game+0xb7d7e5&&pair_identity()&&
    !pair_selection.pending&&!nah.attempted&&!nar.waiting){
  c->thread=GetCurrentThreadId();c->callbacks=hic_action_owner.callbacks;c->owner=owner;c->manager=(uintptr_t)manager;
  c->record=pair_selection.record;c->epoch=cand_session.epoch_cell;c->session=eif_pair_actor.session;
  c->valid=c->callbacks&&owner==cand_registry()->owner.binding.owner&&c->manager==cand_registry()->owner.binding.manager;
  for(unsigned i=0;i<eif_pair_actor.count;++i){
   const PairSelectionMember* m=&pair_selection.members[i];const PickupMemberContext* p=m->pickup;
   PairNativeMemberEvidence* e=&c->members[i];
   if(!pair_member_current(m))continue; /* only the actual OUT operand will require a member */
   e->handle=p->registered;e->registration=p->operation.registration;e->lifetime=p->lifetime;
   e->pickup_identity=(uintptr_t)p;e->selector=p->selector;e->expected=p->operation.evidence;
   /* Own association was checked above. A missing other member never changes
    * shared validity; the later native OUT operand selects its own tuple. */
  }
 }
 pair_native_apply_scope=c;
}
static void pair_native_apply_end(PairNativeApplyScope* c,unsigned abnormal)
{
 if(abnormal&&c->previous)c->previous->faulted=1;
 c->live=0;pair_native_apply_scope=c->previous;
}
typedef struct PairOutCapture {
 PairSelectionMember* member;ExtraPlatformCapture current;unsigned calls,captured;
} PairOutCapture;
static int pair_bridge_capture_full(PairSelectionMember* member,ExtraSlotEvidence* evidence,ExtraPlatformCapture* full,unsigned outgoing)
{
 ExtraPlatformCapture cap={0};cand.query_capture_valid=0;
 if(!pair_capture_role(member,&cap,outgoing)||!cap.interaction_admissible)return 0;
 cand.query_capture=cap;cand.query_capture_valid=1;*evidence=cap.evidence;if(full)*full=cap;return 1;
}
static int pair_bridge_capture(void* user,ExtraSlotEvidence* evidence)
{return pair_bridge_capture_full(user,evidence,NULL,0);}
static int pair_bridge_capture_outgoing(void* user,ExtraSlotEvidence* evidence)
{return pair_bridge_capture_full(user,evidence,NULL,1);}
static int pair_out_capture(void* user,ExtraSlotEvidence* evidence)
{
 PairOutCapture* q=user;q->captured=0;
 if(q->calls++)return 0; /* Do not retry a changed/reentered lookup. */
 q->captured=(unsigned)pair_bridge_capture_full(q->member,evidence,&q->current,1);return (int)q->captured;
}
static int pair_out_local(const PairNativeApplyScope* c,const ExtraRegisterFrame* f,unsigned i)
{
 return c&&c==pair_native_apply_scope&&c->live&&c->valid&&!c->faulted&&i<eif_pair_actor.count&&pair_owner()&&
  GetCurrentThreadId()==c->thread&&hic_action_owner.callbacks==c->callbacks&&!pair_selection.pending&&
  !nah.attempted&&!nar.waiting&&!cand.stopped&&!ro_native_exception&&
  !InterlockedCompareExchange(&cand.bridge_failed,0,0)&&!InterlockedCompareExchange(&cand.snapshot_pending,0,0)&&
  !InterlockedCompareExchange(&cand.guard_record,0,0)&&pair_identity()&&
  cand_session.epoch_cell==c->epoch&&pair_selection.record==c->record&&
  asr_session_equal(&c->session,&eif_pair_actor.session)&&f&&
  f->gpr[XR_RDX]==c->members[i].selector&&f->gpr[XR_RBP]==5&&f->gpr[XR_R13]==c->manager&&
  f->gpr[XR_RBX]==c->owner&&f->gpr[XR_R15]==c->members[i].expected.owner.binding.row;
}
static int pair_out_missing_only(const PairNativeApplyScope* c,const ExtraRegisterFrame* f,unsigned i,
 const PairOutCapture* q,const ExtraSelectionEntry* entry_before)
{
 const PickupMemberContext* p;const ExtraSlotEvidence* fresh;const ExtraSelectionEntry* e;const PairNativeMemberEvidence* before;
 if(!pair_out_local(c,f,i)||!q->captured||q->calls!=1||q->member!=&pair_selection.members[i])return 0;
 before=&c->members[i];p=q->member->pickup;fresh=&q->current.evidence;e=&p->entry;
 if((uintptr_t)p!=before->pickup_identity||p->selector!=before->selector||
    !imr_handle_equal(p->registered,before->handle)||
    !imr_handle_equal(p->operation.handle,before->handle)||p->operation.state!=&p->runtime.extra||
    p->operation.registration!=before->registration||p->operation.lifetime!=before->lifetime||
    p->lifetime!=before->lifetime||p->runtime.extra.registration!=before->registration||
    !extra_slot_current(&p->runtime.extra,fresh)||q->current.action.action.record!=c->record||
    fresh->parent!=c->owner||fresh->owner.binding.manager!=c->manager||fresh->owner.binding.owner!=c->owner||
    fresh->owner.binding.row!=f->gpr[XR_R15]||
    !snapshot_binding_equal(&before->expected.owner.binding,&fresh->owner.binding)||
    !entity_instance_same_lifetime(&before->expected.owner.instance,&fresh->owner.instance)||
    !entity_instance_same_lifetime(&before->expected.member,&fresh->member)||
    memcmp(before->expected.descriptor,fresh->descriptor,24)||
    memcmp(e,entry_before,sizeof *e)||e->active||e->interrupted||e->thread!=c->thread)return 0;
 /* Check absence versus stale/corrupt authority only AFTER independently choosing
  * and freshly verifying the OUT tuple. Neither entry nor active/held selects it. */
 if(!e->serial){
  if(e->token||e->registration||e->manager||e->row||e->owner||e->outgoing||e->incoming||e->member)return 0;
 }else if(!e->token||e->token!=e->serial||e->registration!=before->registration||
          e->manager!=c->manager||e->owner!=c->owner||e->row!=f->gpr[XR_R15]||e->member!=fresh->member.entity)return 0;
 return pair_out_local(c,f,i);
}
/* An association removed by the existing departure writer is an absent target,
 * not a bridge-wide fault. The original retired lifetime remains resident. */
static int pair_member_departed(const PairSelectionMember* member)
{
 const InventoryRegistryEntry* entry;const PickupMemberContext* p;
 if(!member||!pair_identity()||!(p=member->pickup)||p->registered.index>=IMR_CAPACITY||
    p->runtime.extra.phase!=EXTRA_EMPTY||p->runtime.extra.active||p->runtime.extra.handle||
    !imr_handle_equal(p->registered,p->operation.handle))return 0;
 entry=&cand_registry()->entries[p->registered.index];
 return !entry->used&&entry->serial==p->registered.serial&&entry->state==&p->runtime.extra&&
    entry->registration==p->runtime.extra.registration&&entry->selector==p->selector;
}

#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
/* EIF-SAMPLES-025: the registered private temporary selector, whether or not a draw is currently bound. A queued request outlives its call and is retired by
 * pair_tmp_deferred_tick; a straggling native observation after retirement is just as ordinary as one during the call (stock guards its tables, LABEL is never forwarded). */
static int pair_tmp_private_selector(uint32_t sel)
{
    const EifTmpAdapter* ta=pair_tmp_adapter;
    if(!ta||sel<IMR_FIRST_EXTRA_SELECTOR||sel==UINT32_MAX||!InterlockedCompareExchange(&pair_tmp_startup_published,0,0))return 0;
    if(ta->bound&&ta->cfg.valid)return sel==ta->cfg.sample_selector;
    return eif_tmp_find(&pair_tmp_registry,sel)!=NULL;
}
#endif
static unsigned pair_bridge_prepare(unsigned kind,ExtraRegisterFrame* frame,unsigned* missing_entry_only)
{
 ExtraBridgeRuntime runtime;PairOutCapture capture={0};ExtraSelectionEntry entry_before={0};
 InventorySlotHandle requested_handle={0};
 PairNativeApplyScope* scope=pair_native_apply_scope;ExtraRegisterFrame saved={0};unsigned result,chosen=IMR_CAPACITY;uint32_t native_selector=0;R515_DECL(frame)
 if(missing_entry_only)*missing_entry_only=0;
 if(XRQ_AT(XRQ_S_PREP_ARGUMENTS,!frame||kind>=XR_BRIDGE_COUNT))return XR_REFUSE;
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
 {const EifTmpAdapter* ta0=pair_tmp_adapter;   /* receipt only: the registered private selector reached this bridge kind at all (before any identity or role decision) */
  const uint32_t sel0=(uint32_t)frame->gpr[kind==XR_OUT?XR_RDX:kind==XR_PENDING?XR_RCX:kind==XR_APPLY_CURRENT?XR_R15:XR_RBP];
  if(ta0&&ta0->hook.current_record&&pair_tmp_private_selector(sel0))++pair_tmp_bt[kind].entered;}
#endif
 if(XRQ_AT(XRQ_S_PAIR_IDENTITY,!PAIR_IDENTITY_AT(2))){
  if(kind==XR_ACTION||kind==XR_CURRENT)return R515_RET(kind,frame,XR_NATIVE);
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
  {   /* EIF-SAMPLES-022: another thread observing the registered private temporary selector is not the owner lane, so it cannot be judged there: ordinary refusal to the
     * stock target, no global stop. Stopped/retired/blocked/epoch loss keep the old result (pair_owner() is true there, so this clause does not apply). */
   const EifTmpAdapter* ta=pair_tmp_adapter;
   const uint32_t sel=(uint32_t)frame->gpr[kind==XR_OUT?XR_RDX:kind==XR_PENDING?XR_RCX:kind==XR_APPLY_CURRENT?XR_R15:XR_RBP];
   if(ta&&pair_tmp_private_selector(sel)&&InterlockedCompareExchange(&pair_selection.ready,0,0)&&
      pair_selection.thread!=GetCurrentThreadId()){
    if(kind!=XR_LABEL)return R515_RET(kind,frame,XR_NATIVE);   /* guarded table: stock handles it */
    if(missing_entry_only)*missing_entry_only=1;return R515_RET(kind,frame,XR_REFUSE);}   /* LABEL: unguarded table, never forwarded */
  }
#endif
  return (uint32_t)frame->gpr[kind==XR_OUT?XR_RDX:kind==XR_PENDING?XR_RCX:kind==XR_APPLY_CURRENT?XR_R15:XR_RBP]>=9?XR_REFUSE:XR_NATIVE;
 }
 /* The actual native role chooses its occupant. ACTION/CURRENT read the
  * shared native row even when no extra is present; no sibling supplies it. */
 switch(kind){
 case XR_OUT:native_selector=(uint32_t)frame->gpr[XR_RDX];break;
 case XR_PENDING:native_selector=(uint32_t)frame->gpr[XR_RCX];break;
 case XR_APPLY_CURRENT:native_selector=(uint32_t)frame->gpr[XR_R15];break;
 case XR_ACTION:case XR_CURRENT:{
  uint64_t row=frame->gpr[XR_R8],offset=kind==XR_ACTION?frame->gpr[XR_RDX]:0;
  if(offset>UINT64_MAX/8||row>UINT64_MAX-offset*8||
     row+offset*8!=cand_registry()->owner.binding.row||
     !cand_read_selector(NULL,row+offset*8,&native_selector))return XR_REFUSE;
  break;}
 default:native_selector=(uint32_t)frame->gpr[XR_RBP];break;
 }
 if(native_selector<IMR_FIRST_EXTRA_SELECTOR)return XR_NATIVE;
 for(unsigned i=0;i<eif_pair_actor.count;++i)if(native_selector==eif_pair_actor.selectors[i]){chosen=i;break;}
 if(chosen==IMR_CAPACITY){
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
  /* EIF-SAMPLES-022: the registered private temporary selector (the adapter's, bound) is the one unregistered extra selector with an owner here. IN/LABEL/PENDING route
   * the exact admitted step. Every other observation of it is ORDINARY and records no guard and never sets cand.bridge_failed (that stop is for shared-integrity faults):
   *  - OUT, ACTION, DESIRED, CURRENT, APPLY_CURRENT, APPLY_REQUESTED (no Samples operand or continuation is specified for them) and IN/PENDING when not an admitted step:
   *    XR_NATIVE. Every one of those pins guards its table with CMP reg,5 / JA before indexing, so the stock code handles selector 11 itself, exactly as it does without
   *    EIF, and the call continues through the loader-managed original (other mods' links included).
   *  - LABEL when not the exact admitted event: XR_REFUSE to 9AAF68. Its entry has no range guard (it indexes the event table by the selector), so it must never be
   *    forwarded with selector 11. Ordinary, no stop.
   * Any other unregistered selector refuses as before and still stops. Registered utilities (9/10) never reach this branch. */
  {const EifTmpAdapter* ta=pair_tmp_adapter;
   if(ta&&pair_tmp_private_selector(native_selector)){
    unsigned ordinary=1,r=XR_NATIVE;
#if defined(EIF_TEST_TEMP_CURRENT_RETURN) && defined(EIF_W033_PUBLISH_HELD)
    if((kind==XR_CURRENT||kind==XR_ACTION)&&pair_selection.record){
     static unsigned logged[2];
     const unsigned action=kind==XR_ACTION;
     const uint64_t record=frame->gpr[action?XR_RDI:XR_R15];
     /* XR_ACTION already proved R8 + RDX*8 is the registered row when it read native_selector. */
     const uintptr_t row=(uintptr_t)cand_registry()->owner.binding.row;
     if(record==pair_selection.record){
      const uint32_t member=pair_tmp_held_member(native_selector,row);
      if(member){
       frame->gpr[XR_RBX]=member;
       if(!action)frame->gpr[XR_R13]=0;  /* Native CURRENT clears R13D; ACTION leaves it alone. */
       if(logged[action]<2u){
        ++logged[action];
        cand_log("TMP-RETURN %s selector=%u outgoing=%u",action?"stow":"current",native_selector,member);
       }
       return R515_RET(kind,frame,XR_EXTRA);
      }
     }
    }
#endif
    if(ta->deferred.open&&kind<16u)++((EifTmpAdapter*)ta)->deferred.seen[kind];   /* a queued request's later native observations, counted for the one log line it ends with */
    if(kind==XR_IN||kind==XR_LABEL||kind==XR_PENDING||kind==XR_DESIRED){
     r=pair_bridge_temporary(kind,frame,native_selector,&ordinary);
     if(r==XR_REFUSE&&ordinary&&kind!=XR_LABEL)r=XR_NATIVE;
     if(kind<XR_BRIDGE_COUNT){++pair_tmp_bt[kind].calls;pair_tmp_bt[kind].result=r;pair_tmp_bt[kind].ordinary=ordinary;}   /* receipt only */
    }
#ifdef EIF_W033_PUBLISH_HELD
    if(kind==XR_APPLY_REQUESTED){r=pair_bridge_temporary_publish(frame,native_selector);++pair_tmp_bt[kind].calls;pair_tmp_bt[kind].result=r;pair_tmp_bt[kind].ordinary=1;}
#endif
    if(kind==XR_LABEL&&r==XR_REFUSE&&ordinary&&missing_entry_only)*missing_entry_only=1;
    return R515_RET(kind,frame,r);
   }}
#endif
  return XR_REFUSE;
 }
#ifdef EIF_EMPTY_OUTGOING_RETURN
 if((kind==XR_CURRENT||kind==XR_APPLY_CURRENT)&&pair_empty_outgoing_bridge(kind,frame,native_selector))
  return R515_RET(kind,frame,XR_NATIVE);
#endif
 PairSelectionMember* member=&pair_selection.members[chosen];
 runtime=(ExtraBridgeRuntime){&member->pickup->runtime.extra,&member->pickup->entry,member,
  kind==XR_OUT?pair_bridge_capture_outgoing:pair_bridge_capture,cand_nsc_thread,cand_script_context,cand_read_selector,cand_continuation_context,
  (uintptr_t)eif_pair_actor.controls[chosen].label,XR_ENABLED|XR_NATIVE_ROLES};
 if(pair_member_departed(member)||
#ifdef EIF_EMPTY_SLOT_RETURN
    (kind==XR_DESIRED&&err_released(chosen,frame))||
#endif
    (!pair_selection.members[chosen].presentation.bound_once&&
     runtime.state->phase==EXTRA_EMPTY&&!runtime.state->registration)){
  if(missing_entry_only)*missing_entry_only=1; /* absence: refuse this operand, retain other slots */
  return XR_REFUSE;
 }
 if(kind==XR_DESIRED){
  if(!pair_member_current(&pair_selection.members[chosen]))return XR_REFUSE;
  requested_handle=pair_selection.members[chosen].pickup->registered;
 }
 if(kind==XR_OUT&&pair_out_local(scope,frame,chosen)){
  ExtraSelectionEntry* e=runtime.entry;
  if(!e->active&&!e->interrupted){
   saved=*frame;entry_before=*e;capture.member=&pair_selection.members[chosen];
   runtime.user=&capture;runtime.capture=pair_out_capture;
  }
 }
 saved=*frame;
 XRQ_MEMBER(chosen,runtime.state->registration);
 result=extra_runtime_query(&runtime,kind,frame);
 if(result==XR_NATIVE)result=XR_REFUSE; /* extra selection changed during the fresh capture */
 if(result==XR_REFUSE&&capture.member&&missing_entry_only&&!memcmp(&saved,frame,sizeof saved)&&
    pair_out_missing_only(scope,frame,chosen,&capture,&entry_before))*missing_entry_only=1;
 if(result==XR_EXTRA&&XRQ_AT(XRQ_S_FINAL_IDENTITY,!PAIR_IDENTITY_AT(29)||!pair_session_current()||
    !pair_member_current(&pair_selection.members[chosen])||
    (kind==XR_DESIRED&&!imr_handle_equal(requested_handle,pair_selection.members[chosen].pickup->registered)))){*frame=saved;result=XR_REFUSE;}
 return R515_RET(kind,frame,result);
}

static CurrentPresenterReaders* pair_hud_readers(uint32_t mode)
{
    if(!InterlockedCompareExchange(&pair_selection.ready,0,0))return NULL;
    if(pair_owner()){
        PairSelectionMember* member=pair_selector(mode);
        return member?PAIR_READERS(member):NULL;
    }
#ifdef EIF_SPLIT_RESIDENT_OWNER
    for(unsigned i=0;i<pair_resident_count;++i)
        if(pair_resident_selectors[i]==mode)return &pair_resident_readers[i];
    return NULL;
#else
    /* Foreign native HUD readers use immutable configuration and atomics only.
     * Retirement closes this member's counted reader/publication, not a sibling.
     * Never call owner-local PFC/registry readers from this thread. */
    CurrentPresenterReaders* found=NULL;
    for(unsigned i=0;i<eif_pair_actor.count;++i)if(eif_pair_actor.selectors[i]==mode){
        if(found)return NULL;found=PAIR_READERS(&pair_selection.members[i]);
    }
    return found;
#endif
}

static int pair_hud_current(void)
{
    /* Foreign callers keep the native input. The owning read rechecks its
     * session even after the native lookup callback returns. */
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(eif_resident_owner_unavailable)return 0;
#endif
    return pair_owner()&&!pair_selection.pending&&pair_session_current()&&!pair_selection.pending;
}

/* R438 read-only current-HUD lease. OWNER thread, after mp_publish succeeded in pair_publish (which already required no pending, a current owner session and fresh capture): grant. The grant keeps its
 * generation across republishes (only 0 -> new generation), so ordinary 100 ms renewals do not invalidate an in-flight HUD call; a revoke followed by a later grant is a different generation. */
static void pair_hud_lease_grant(void)
{
    if(UPR_LG3(!pair_owner()||pair_selection.pending||InterlockedCompareExchange(&pair_selection.blocked,0,0)))return;
    if(!UPR_LGK(InterlockedCompareExchange64(&pair_selection.hud_lease,0,0))&&pair_selection.hud_lease_next!=UINT64_MAX)
        (void)InterlockedCompareExchange64(&pair_selection.hud_lease,(LONG64)UPR_LGG(++pair_selection.hud_lease_next),0);
    if(UPR_LGR(InterlockedCompareExchange(&pair_selection.blocked,0,0)))pair_hud_lease_revoke();   /* a guard raced the grant */
}

/* R438 current-HUD admission. Owner thread: exactly the previous full check (pair_hud_current), lease value 0. Any other native thread: ATOMICS ONLY (lease, ready, blocked): no owner/PFC/registry read, no SDK call,
 * no pending read. The member publication itself is still consumed through the counted reader + mp_consume (identity, owner, mode, age, revision) by the caller. *lease receives the generation to re-check. */
static int pair_hud_admit(uint64_t* lease)
{
    uint64_t granted;
    *lease=0;
    if(UPR_LBR(pair_owner()))return UPR_LAR(pair_hud_current());
    granted=UPR_LGS((uint64_t)InterlockedCompareExchange64(&pair_selection.hud_lease,0,0));
    if(!granted||!InterlockedCompareExchange(&pair_selection.ready,0,0)||InterlockedCompareExchange(&pair_selection.blocked,0,0))return UPR_LAR(0);
    *lease=granted;return UPR_LAR(1);
}

/* After the native original: the same lease generation must still be granted (a revoke, even followed by a new grant, rejects). Owner-thread admissions (lease 0) repeat the full owner check. */
static int pair_hud_confirm(uint64_t lease)
{
    if(!lease)return UPR_LCO(pair_hud_current());
    return UPR_LCR(UPR_LCS((uint64_t)InterlockedCompareExchange64(&pair_selection.hud_lease,0,0))==lease&&InterlockedCompareExchange(&pair_selection.ready,0,0)&&!InterlockedCompareExchange(&pair_selection.blocked,0,0));
}

static void pair_publish(PairSelectionMember* member)
{
    ExtraPlatformCapture before={0},after={0};
    PresentationMemberQuery query={0};
    PnaResult native={0};
    MemberPresentation* presentation;
    InventorySlotHandle handle;
    PrpSample sample;
    unsigned selector=member->pickup->selector;
    uint64_t started=CAND_NOW(),finished;
    UPR_PROD_DECL
    UPR_LGRESET()
    if(member->last_refresh&&started-member->last_refresh<CAND_PRESENTATION_REFRESH_MS)return;
    member->last_refresh=started;
    presentation=pair_hud_bind_current(member);
    if(!presentation){pair_hud_lease_revoke();return;}
    handle=presentation->handle;
    sample=prp_sample(&presentation->publication);
    if(UPR_PG(1,!pair_capture(member,&before))){
        UPR_LGREV(pair_hud_lease_revoke());(void)mp_withdraw(presentation,pair_selection.thread);UPR_HUD_PRODUCER_ROW(UPR_HP_WITHDRAWN_BEFORE_PUBLISH,0,0);return;
    }
    if(pair_note_native_selection(member,&before)){UPR_HUD_PRODUCER_ROW(UPR_HP_WITHDRAWN_BEFORE_PUBLISH,0,0);return;}
    if(UPR_PG(2,before.inventory.active_selector!=selector)||
       UPR_PG(4,before.inventory.held!=before.evidence.member.entity)||
       UPR_PG(8,!pna_check(cand_presentation_read,NULL,cand_session.runtime.platform.game,
                  cand_session.runtime.platform.game_size,before.evidence.member.entity,
                  binding_u64(before.evidence.descriptor),&native))||
       UPR_PG(16,!pair_capture(member,&after))||UPR_PG(32,memcmp(&before.evidence,&after.evidence,sizeof before.evidence))||
       UPR_PG(64,before.inventory.active_selector!=after.inventory.active_selector)||UPR_PG(128,before.inventory.held!=after.inventory.held)||
       UPR_PG(256,!pair_session_current())||UPR_PG(512,pair_selection.pending)){
        UPR_LGREV(pair_hud_lease_revoke());(void)mp_withdraw(presentation,pair_selection.thread);UPR_HUD_PRODUCER_ROW(UPR_HP_WITHDRAWN_BEFORE_PUBLISH,0,0);return;
    }
    finished=CAND_NOW();
    if(UPR_PG(1024,finished<started)||UPR_PG(2048,finished-started>CAND_PRESENTATION_AGE_MS)||
       UPR_PG(4096,!pair_session_current())||UPR_PG(8192,pair_selection.pending)||
       !pair_member_current(member)||!imr_handle_equal(handle,member->pickup->registered)){
        UPR_LGREV(pair_hud_lease_revoke());(void)mp_withdraw(presentation,pair_selection.thread);UPR_HUD_PRODUCER_ROW(UPR_HP_WITHDRAWN_AFTER_CAPTURE,0,finished);return;
    }
    pfc_confirmed_wield(member->pickup); /* this readback confirmed selector and held entity */
    query=(PresentationMemberQuery){0};
    query.mode=query.selected=selector;query.owner=after.evidence.owner.binding.owner;
    query.held=after.inventory.held;query.thread=pair_selection.thread;query.session_ready=1;
    query.epoch=pair_selection.epoch;query.registration=presentation->registration;
    query.captured_tick=started;query.now_tick=finished;query.max_age_ticks=CAND_PRESENTATION_AGE_MS;
    if(UPR_MP(mp_publish(presentation,sample,&after.evidence,&query,1)))pair_hud_lease_grant();else UPR_LGREV(pair_hud_lease_revoke());
    UPR_HUD_PRODUCER_ROW(upr_mp?UPR_HP_PUBLISHED:UPR_HP_MP_REFUSED,1,finished);
}

#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static void ewn_input_owner_poll_refused(void);
#endif
static void pair_tick(void)
{
    volatile unsigned normal=0;
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(eif_resident_owner_unavailable)return;
#endif
    if(pair_selection.ticking||pair_selection.in_state||pair_selection.in_apply||pair_selection.capturing)return;
    if(!pair_open()){pair_fault("PAIR_CALLBACK_BINDING_REFUSED");return;}
    if(!pair_owner()){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(CAND_FOREGROUND()&&CAND_KEY(UTILITY_WHEEL_TEST_KEY))
            ewn_input_owner_poll_refused();
#endif
        return;
    }
    pair_selection.ticking=1;
    __try {
        if(!pair_identity()){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
            if(CAND_FOREGROUND()&&CAND_KEY(UTILITY_WHEEL_TEST_KEY))
                ewn_input_owner_poll_refused();
#endif
            /* EIF-SAMPLES-029: bounded - the FIRST failing mask and each CHANGE of it only (a stopped provider keeps ticking and must not repeat one line per tick). The actor-close receipt
             * was captured when eif_actor_close first ran, before anything was cleared; the bits name the exact failing term (actor domain: 4 = lifetime/binding, 3 = frames). */
            static unsigned identity_logged_mask=0xffffffffu;const unsigned mask=pair_identity_fail_mask();
            if(mask!=identity_logged_mask){identity_logged_mask=mask;
                cand_log("PAIR-IDENTITY fail_mask=0x%x (bit n-1 = operand n of pair_identity(): 1 owner 2 stopped 3 runtime retired 4 session retired 5 blocked 6 epoch 7 actor storage 8 SDK source 9 registry 10 frames/admission 11 raw actor/manager/record) hold=%u deferred=%u",mask,pair_tmp_adapter?pair_tmp_adapter->hold_open:0u,pair_tmp_adapter?pair_tmp_adapter->deferred.open:0u);
                {const EifActorStorage* as=&eif_pair_actor;
                 cand_log("ACTOR-CLOSE reason=%u detail=0x%x game_state_at_close=%u close_count=%u observation=%u stage=%u failure=%s published=%u closed=%u busy=%u admission(closed=%u lost=%u) registry_retired=%u observations=%u",
                          as->close_reason,as->close_detail,as->close_game_state,as->close_count,as->close_observation,as->close_stage,as->close_failure?as->close_failure:"-",as->published,as->closed,as->busy,
                          as->frames.admission.closed,as->frames.admission.lost,cand_registry()?(unsigned)cand_registry()->retired:0u,as->observations);}
            }
#ifdef EIF_SAMPLES_FILL_OBSERVE
            pair_fill_tick(0);
#endif
            pair_fault("PAIR_SESSION_CLOSED");normal=1;__leave;}
#ifdef EIF_TMP_OBSERVE
        pair_tmp_obs_flush();
#endif
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
        pair_tmp_trace_flush();
#endif
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
        /* Opened before any pickup: no member exists to bind, publish, draw or key. Only the
         * wheel key edge and the owner-lane confirmation (the create-on-equip route) run. */
        pair_tmp_deferred_tick();   /* EIF-SAMPLES-025: the queued dedicated-selector request is retired or aborted on the owner lane, with or without members */
#ifdef EIF_SAMPLES_FILL_OBSERVE
        pair_fill_tick(pair_identity()&&pair_session_current());
#endif
        if(pair_selection.prepickup){
            if(CAND_FOREGROUND()){
                utility_wheel_key_tick(1,CAND_KEY(UTILITY_WHEEL_TEST_KEY)!=0);
#ifdef EIF_R776_HOST
                ewn_take_confirm();
#if defined(EIF_SPLIT_PROVIDER)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
                ewd_take_request();
#endif
#endif
            }else utility_wheel_key_tick(0,0);
            normal=1;__leave;
        }
#endif
        /* Make newly completed registrations available to the ADS reader. */
        ael_owner_bind(cand_mod);
        if(!pair_identity()){normal=1;__leave;}
#if defined(EIF_EQUIPMENT_WHEEL) && !UPR_HUD_DRAW
        /* A completed stowed refill may be hovered before its first draw.
         * Open through the existing drained successor bind without publishing HUD data. */
        for(unsigned i=0;i<eif_pair_actor.count;++i){
            PairSelectionMember* member=&pair_selection.members[i];
            if(member->presentation.bound_once&&cpr_drained(PAIR_READERS(member)))
                (void)pair_hud_bind_current(member);
        }
#endif
#if UPR_HUD_DRAW
        if(pair_selection.pending){
            pair_selection.readback=1;
            pair_finish(nsc_tick_cancel_unentered_stock_draw(&pair_selection.pending->selection));
            pair_selection.readback=0;
            UPR_HUD_DEFER_ROW();
        }
#endif
        if(!pair_selection.pending&&pair_identity()){
            uint32_t selected=0;PairSelectionMember* member=NULL;
            /* One bounded scalar selects the candidate. It grants no output;
             * pair_publish still performs both full captures and final checks. */
            if(cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected)&&pair_identity())
                member=pair_selector(selected);
            if(member)pair_publish(member);else pair_native_before_effect();
        }
        if(!CAND_FOREGROUND()){
            for(unsigned i=0;i<eif_pair_actor.count;++i)pair_selection.key[i]=1;
#if !UPR_HUD_DRAW
            utility_wheel_key_tick(0,0);
#endif
            normal=1;__leave;
        }
        for(unsigned i=0;i<eif_pair_actor.count;++i){
            unsigned key=eif_pair_actor.controls[i].key;
            unsigned down=key&&CAND_KEY(key);
            unsigned pressed=down&&!pair_selection.key[i];
            pair_selection.key[i]=down;
#ifdef EIF_SPLIT_PROVIDER
            /* Dedicated keys belong to the consumer module; EIF configures key 0, so this edge never fires. */
            (void)pressed;
#elif defined(EIF_PRIVATE_CLAIM_TRIAL)
            /* Private trial: the existing dedicated slot key now asks the resident USS consumer to draw. Same key, same
             * edge detection, same pending gate; only the final call differs. */
            if(pressed&&!pair_selection.pending)pair_uss_key_press(pair_selection.members[i].pickup->selector);
#else
            if(pressed&&!pair_selection.pending)cand_equip(pair_selection.members[i].pickup->selector);
#endif
        }
#if !UPR_HUD_DRAW
        utility_wheel_key_tick(1,CAND_KEY(UTILITY_WHEEL_TEST_KEY)!=0);
#ifdef EIF_R776_HOST
        ewn_take_confirm();
#if defined(EIF_SPLIT_PROVIDER)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
        ewd_take_request();
#endif
#endif
#endif
        normal=1;
    } __finally {
        pair_selection.ticking=pair_selection.readback=0;
        if(!normal)pair_fault("PAIR_TICK_UNWIND");
    }
}
#include "late_apply_session.h"
#include "pending_snapshot_impl.h"

#include "pair_expenditure.inc"
