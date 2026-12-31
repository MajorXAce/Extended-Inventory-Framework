/* R776. The authored HOST supplies serialized execution for this exact native
 * C and its fixed cleanup. A live producer for that scope is still required.
 * Only the two scalar handoffs cross to the inventory owner. */
typedef struct EwnWorkerFrame {
    uint64_t generation;
    unsigned char* owner;
    float seconds;
    unsigned input, axis;
} EwnWorkerFrame;
_Static_assert(sizeof(EwnWorkerFrame)<=0xc0,"R762 wrapper token");
#include "equipment_mode.inc"

static int ewn_samples_empty(void);
/* HUD updates run on changing worker threads, so nothing below asks which thread
 * it is on. ewn_wheel_lane keeps the HUD update and the Esc dismissal apart;
 * ewn_hud_actor names the character whose update may dismiss the wheel. */
static SRWLOCK ewn_wheel_lane=SRWLOCK_INIT;
static volatile LONG ewn_hud_actor;
static volatile LONG64 ewn_dismiss_request;   /* activation to close, or 0 */

/* Whether Samples is empty can only be read on the input thread (pair_identity).
 * That thread publishes the answer for its owner and wheel generation; anything
 * else reads as not empty. ewn_take_confirm still reads directly before a draw. */
static SRWLOCK ewn_samples_lock=SRWLOCK_INIT;
static struct{uint64_t epoch,generation;int empty;}ewn_samples_seen;

static void ewn_samples_publish(void)
{
    const uint64_t generation=(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0);
    const int empty=ewn_samples_empty();
    AcquireSRWLockExclusive(&ewn_samples_lock);
    ewn_samples_seen.epoch=pair_selection.epoch;
    ewn_samples_seen.generation=generation;
    ewn_samples_seen.empty=empty;
    ReleaseSRWLockExclusive(&ewn_samples_lock);
}

static int ewn_samples_known_empty(void)
{
    const uint64_t generation=(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0);
    AcquireSRWLockShared(&ewn_samples_lock);
    const int empty=generation&&ewn_samples_seen.generation==generation&&
                    ewn_samples_seen.epoch==pair_selection.epoch&&ewn_samples_seen.empty;
    ReleaseSRWLockShared(&ewn_samples_lock);
    return empty;
}

typedef struct EwnConfirm {
    EwnOwner owner;
    EquipmentWheelEntry entry;
    uint64_t generation, activation;
    unsigned sector;
    uint64_t registration;   /* provider-resolved at row preparation; 0 for a carried entry */
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
    unsigned direct,current_member,stock_throwable;
    uint64_t member_serial;
#endif
} EwnConfirm;

enum {EWN_EMPTY,EWN_WRITING,EWN_READY,EWN_TAKING,EWN_REVOKED};
static struct {volatile LONG state;EwnConfirm value;} ewn_confirmation;
static uint64_t ewn_generation,ewn_next_activation;
static EwnOwner ewn_active_owner;
static EwnEventDiag* ewn_diag_cur;   /* R788: non-NULL only during the first taken offer's pass */

typedef struct EwnEnd {
    uint64_t activation;
    unsigned calls, sector;
    const EquipmentWheelSibling* sibling;
    uint64_t generation;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    uint64_t member_serial;
#endif
} EwnEnd;
static __declspec(thread) EwnEnd* ewn_end_scope;
static __declspec(thread) uint64_t ewn_select_activation;

/* The configured selectors and pair epoch are published once under ready.
 * The counted binding supplies the current member, including a stowed one. */
static uint32_t ewn_hover_selector(const EquipmentWheelSibling* sibling,uint32_t sector)
{
    if(sector>=sibling->definition.presentation.count||sector>=EWN_DRAW_POSITIONS||
       !sibling->child[0x1cc8+sector])return 0;
    return sibling->definition.entries[sector].selector;
}

#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
/* Stock selector 4 equips the configured throwable. The generic picture and
 * stock HUD text "Throwable Weapon" cover a type with no picture of its own. */
enum { EWN_STOCK_THROWABLE_SELECTOR=4 };
#define EWN_STOCK_THROWABLE_LABEL 0xc2bdb55fu   /* stock THROWABLE, upper case */
#define EWN_GENERIC_DROP_PICTURE UINT64_C(0x94726d034bd1eb38)
#define EWN_SAMPLES_DROP_PICTURE UINT64_C(0x5dbe56a3ed32bf70)
#endif

/* A prepared create-on-equip row and the configured throwable have no carried
 * presenter, so their names come from the offered row. */
static uint32_t ewn_temporary_hover_label(const EquipmentWheelSibling* sibling,uint32_t sector)
{
    const uint32_t selector=ewn_hover_selector(sibling,sector);
    if(!selector)return 0;
    const unsigned role=ewn_position_role(sector);
    if(role==EWN_ROLE_SAMPLES&&sibling->definition.registration[sector])
        return sibling->definition.entries[sector].label;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(role==EWN_ROLE_THROWABLE&&selector==EWN_STOCK_THROWABLE_SELECTOR)
        return sibling->definition.entries[sector].label;
#endif
    return 0;
}

static CurrentPresenterReaders* ewn_hover_enter(uint32_t selector,CurrentPresenterRead* read)
{
    const EwnOwner offer=ewn_active_owner;
    if(!selector||!offer.epoch||!offer.incarnation||
       !InterlockedCompareExchange(&pair_selection.ready,0,0)||
       offer.epoch!=pair_selection.epoch||InterlockedCompareExchange(&pair_selection.blocked,0,0))
        return NULL;
    for(unsigned i=0;i<IMR_CAPACITY;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        if(member->presentation.selector!=selector)continue;
        CurrentPresenterReaders* readers=PAIR_READERS(member);
        if(!cpr_enter(readers,read))return NULL;
        const MemberPresentation* bank=read->lifecycle;
        if(bank&&bank->selector==selector&&bank->epoch==offer.epoch&&
           bank->handle.session==offer.epoch&&bank->handle.incarnation==offer.incarnation&&
           bank->registered_entity&&bank->registered_entity!=UINT32_MAX&&
           !atomic_load(&bank->blocked)&&!atomic_load(&bank->retired)&&
           !atomic_load(&bank->session->shutdown)&&cpr_current(readers,read))
            return readers;
        cpr_leave(readers,read);
        return NULL;
    }
    return NULL;
}

static void ewn_clear_hover(EquipmentWheelSibling* sibling);

/* A claim that wins READY -> TAKING owns only a scalar result. UI retirement
 * may revoke READY and interrupt WRITING, but never touches the claimed bytes. */
static void ewn_revoke_confirm(void)
{
    LONG state=InterlockedCompareExchange(&ewn_confirmation.state,0,0);
    while(state==EWN_READY||state==EWN_WRITING){
        LONG revoked=state==EWN_READY?EWN_EMPTY:EWN_REVOKED;
        LONG previous=InterlockedCompareExchange(&ewn_confirmation.state,revoked,state);
        if(previous==state)return;
        state=previous;
    }
}

static void ewn_worker_withdraw(void){ewn_key(EWN_KEY_LOST);}

static int ewn_worker_owner_current(EwnOwner owner)
{
    return owner.epoch&&owner.presentation&&
        owner.presentation==(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0)&&
        InterlockedCompareExchange(&pair_selection.ready,0,0)&&
        owner.epoch==pair_selection.epoch&&!InterlockedCompareExchange(&pair_selection.blocked,0,0);
}

static void ewn_publish_confirm(const EwnConfirm* result)
{
    LONG state;
    if(InterlockedCompareExchange(&ewn_confirmation.state,EWN_WRITING,EWN_EMPTY)!=EWN_EMPTY)return;
    if(!ewn_worker_owner_current(result->owner)||
       InterlockedCompareExchange(&ewn_key_state,0,0)==EWN_KEY_LOST){
        InterlockedExchange(&ewn_confirmation.state,EWN_EMPTY);
        return;
    }
    ewn_confirmation.value=*result;
    state=InterlockedCompareExchange(&ewn_confirmation.state,EWN_READY,EWN_WRITING);
    if(state==EWN_REVOKED)InterlockedExchange(&ewn_confirmation.state,EWN_EMPTY);
}

/* Private receipt and optional synthetic effect for the four-wedge confirmation. The receipt counts
 * what the owner-lane gate decided; it never touches native state. A synthetic effect, when installed
 * by the private test, replaces the native draw for that action so reached confirmations can be
 * observed without a game. The effect is never installed in a default build. */
#ifdef EWN_FOUR_WEDGE
static struct {
    unsigned reached[EWN_DRAW_POSITIONS];
    unsigned refused_empty,refused_stale,refused_wrong,refused_throwable;
    unsigned last_position,last_action;uint32_t last_selector;
} ewn_confirm_receipt;
static int (*ewn_confirm_effect)(unsigned action,unsigned position,uint32_t selector,uint64_t registration);
#endif

#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static uint64_t ewn_configured_throwable(void)
{
    if(!pair_identity())return 0;
    const InventoryMembershipRegistry* registry=cand_registry();
    const BoundSnapshot* retained=&registry->owner;
    BoundSnapshot current={0};
    if(!bound_snapshot_capture(pair_tmp_read,NULL,registry->session,retained->instance.registry,
                               retained->binding.manager,retained->binding.owner,&current)||
       !snapshot_binding_equal(&retained->binding,&current.binding)||
       !entity_instance_same_lifetime(&retained->instance,&current.instance))return 0;
    return binding_u64(current.row+0x28);
}

static void ewn_draw_throwable(void)
{
    void* record=(void*)pair_selection.record;
    uint32_t owner=0;
    if(!record||pair_selection.pending||pair_selection.in_state||pair_selection.in_apply||
       pair_selection.capturing||InterlockedCompareExchange(&cand.snapshot_pending,0,0)||
       InterlockedCompareExchange(&cand.bridge_failed,0,0)||!pair_session_current()||
       !cand_native_pin(cand_session.runtime.platform.game+0xa93e90,extra_state_pin,sizeof extra_state_pin)||
       !ewn_read(&owner,(uintptr_t)record+SW_REC_OWNER,sizeof owner)||!owner||owner!=cand_registry()->owner.binding.owner||
       !ewn_configured_throwable())return;
    /* The native state request resolves the current configured key in its
     * selector-4 arm. No picture token or spawned grenade enters this call. */
    pair_enter_equip(record,EWN_STOCK_THROWABLE_SELECTOR);
}
#endif

static void ewn_take_confirm(void)
{
    EwnConfirm result;
    PairSelectionMember* member;
    unsigned action;
    if(!pair_owner()||
       InterlockedCompareExchange(&ewn_confirmation.state,EWN_TAKING,EWN_READY)!=EWN_READY)return;
    result=ewn_confirmation.value;
    InterlockedExchange(&ewn_confirmation.state,EWN_EMPTY);
    if(!pair_identity()||result.owner.epoch!=pair_selection.epoch||
       result.owner.incarnation!=cand_registry()->incarnation||
       result.generation!=(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0)||
       !result.activation){
#ifdef EWN_FOUR_WEDGE
        ++ewn_confirm_receipt.refused_stale;
#endif
        return;
    }
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(result.stock_throwable){
        ewn_draw_throwable();
        return;
    }
#endif
    if(result.direct&&result.registration){
        if(ewn_samples_empty())return;
#if !UPR_HUD_DRAW
        const EifEquipConfirm confirm={result.entry.selector,result.registration,result.owner.incarnation};
        (void)pair_wheel_draw_temporary(confirm,result.entry.resource);
#endif
        return;
    }
    if(result.direct){
        if(!result.entry.selector)return;
        member=pair_selector(result.entry.selector);
        if(member&&member->pickup&&(result.current_member||member->pickup->runtime.platform.resource==result.entry.resource)&&
           (!result.member_serial||pair_hud_presentation(member)->handle.serial==result.member_serial)){
            static unsigned draw_logs;
            const unsigned drawn=(unsigned)pair_wheel_draw(result.entry.selector);
            if(draw_logs<8){
                ++draw_logs;
                cand_log("EQUIPWHEEL MODE3 DRAW generation=%llu activation=%llu selector=%u result=%u",
                         (unsigned long long)result.generation,(unsigned long long)result.activation,
                         (unsigned)result.entry.selector,drawn);
            }
        }
        return;
    }
#endif
    if(result.sector>=EWN_DRAW_POSITIONS){
#ifdef EWN_FOUR_WEDGE
        ++ewn_confirm_receipt.refused_wrong;
#endif
        return;
    }
    /* Position first: Throwable is identified here and never reaches a draw. An empty entry is refused. */
    if(ewn_position_role(result.sector)==EWN_ROLE_THROWABLE){
#ifdef EWN_FOUR_WEDGE
        ++ewn_confirm_receipt.refused_throwable;
#endif
        return;
    }
    if(!result.entry.selector){
#ifdef EWN_FOUR_WEDGE
        ++ewn_confirm_receipt.refused_empty;
#endif
        return;
    }
    member=pair_selector(result.entry.selector);
    action=ewn_position_action(result.sector,result.entry.selector,member!=NULL,result.registration);
    /* A carried action also needs the offered resource to equal the member's, as before. */
    if(action==EWN_ACT_UTILITY&&member->pickup->runtime.platform.resource!=result.entry.resource)action=EWN_ACT_NONE;
    if(action==EWN_ACT_NONE){
#ifdef EWN_FOUR_WEDGE
        ++ewn_confirm_receipt.refused_wrong;
#endif
        return;
    }
#ifdef EWN_FOUR_WEDGE
    ++ewn_confirm_receipt.reached[result.sector];
    ewn_confirm_receipt.last_position=result.sector;
    ewn_confirm_receipt.last_action=action;
    ewn_confirm_receipt.last_selector=result.entry.selector;
    if(ewn_confirm_effect){
        (void)ewn_confirm_effect(action,result.sector,result.entry.selector,result.registration);
        return;
    }
#endif
    if(action==EWN_ACT_UTILITY){
        /* Carried registered member: unchanged admission and draw. */
        (void)pair_wheel_draw(result.entry.selector);
    }
#if !UPR_HUD_DRAW
    else{   /* EWN_ACT_SAMPLES: EIF-TMP registered create-on-equip entry, no member, a distinct action */
        const EifEquipConfirm confirm={result.entry.selector,result.registration,result.owner.incarnation};
        (void)pair_wheel_draw_temporary(confirm,result.entry.resource);
    }
#endif
}

static void ewn_worker_cancel(EquipmentWheelSibling* sibling)
{
    const uint64_t activation=sibling->activation;
    ewn_mode_withdraw(ewn_generation,activation);
    sibling->activation=0;
    if(equipment_wheel_is_open(sibling)){
        sibling->ops->end(sibling->child,1);
        r829_worker(R829_CANCEL_END,activation,ewn_generation,(uintptr_t)sibling->owner,
                    (uintptr_t)sibling->child,0,1);
    }
    if(activation&&activation==r829_activation)r829_terminal();
}

#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
static EquipmentWheelSibling* ewn_custom_child(uintptr_t address);
static int ewn_custom_can_confirm(const EquipmentWheelSibling* sibling);
#endif
static void ewd_action(const unsigned char* wheel,uint32_t ordinal);
static unsigned ewn_worker_action(const EwnState* st)
{
    EquipmentWheelSibling* sibling=&ewn_storage;
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
    if(st->rcx!=(uintptr_t)sibling->child)sibling=ewn_custom_child(st->rcx);
#endif
    if(!sibling||st->rcx!=(uintptr_t)sibling->child){
        InterlockedIncrement(&ewn_action_stock);
#if defined(EIF_SPLIT_PROVIDER)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
        ewd_action((const unsigned char*)st->rcx,(uint32_t)st->rdx);   /* stock ignores the utility ordinals */
#endif
        return 0;
    }
    InterlockedIncrement(&ewn_action_w);
    /* A private-child result cannot fall through to a stock mode-2 action,
     * including a late callback following release. */
    if(ewn_end_scope&&ewn_end_scope->sibling==sibling&&ewn_end_scope->generation==ewn_generation&&
       sibling->enrolled&&sibling->activation==ewn_end_scope->activation&&
       !equipment_wheel_is_open(sibling)){
        ++ewn_end_scope->calls;
        const unsigned sector=(unsigned)st->rdx;
        ewn_end_scope->sector=sector;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(sibling->definition.direct_mode3&&sibling->definition.presentation.count==4&&
           sector<EWN_DRAW_POSITIONS&&!sibling->definition.registration[sector]){
            /* Capture the current carried occupant at the native ACTION
             * callback. A later owner-lane draw must match that serial. */
            CurrentPresenterRead read={0};
            CurrentPresenterReaders* readers=ewn_hover_enter(sibling->definition.entries[sector].selector,&read);
            if(readers){
                ewn_end_scope->member_serial=read.lifecycle->handle.serial;
                cpr_leave(readers,&read);
            }
        }
#endif
    }
    return 1;
}

static void ewn_worker_confirm(EquipmentWheelSibling* sibling)
{
    EwnEnd scope={sibling->activation,0,0,sibling,ewn_generation};
    const EquipmentWheelDefinition definition=sibling->definition;
    unsigned char eligible[EWN_DRAW_POSITIONS];
    memcpy(eligible,sibling->child+0x1cc8,sizeof eligible);
    EwnConfirm result={ewn_active_owner,{0},ewn_generation,scope.activation,0,0};
    volatile unsigned completed=0;
    if(!scope.activation||ewn_end_scope||!equipment_wheel_is_open(sibling))return;
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
    if(sibling!=&ewn_storage){
        if(!ewn_custom_can_confirm(sibling))return;
        result.direct=1;
    }
#endif
    ewn_mode_withdraw(result.generation,scope.activation);
    ewn_end_scope=&scope;
    __try{
        sibling->ops->end(sibling->child,0);
        completed=sibling->enrolled&&result.generation==ewn_generation&&
            sibling->activation==scope.activation&&!equipment_wheel_is_open(sibling);
    }__finally{
        ewn_end_scope=NULL;
        if(result.generation==ewn_generation&&sibling->activation==scope.activation)
            sibling->activation=0;
    }
    r829_worker(R829_CONFIRM_END,scope.activation,result.generation,(uintptr_t)sibling->owner,
                (uintptr_t)sibling->child,0,completed ? scope.calls : UINT32_MAX);
    if(scope.activation==r829_activation)r829_terminal();
    if(completed&&scope.calls==1&&scope.sector<definition.presentation.count&&scope.sector<EWN_DRAW_POSITIONS){
        result.sector=scope.sector;
        result.entry=definition.entries[scope.sector];
        result.registration=definition.registration[scope.sector];
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        result.member_serial=definition.member_serial[scope.sector];
        if(result.direct&&definition.direct_mode3&&definition.presentation.count==4&&!result.registration){
            result.stock_throwable=scope.sector==1&&result.entry.selector==EWN_STOCK_THROWABLE_SELECTOR;
            result.current_member=!result.stock_throwable;
            result.member_serial=scope.member_serial;
            if(result.current_member&&!result.member_serial)result.entry.selector=0;
        }
#endif
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(eligible[scope.sector]&&result.entry.selector)ewn_publish_confirm(&result);
#else
        if(result.entry.selector)ewn_publish_confirm(&result);
#endif
    }
    InterlockedIncrement(&ewn_confirm_native);
}

#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
static void ewn_custom_release(void* owner,int takeover);
#endif
static void ewn_worker_enter(unsigned kind,const EwnState* st,EwnWorkerFrame* frame)
{
    EquipmentWheelSibling* sibling=&ewn_storage;
    uint64_t owner=EWN_CALLEE(st)->r14;
    *frame=(EwnWorkerFrame){0};
    if(!sibling->enrolled||(uintptr_t)sibling->owner!=owner)return;
    if(kind==EWN_UPDATE&&st->rcx!=owner+0x9c38)return;
    if(kind==EWN_UPDATE)InterlockedExchange(&ewn_hud_actor,(LONG)(uint32_t)st->r9);
    if(kind==EWN_RELEASE){
        if(st->rcx!=owner+0x17620)return;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        ewn_custom_release(sibling->owner,0);
#endif
        r829_worker(R829_RELEASE,sibling->activation,ewn_generation,owner,
                    (uintptr_t)sibling->child,0,0);
        if(sibling->activation&&sibling->activation==r829_activation)r829_terminal();
        InterlockedExchange64(&ewn_offer_generation,0);
        ewn_mode_withdraw(ewn_generation,0);
        ewn_revoke_confirm();
    }else if(kind==EWN_WINS){
        ewn_mode_withdraw(ewn_generation,0);
        ewn_revoke_confirm();
    }
    frame->generation=ewn_generation;
    frame->owner=sibling->owner;
    memcpy(&frame->seconds,st->xmm[1],sizeof frame->seconds);
    frame->input=(unsigned)st->r8;frame->axis=(unsigned)st->r9;
}

/* The stock Drop Item producer passes the shared Equipment drop_icon and
 * its paired native style to 1450230. Bind that pair to this private row.
 * The shared type-record borrow ends with the scalar read. */
/* Resolve the binder payload before choosing which path owns row writes. */
static int ewn_resolve_row_icon(uint64_t resource,uint64_t* icon,EwnRowCapture* capture)
{
    const unsigned char* equipment;
    *icon=0;
    capture->lookup_attempted=1;
    equipment=ewn_equipment_type(resource);
    capture->lookup_found=equipment!=NULL;
    if(!equipment)return 0;
    capture->icon_read=ewn_read(icon,(uintptr_t)(equipment+0x98),8)!=0;
    capture->icon=*icon;
    return capture->icon_read&&*icon!=0;
}

static int ewn_bind_configured_row(unsigned char* row,uint64_t resource,EwnRowCapture* capture)
{
    uint64_t icon=0,value=0;
    if(!ewn_resolve_row_icon(resource,&icon,capture))return 0;
    ewn_bind_item_row(row,UINT64_C(0x358512d85e35b47d),icon,0);
    capture->setter_ran=1;capture->setter_style=UINT64_C(0x358512d85e35b47d);capture->setter_icon=icon;capture->setter_flag=0;
    capture->readback_read=ewn_read(&value,(uintptr_t)(row+0x150),8)!=0;
    capture->readback=value;
    if(!capture->readback_read||value!=icon)return 0;
    capture->material_evaluated=1;
    capture->material_found=ewn_widget_material(row)!=0;
    return capture->material_found;
}
static int ewn_prepare_rows(EquipmentWheelSibling* sibling,EquipmentWheelDefinition* offer)
{
    unsigned char* child=sibling->child;
    uint32_t mode=0,count=0;
    unsigned enabled=0;
    EwnEventDiag* trace=ewn_diag_cur;
    {
        const int read_ok=ewn_read(&mode,(uintptr_t)(child+0x1ce0),4)&&ewn_read(&count,(uintptr_t)(child+0x1cd4),4);
        if(trace){trace->mode_count_read=read_ok;trace->mode=mode;trace->count=count;}
        if(!read_ok||mode!=EQUIPMENT_WHEEL_MODE||count!=offer->presentation.count)return 0;
    }
    for(unsigned i=0;i<sizeof ewn_wheel_resources/sizeof ewn_wheel_resources[0];++i){
        const uintptr_t material=ewn_widget_material(child+ewn_wheel_resources[i].offset);   /* same calls, same order, stop at the first null */
        if(trace){trace->mat_evaluated|=1u<<i;if(material)trace->mat_bits|=1u<<i;}
        if(!material)return 0;
    }
    for(unsigned i=0;i<EWN_DRAW_POSITIONS;++i){
        unsigned char* row=child+0x1208+i*0x158;
        uint32_t flags=0;
        unsigned selector=offer->entries[i].selector!=0,flags_ok=0,class_nibble=0,value_ok=0;
        EwnRowCapture capture={0};
        unsigned registered_ok=1;
        offer->registration[i]=0;   /* EIF-TMP: provider-owned; never taken from the consumer */
        if(selector){
            const EifEquipEntry* registered=eif_tmp_find(&pair_tmp_registry,offer->entries[i].selector);
            if(registered){
                if(registered->resource==offer->entries[i].resource)offer->registration[i]=registered->registration;
                else registered_ok=0;   /* the entry names a registered selector with another resource */
            }
        }
        /* Fixed position bound: Samples only at its position, each carried utility at its own, Throwable never. */
        if(selector&&!ewn_position_offer_ok(i,offer->entries[i].selector,offer->registration[i]))registered_ok=0;
        if(selector&&registered_ok&&(flags_ok=ewn_read(&flags,(uintptr_t)row,4))!=0){
            class_nibble=(flags>>18)&15u;
            if(class_nibble==3)value_ok=ewn_bind_configured_row(row,offer->entries[i].resource,&capture);
        }
        if(selector){   /* by-value facts only; the row pointer never leaves this iteration */
            capture.slot=i;capture.selector=(uint32_t)offer->entries[i].selector;capture.resource=offer->entries[i].resource;
            capture.flags_read=flags_ok;capture.class_nibble=class_nibble;
            ewn_capture_publish(&capture);
        }
        if(trace)trace->row[i]=selector|(flags_ok<<1)|(value_ok<<2)|(class_nibble<<4);
        if(!selector||!flags_ok||class_nibble!=3||!value_ok){
            offer->entries[i]=(EquipmentWheelEntry){0};
            offer->registration[i]=0;
        }else{
            enabled=1;
        }
    }
    if(trace)trace->enabled=enabled;
    for(unsigned i=0;i<EWN_NATIVE_POSITIONS;++i){
        const unsigned present=i<count&&i<EWN_DRAW_POSITIONS&&offer->entries[i].selector!=0;
        child[0x1cc8+i]=(unsigned char)present;
        if(i<count)ewn_visibility_original(child+0x1208+i*0x158,present);
    }
    return enabled;
}

/* The original admission condition with every term evaluated (all are pure reads); for the first taken offer only,
 * it also records which term was false. */
static int ewn_offer_admitted(LONG key,const EquipmentWheelDefinition* offer,EwnOwner owner)
{
    const unsigned offer_bits=(offer->consumer!=0)|((offer->definition!=0)<<1)|((offer->revision!=0)<<2)|((offer->typed_name!=0)<<3);
    const unsigned owner_ok=ewn_worker_owner_current(owner)!=0,next_ok=ewn_next_activation!=UINT64_MAX;
    const int admitted=key==EWN_KEY_DOWN&&offer_bits==15u&&owner_ok&&next_ok&&ewn_valid_presentation(&offer->presentation);
    if(!InterlockedExchange(&ewn_diag_claimed,1)){
        EwnEventDiag* d=&ewn_ev_diag;
        d->key=(uint32_t)key;d->offer_bits=offer_bits;d->owner_ok=owner_ok;d->next_ok=next_ok;d->admitted=admitted;
        ewn_diag_cur=d;
    }
    return admitted;
}
static void ewn_diag_finish(const EquipmentWheelSibling* sibling)
{
    EwnEventDiag* d=ewn_diag_cur;
    if(!d)return;
    ewn_diag_cur=NULL;
    d->activation_after=sibling->activation!=0;d->open_after=equipment_wheel_is_open(sibling);d->phase_after=sibling->child[EQUIPMENT_WHEEL_PHASE];
    InterlockedExchange(&d->ready,1);
}

static int ewn_worker_frame_current(const EwnWorkerFrame* frame)
{
    return frame->generation&&frame->generation==ewn_generation&&ewn_storage.enrolled&&
        frame->generation==(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0);
}

#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
/* Expected inputs copied from the admitted definition for one synchronous OPEN.
 * The future native observers must publish their own identity and operands. */
typedef struct EwnJoinIdentity {
    const void* child;
    uint64_t generation, activation;
    uint64_t consumer, definition, revision;
} EwnJoinIdentity;

typedef struct EwnJoinRow {
    uint64_t style, payload;
    unsigned flag;
} EwnJoinRow;

typedef struct EwnJoinPlan {
    EwnJoinIdentity identity;
    EwnOwner owner;
    uint32_t mode;
    unsigned count;
    EwnJoinRow row;
    uint64_t pictures[EWN_DRAW_POSITIONS];
    unsigned available;
} EwnJoinPlan;

typedef struct EwnJoinReceipt {
    EwnJoinIdentity setup, binder;
    unsigned setup_calls, binder_calls;
    unsigned count_before_clear;
    const void* row_receiver;
    EwnJoinRow row;
} EwnJoinReceipt;

static int ewn_join_same_identity(const EwnJoinIdentity* a,const EwnJoinIdentity* b)
{
    return a->child==b->child&&a->generation==b->generation&&a->activation==b->activation&&
           a->consumer==b->consumer&&a->definition==b->definition&&a->revision==b->revision;
}

/* Qualification only. Native remains the sole writer; this never calls a
 * binder or publishes an activation. Call before UPDATE of the private OPEN. */
static int ewn_join_rows_match(const unsigned char* child,const EwnJoinPlan* plan)
{
    unsigned char availability[EWN_NATIVE_POSITIONS];
    uint32_t mode=0,count=0,row_class=0;
    uint64_t payload=0;
    if(!ewn_read(&mode,(uintptr_t)(child+0x1ce0),sizeof mode)||mode!=plan->mode||
       !ewn_read(&count,(uintptr_t)(child+0x1cd4),sizeof count)||count!=plan->count||
       !ewn_read(availability,(uintptr_t)(child+0x1cc8),sizeof availability))return 0;
    for(unsigned i=0;i<EWN_NATIVE_POSITIONS;++i){
        const uint64_t picture=plan->count==4&&i<EWN_DRAW_POSITIONS?plan->pictures[i]:i==0?plan->row.payload:0;
        const int eligible=plan->count==4?(plan->available&(1u<<i))!=0:picture!=0;
        if((availability[i]!=0)!=eligible)return 0;
        if(!picture)continue;
        const uintptr_t row=(uintptr_t)(child+0x1208+i*0x158);
        if(!ewn_read(&row_class,row,sizeof row_class)||((row_class>>18)&15u)!=3||
           !ewn_read(&payload,row+0x150,sizeof payload)||payload!=picture)return 0;
    }
    return 1;
}


static int ewn_join_readback_ok(const EwnWorkerFrame* frame,const EquipmentWheelSibling* sibling,
                                       const EwnJoinPlan* plan,
                                const EwnJoinReceipt* receipt)
{
    const unsigned char* child=sibling->child;
    const EwnJoinIdentity* identity=&plan->identity;
    if(!ewn_worker_frame_current(frame)||!sibling->enrolled||frame->owner!=sibling->owner||identity->child!=child||
       identity->generation!=frame->generation||!identity->activation||identity->activation!=sibling->activation||
       !identity->consumer||!identity->definition||!identity->revision||
       !ewn_worker_owner_current(plan->owner)||plan->owner.epoch!=ewn_active_owner.epoch||
       plan->owner.incarnation!=ewn_active_owner.incarnation||plan->owner.presentation!=ewn_active_owner.presentation||
       plan->mode<=EQUIPMENT_WHEEL_MODE||plan->count!=1||!plan->row.style||!plan->row.payload||
       receipt->setup_calls!=1||receipt->binder_calls!=1||receipt->count_before_clear!=plan->count||
       !ewn_join_same_identity(identity,&receipt->setup)||!ewn_join_same_identity(identity,&receipt->binder)||
       receipt->row_receiver!=child+0x1208||receipt->row.style!=plan->row.style||
       receipt->row.payload!=plan->row.payload||receipt->row.flag!=plan->row.flag||
       !equipment_wheel_is_open(sibling))return 0;

    return ewn_join_rows_match(child,plan);
}
/* The leaf readers use astra_child as the publication sentinel. Owner scope
 * is retained in C. Use only on the serialized Equipment worker lane. */
extern uintptr_t astra_child;
extern uint64_t astra_payload,astra_pictures[4];
extern unsigned astra_mode,astra_count,astra_available;
static EwnJoinIdentity ewn_join_publication;

static void ewn_join_retire(const EwnJoinIdentity* identity)
{
    if(!astra_child||!ewn_join_same_identity(identity,&ewn_join_publication))return;
    InterlockedExchangePointer((void* volatile*)&astra_child,NULL);
    astra_mode=astra_count=astra_available=0;
    astra_payload=0;
    memset(astra_pictures,0,sizeof astra_pictures);
    ewn_join_publication=(EwnJoinIdentity){0};
}

#ifdef EIF_ART_ITEMS
static uint64_t ewa_equipment_picture(unsigned role,const EquipmentWheelEntry* entry,uint64_t icon);
#endif

/* The admitted offer owns identity and the carried resource. The pinned
 * original mode-3 population path owns the binder style and flag. */
static int ewn_join_plan_from_admitted(const EwnWorkerFrame* frame,
                                       const EquipmentWheelSibling* sibling,
                                       EwnOwner owner,EwnJoinPlan* plan)
{
    const EquipmentWheelDefinition* offer=&sibling->definition;
    EwnRowCapture capture={0};
    uint64_t payload=0;
    uint32_t mode=0;
    if(!ewn_worker_frame_current(frame)||!sibling->enrolled||frame->owner!=sibling->owner||
       !sibling->activation||equipment_wheel_is_open(sibling)||
       !ewn_worker_owner_current(owner)||owner.epoch!=ewn_active_owner.epoch||
       owner.incarnation!=ewn_active_owner.incarnation||
       owner.presentation!=ewn_active_owner.presentation||
       owner.queue_names!=ewn_active_owner.queue_names||
       !offer->consumer||!offer->definition||!offer->revision||!offer->typed_name||
       !ewn_read(&mode,(uintptr_t)(sibling->child+0x1ce0),sizeof mode)||mode!=3)return 0;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(offer->direct_mode3&&offer->presentation.count==4&&EWN_DRAW_POSITIONS==4){
        *plan=(EwnJoinPlan){.identity={sibling->child,frame->generation,sibling->activation,
                   offer->consumer,offer->definition,offer->revision},.owner=owner,.mode=mode,.count=4,
                   .row={UINT64_C(0x358512d85e35b47d),0,0}};
        for(unsigned i=0;i<EWN_DRAW_POSITIONS;++i){
            const EquipmentWheelEntry* entry=&offer->entries[i];
            if(!entry->selector)continue;
            plan->available|=1u<<i;
            if(!ewn_resolve_row_icon(entry->resource,&plan->pictures[i],&capture)){
                if(ewn_position_role(i)==EWN_ROLE_THROWABLE&&entry->selector==EWN_STOCK_THROWABLE_SELECTOR)
                    plan->pictures[i]=EWN_GENERIC_DROP_PICTURE;
                else if(ewn_position_role(i)==EWN_ROLE_SAMPLES&&offer->registration[i])
                    plan->pictures[i]=EWN_SAMPLES_DROP_PICTURE;
            }
        }
#ifdef EIF_ART_ITEMS
        /* The belt wheel shows plain pictures, in empty positions too. */
        for(unsigned i=0;i<EWN_DRAW_POSITIONS;++i)
            plan->pictures[i]=ewa_equipment_picture(ewn_position_role(i),&offer->entries[i],plan->pictures[i]);
#endif
        return 1;
    }
#endif
    if(offer->presentation.count!=1||!offer->entries[0].selector||!offer->entries[0].resource)return 0;
    for(unsigned i=1;i<EWN_DRAW_POSITIONS;++i)if(offer->entries[i].selector)return 0;

    if(!ewn_resolve_row_icon(offer->entries[0].resource,&payload,&capture))return 0;

    *plan=(EwnJoinPlan){
        .identity={sibling->child,frame->generation,sibling->activation,
                   offer->consumer,offer->definition,offer->revision},
        .owner=owner,.mode=mode,
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        /* Original mode-2 setup art/origin span eight sectors. Only row zero
         * has a registered carried member in the direct definition. */
        .count=offer->direct_mode3?EWN_NATIVE_POSITIONS:offer->presentation.count,
#else
        .count=offer->presentation.count,
#endif
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        .row={offer->direct_mode3?UINT64_C(0x358512d85e35b47d):UINT64_C(0x57fcf14ad069020b),payload,0}
#else
        .row={UINT64_C(0x57fcf14ad069020b),payload,0}
#endif
    };
    return 1;
}

#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static void ewn_presentation_sample(const EwnWorkerFrame* frame,const unsigned char* w,
                                    uint64_t activation,unsigned custom);
#endif

static int ewn_join_open_once(const EwnWorkerFrame* frame,EquipmentWheelSibling* sibling,
                                       const EwnJoinPlan* plan,
                              void (*original_open)(void*))
{
    const EwnJoinIdentity* id=&plan->identity;
    uint32_t mode=0;
    volatile int opened=0;
    if(!original_open||astra_child||!ewn_worker_frame_current(frame)||!sibling->enrolled||frame->owner!=sibling->owner||
       id->child!=sibling->child||id->generation!=frame->generation||
       !id->activation||id->activation!=sibling->activation||
       !id->consumer||!id->definition||!id->revision||
       !ewn_worker_owner_current(plan->owner)||plan->owner.epoch!=ewn_active_owner.epoch||
       plan->owner.incarnation!=ewn_active_owner.incarnation||
       plan->owner.presentation!=ewn_active_owner.presentation||
       plan->mode!=3||
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
       plan->count!=(sibling->definition.direct_mode3&&sibling->definition.presentation.count==1?
                      (unsigned)EWN_NATIVE_POSITIONS:sibling->definition.presentation.count)||
#else
       plan->count!=1||
#endif
       !plan->row.style||(plan->count!=4&&!plan->row.payload)||
       equipment_wheel_is_open(sibling)||
       !ewn_read(&mode,(uintptr_t)(sibling->child+0x1ce0),sizeof mode)||mode!=plan->mode)return 0;

    ewn_join_publication=*id;
    astra_mode=plan->mode;
    astra_count=plan->count;
    astra_available=plan->available;
    astra_payload=plan->row.payload;
    memset(astra_pictures,0,sizeof astra_pictures);
    if(plan->count==4)memcpy(astra_pictures,plan->pictures,sizeof astra_pictures);
    InterlockedExchangePointer((void* volatile*)&astra_child,sibling->child);
    __try{
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(sibling->definition.direct_mode3){
            const uint32_t title=sibling->definition.presentation.title;
            /* Without EIF's table the widget keeps the game's default title. */
            if(title&&(title!=EIF_TEXT_TITLE||InterlockedCompareExchange(&eif_text_ready,0,0)))
                ewn_direct_apply_title(sibling->child+0xf50,title);
            if(plan->count==4){
                ewn_direct_setup_child=(uintptr_t)sibling->child;
                ewn_setup_presentation=&sibling->definition.presentation;
            }
            if(sibling->child[0x1cf0]==1)
                ewn_direct_open_fade_child=(uintptr_t)sibling->child;
        }
#endif
        original_open(sibling->child);
        opened=equipment_wheel_is_open(sibling);
    }__finally{
        ewn_direct_open_fade_child=0;
        if(ewn_direct_setup_child){
            ewn_direct_setup_child=0;
            ewn_setup_presentation=NULL;
        }
        if(!opened)ewn_join_retire(id);
    }
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(opened&&sibling->definition.direct_mode3)
        ewn_presentation_sample(frame,sibling->child,id->activation,1);
#endif
    return opened;
}

static int ewn_join_finish_open(const EwnWorkerFrame* frame,const EquipmentWheelSibling* sibling,
                                       const EwnJoinPlan* plan,
                                const EwnJoinReceipt* receipt)
{
    if(!astra_child||!ewn_join_same_identity(&plan->identity,&ewn_join_publication))return 0;
    if(ewn_join_readback_ok(frame,sibling,plan,receipt))return 1;
    ewn_join_retire(&plan->identity);
    return 0;
}
typedef struct EwnCustomSlot {
    EwnRegisteredWheel registration;
    EquipmentWheelSibling sibling;
    uint64_t generation;
} EwnCustomSlot;

typedef enum EwnCustomOpenResult {
    EWN_CUSTOM_UNREGISTERED,
    EWN_CUSTOM_REFUSED,
    EWN_CUSTOM_WITNESSED
} EwnCustomOpenResult;

static EwnCustomSlot ewn_custom_slots[2];

static EquipmentWheelSibling* ewn_custom_child(uintptr_t address)
{
    for(unsigned i=0;i<sizeof ewn_custom_slots/sizeof *ewn_custom_slots;++i)
        if((uintptr_t)ewn_custom_slots[i].sibling.child==address)return &ewn_custom_slots[i].sibling;
    return NULL;
}

static int ewn_custom_can_confirm(const EquipmentWheelSibling* sibling)
{
    const EquipmentWheelDefinition* definition=&sibling->definition;
    const EwnJoinIdentity identity={sibling->child,ewn_generation,sibling->activation,
                                   definition->consumer,definition->definition,definition->revision};
    return astra_child==(uintptr_t)sibling->child&&sibling->enrolled&&
           sibling->owner==ewn_storage.owner&&
           (definition->presentation.count==1||definition->presentation.count==astra_count)&&
           ewn_worker_owner_current(ewn_active_owner)&&
           ewn_join_same_identity(&identity,&ewn_join_publication);
}


#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static uint64_t ewn_custom_unwound;
static void ewn_direct_hover_label(EquipmentWheelSibling* sibling,uint32_t count,uint32_t sector);
static uint64_t ewn_direct_release_activation;

static EquipmentWheelSibling* ewn_custom_active(void)
{
    if(!astra_child||ewn_join_publication.generation!=ewn_generation)return NULL;
    return ewn_custom_child(astra_child);
}

/* Worker-owned readback. The coordinates are widget-local input to the
 * native transform, and fade scalars are upstream of any compositor. */
static void ewn_presentation_sample(const EwnWorkerFrame* frame,const unsigned char* w,
                                    uint64_t activation,unsigned custom)
{
    static struct {
        uint64_t generation,activation;
        uint32_t sector;
        unsigned phase,visits,quota[2];
    } lanes[2];
    unsigned char phase=0,option=0;
    uint32_t count=0,sector=0,mode=UINT32_MAX,fade[3]={0};
    static unsigned refused[2];
    const uintptr_t child=(uintptr_t)w;
    unsigned reason=0;
    if(!ewn_worker_frame_current(frame)||!w)reason=1;
    else if(!ewn_read(&mode,child+0x1ce0,4)||mode!=(custom?3u:0u))reason=2;
    else if(!ewn_read(&phase,child+EQUIPMENT_WHEEL_PHASE,1)||phase>1)reason=3;
    else if(!ewn_read(&option,child+0x1cf0,1)||option>1)reason=4;
    else if(!ewn_read(&count,child+0x1cd4,4)||count>EWN_NATIVE_POSITIONS||
            !ewn_read(&sector,child+0x1cd8,4))reason=5;
    if(reason){
        if(refused[custom]<4){
            ++refused[custom];
            cand_log("RADIAL058 REFUSE lane=%u reason=%u mode=%u child=%llx",custom,reason,mode,(unsigned long long)child);
        }
        return;
    }
    if(lanes[custom].generation!=frame->generation||lanes[custom].activation!=activation||
       lanes[custom].phase!=phase||lanes[custom].sector!=sector){
        lanes[custom].generation=frame->generation;
        lanes[custom].activation=activation;
        lanes[custom].phase=phase;
        lanes[custom].sector=sector;
        lanes[custom].visits=0;
    }
    if(lanes[custom].quota[phase]>=4||lanes[custom].visits>=16)return;
    const unsigned visit=++lanes[custom].visits;
    if(visit!=1&&visit!=16)return;
    ++lanes[custom].quota[phase];
    unsigned fade_mask=0;
    for(unsigned node=0;node<2u+option;++node)
        if(ewn_read(&fade[node],child+0x110u*(node+1)+0x44,4))fade_mask|=1u<<node;
    uint64_t art[3]={0};
    uint32_t angles[3]={0};
    unsigned widget_mask=0;
    static const unsigned widgets[]={0x488,0x5e0,0x890};
    for(unsigned node=0;node<3;++node){
        if(ewn_read(&art[node],child+widgets[node]+0x148,8))widget_mask|=1u<<node;
        if(ewn_read(&angles[node],child+widgets[node]+0xa4,4))widget_mask|=8u<<node;
    }
    cand_log("RADIAL058 LAYOUT child=%llx activation=%llu phase=%u count=%u hover=%u mask=%u origin_overlay=%08x/%08x/%08x nodes=%llx/%llx/%llx",
             (unsigned long long)child,(unsigned long long)activation,(unsigned)phase,count,sector,widget_mask,
             angles[0],angles[1],angles[2],(unsigned long long)art[0],(unsigned long long)art[1],(unsigned long long)art[2]);
    const uint32_t first=sector<count?sector:0;
    const uint32_t neighbor=first?first-1:1;
    for(unsigned i=0;i<2;++i){
        const uint32_t ordinal=i?neighbor:first;
        const uintptr_t row=child+0x1208+0x158u*ordinal;
        unsigned char available=0;
        uint32_t xy[2]={0},row_class=0;
        uint64_t payload=0,material_row=0;
        unsigned reads=0;
        if(ordinal<count){
            if(ewn_read(&available,child+0x1cc8+ordinal,1))reads|=1;
            if(ewn_read(xy,row+4,sizeof xy))reads|=2;
            if(ewn_read(&row_class,row,4)&&((row_class>>18)&15u)==3u){
                if(ewn_read(&payload,row+0x150,8))reads|=4;
                /* 144F6E0 class 3 dispatches to 144F724 (row +148).
                 * 14508E0 stores the visibility request at flags bit 4. */
                if(ewn_read(&material_row,row+0x148,8))reads|=8;
            }
        }
        if(phase==0)
            cand_log("RADIAL060 ROW owner=%llx gen=%llu child=%llx act=%llu mode=%u visit=%u row=%u reads=%u eligible=%u flags=%08x visible_request=%u picture=%016llx material_row=%llx",
                     (unsigned long long)(uintptr_t)frame->owner,(unsigned long long)frame->generation,
                     (unsigned long long)child,(unsigned long long)activation,mode,visit,ordinal,reads,
                     (unsigned)available,row_class,(row_class>>4)&1u,(unsigned long long)payload,
                     (unsigned long long)material_row);
        cand_log("RADIAL057 INPUT mode=%u owner=%llx gen=%llu child=%llx act=%llu phase=%u visit=%u count=%u hover=%u row=%u receiver=%llx reads=%u eligible=%u xy=%08x/%08x picture=%016llx opt=%u fade=%u:%08x/%08x/%08x",
                 mode,(unsigned long long)(uintptr_t)frame->owner,(unsigned long long)frame->generation,
                 (unsigned long long)child,(unsigned long long)activation,(unsigned)phase,visit,count,sector,
                 ordinal,(unsigned long long)row,reads,(unsigned)available,xy[0],xy[1],
                 (unsigned long long)payload,(unsigned)option,fade_mask,fade[0],fade[1],fade[2]);
    }
}

static void ewn_custom_release(void* owner,int takeover)
{
    EquipmentWheelSibling* sibling=ewn_custom_active();
    if(!sibling||sibling->owner!=owner)return;
    const EwnJoinIdentity identity=ewn_join_publication;
    if(ewn_direct_release_activation==identity.activation)ewn_direct_release_activation=0;
    const EquipmentWheelDefinition* definition=&sibling->definition;
    ewn_input_trace(EWN_INPUT_END,definition->revision,(unsigned)InterlockedCompareExchange(&ewn_key_state,0,0),
                    definition->entries[0].selector,definition->entries[0].resource,identity.activation,(uintptr_t)sibling->child);
    if(takeover)
        r829_worker(R829_TAKEOVER,identity.activation,identity.generation,(uintptr_t)owner,
                    (uintptr_t)sibling->child,0,0);
    __try{
        if(equipment_wheel_is_open(sibling))ewn_worker_cancel(sibling);
        const EwnWorkerFrame observed={.generation=identity.generation,.owner=owner};
        ewn_presentation_sample(&observed,sibling->child,identity.activation,1);
    }__finally{
        ewn_join_retire(&identity);
        if(sibling==&ewn_custom_slots[0].sibling){
            sibling->activation=0;
            memset(&sibling->definition,0,sizeof sibling->definition);
        }else equipment_wheel_fixed_cleanup(sibling,owner);
        if(ewn_custom_unwound==identity.activation)ewn_custom_unwound=0;
    }
}
#endif

typedef struct EwnCustomLease {
    const void* child;
    const void* owner;
    const void* parent;
    uint64_t generation, activation;
} EwnCustomLease;

typedef struct EwnCustomObservation {
    EwnCustomLease lease;
    uint64_t ordinal;
} EwnCustomObservation;

typedef struct EwnCustomTrace {
    EwnCustomObservation setup, count, binder;
    uint32_t setup_return_rva, setup_mode;
    unsigned setup_calls, binder_calls, count_before_clear;
    const void* row_receiver;
    EwnJoinRow row;
} EwnCustomTrace;

typedef struct EwnCustomObserver {
    int (*arm)(const EwnCustomLease*);
    int (*take)(EwnCustomTrace*);
    void (*disarm)(void);
} EwnCustomObserver;

/* Offline replay binds this on the worker lane before admitting an offer. */
static const EwnCustomObserver* ewn_custom_observer;

static int ewn_custom_observed(const EwnCustomObservation* operation,const EwnCustomLease* lease)
{
    return operation->lease.child==lease->child&&operation->lease.owner==lease->owner&&
           operation->lease.parent==lease->parent&&
           operation->lease.generation==lease->generation&&operation->lease.activation==lease->activation;
}

static int ewn_custom_build_receipt(const EwnWorkerFrame* frame,const EquipmentWheelSibling* sibling,
                                    const EwnCustomTrace* trace,EwnJoinReceipt* receipt)
{
    const EwnCustomLease lease={
        sibling->child,sibling->owner,(const void*)equipment_wheel_link(sibling,EQUIPMENT_WHEEL_PARENT),
        frame->generation,sibling->activation
    };
    const EquipmentWheelDefinition* definition=&sibling->definition;
    if(!ewn_worker_frame_current(frame)||!sibling->enrolled||frame->owner!=lease.owner||!lease.parent||!lease.activation||
       trace->setup_calls!=1||trace->binder_calls!=1||trace->setup_return_rva!=0x182cf89||
       trace->setup_mode!=3||trace->count_before_clear!=1||
       !trace->setup.ordinal||trace->setup.ordinal>=trace->count.ordinal||
       trace->count.ordinal>=trace->binder.ordinal||
       !ewn_custom_observed(&trace->setup,&lease)||!ewn_custom_observed(&trace->count,&lease)||
       !ewn_custom_observed(&trace->binder,&lease)||trace->row_receiver!=sibling->child+0x1208)
        return 0;

    const EwnJoinIdentity identity={
        lease.child,lease.generation,lease.activation,definition->consumer,definition->definition,definition->revision
    };
    *receipt=(EwnJoinReceipt){
        .setup=identity,.binder=identity,.setup_calls=trace->setup_calls,.binder_calls=trace->binder_calls,
        .count_before_clear=trace->count_before_clear,.row_receiver=trace->row_receiver,.row=trace->row
    };
    return 1;
}

/* The serialized worker is the only writer of registration and child storage. */
static int ewn_custom_register(const EwnWorkerFrame* frame,const EwnRegisteredWheel* registration)
{
    const EquipmentWheelDefinition* definition=&registration->definition;
    EwnCustomSlot* free_slot=NULL;
    if(!ewn_worker_frame_current(frame)||frame->owner!=ewn_storage.owner||registration->mode!=3||
       !definition->consumer||!definition->definition||!definition->revision||
       (definition->presentation.count!=1
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        &&!(definition->direct_mode3&&definition->presentation.count==4&&
             ewn_valid_presentation(&definition->presentation))
#endif
       ))return 0;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(definition->direct_mode3){
        EwnCustomSlot* direct=&ewn_custom_slots[0];
        EquipmentWheelSibling* child=&direct->sibling;
        if(direct->generation!=frame->generation||!child->enrolled||child->owner!=frame->owner||
           child->activation||equipment_wheel_is_open(child)||
           equipment_wheel_link(child,EQUIPMENT_WHEEL_PARENT)!=equipment_wheel_link(&ewn_storage,EQUIPMENT_WHEEL_PARENT)||
           equipment_wheel_link(child,EQUIPMENT_WHEEL_CONTEXT)!=equipment_wheel_link(&ewn_storage,EQUIPMENT_WHEEL_CONTEXT))
            return 0;
        direct->registration=*registration;
        return 1;
    }
#endif
    for(unsigned i=0;i<sizeof ewn_custom_slots/sizeof *ewn_custom_slots;++i){
        EwnCustomSlot* slot=&ewn_custom_slots[i];
        if(slot->generation==frame->generation){
            if(slot->registration.definition.consumer==definition->consumer&&
               slot->registration.definition.definition==definition->definition)return 0;
        }else if(!slot->sibling.constructed&&!free_slot)free_slot=slot;
    }
    if(!free_slot)return 0;
    free_slot->registration=*registration;
    free_slot->generation=frame->generation;
    return 1;
}

static EwnCustomOpenResult ewn_worker_open_registered(const EwnWorkerFrame* frame,LONG key,
                                                      const EquipmentWheelDefinition* offer,EwnOwner owner)
{
    EwnCustomSlot* slot=NULL;
    for(unsigned i=0;i<sizeof ewn_custom_slots/sizeof *ewn_custom_slots;++i){
        const EquipmentWheelDefinition* definition=&ewn_custom_slots[i].registration.definition;
        if(ewn_custom_slots[i].generation&&definition->consumer==offer->consumer&&definition->definition==offer->definition){
            slot=&ewn_custom_slots[i];
            if(slot->generation==frame->generation)break;
        }
    }
    if(!slot){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(offer->direct_mode3)ewn_input_trace(EWN_INPUT_REGISTER,offer->revision,(unsigned)key,
                                               offer->entries[0].selector,offer->entries[0].resource,0,(uintptr_t)frame->owner);
#endif
        return EWN_CUSTOM_UNREGISTERED;
    }
    const EwnCustomObserver* observer=ewn_custom_observer;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    const int direct=offer->direct_mode3!=0;
    if(direct&&(!slot->registration.definition.direct_mode3||
       memcmp(offer->entries,slot->registration.definition.entries,sizeof offer->entries)))
        return EWN_CUSTOM_REFUSED;
#else
    const int direct=0;
#endif
    if((!direct&&(!observer||!observer->arm||!observer->take||!observer->disarm))||!ewn_worker_frame_current(frame)||frame->owner!=ewn_storage.owner||
       slot->generation!=frame->generation||(direct?key==EWN_KEY_LOST:key!=EWN_KEY_DOWN)||
       !ewn_worker_owner_current(owner)||ewn_next_activation==UINT64_MAX||astra_child)
        return EWN_CUSTOM_REFUSED;

    EquipmentWheelSibling* sibling=&slot->sibling;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(!direct||slot!=&ewn_custom_slots[0]||!sibling->enrolled||sibling->owner!=frame->owner||
       slot->registration.definition.revision!=offer->revision||
       sibling->activation||equipment_wheel_is_open(sibling))return EWN_CUSTOM_REFUSED;
    sibling->definition=slot->registration.definition;
#else
    if(!equipment_wheel_enroll_registered(sibling,&ewn_storage,ewn_storage.placement,&slot->registration,offer))
        return EWN_CUSTOM_REFUSED;
#endif
    EwnJoinPlan plan={0};
    EwnJoinReceipt receipt={0};
    EwnCustomTrace trace={0};
    volatile int armed=0;
    volatile EwnCustomOpenResult result=EWN_CUSTOM_REFUSED;
    sibling->activation=++ewn_next_activation;
    const EwnCustomLease lease={
        sibling->child,sibling->owner,(const void*)equipment_wheel_link(sibling,EQUIPMENT_WHEEL_PARENT),
        frame->generation,sibling->activation
    };
    const EwnOwner previous_owner=ewn_active_owner;
    ewn_revoke_confirm();
    ewn_active_owner=owner;

    __try{
        const int planned=ewn_join_plan_from_admitted(frame,sibling,owner,&plan);
        const int opened=planned&&(direct||(armed=observer->arm(&lease)))&&
            ewn_join_open_once(frame,sibling,&plan,ewn_native.open);
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(direct)ewn_input_trace(EWN_INPUT_OPEN,offer->revision,(unsigned)key,offer->entries[0].selector,
                                  offer->entries[0].resource,opened?sibling->activation:0,(uintptr_t)lease.parent);
#endif
        if(opened){
            if(direct ? (ewn_custom_can_confirm(sibling)&&ewn_join_rows_match(sibling->child,&plan)) :
               (observer->take(&trace)&&ewn_custom_build_receipt(frame,sibling,&trace,&receipt)&&
                ewn_join_readback_ok(frame,sibling,&plan,&receipt)))
                result=EWN_CUSTOM_WITNESSED;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
            if(direct&&result!=EWN_CUSTOM_WITNESSED)
                ewn_input_trace(EWN_INPUT_READBACK,offer->revision,(unsigned)key,offer->entries[0].selector,
                                offer->entries[0].resource,sibling->activation,(uintptr_t)sibling->child);
#endif
        }
    }__finally{
        /* This review path ends on the same worker pass. Keep the publication
         * through its original cancel, then retire before releasing the child. */
        if(!direct||result!=EWN_CUSTOM_WITNESSED||AbnormalTermination()){
            __try{
                if(armed)observer->disarm();
                if(astra_child==(uintptr_t)sibling->child&&equipment_wheel_is_open(sibling))
                    sibling->ops->end(sibling->child,1);
            }__finally{
                ewn_join_retire(&plan.identity);
                ewn_active_owner=previous_owner;
                if(direct){
                    sibling->activation=0;
                    memset(&sibling->definition,0,sizeof sibling->definition);
                }else equipment_wheel_fixed_cleanup(sibling,frame->owner);
            }
        }
    }
    return result;
}
#endif

static void ewn_worker_stock_wins(const EwnWorkerFrame* frame)
{
    EquipmentWheelSibling* sibling=&ewn_storage;
    if(!ewn_worker_frame_current(frame))return;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    ewn_custom_release(frame->owner,1);
    ewn_presentation_sample(frame,frame->owner+0x19318,0,0);
#endif
    ewn_revoke_confirm();
    if(sibling->activation){
        InterlockedIncrement(&ewn_wins_withdrawn);
        r829_worker(R829_TAKEOVER,sibling->activation,ewn_generation,(uintptr_t)sibling->owner,
                    (uintptr_t)sibling->child,frame->axis,0);
    }
    ewn_worker_cancel(sibling);
}

typedef enum EwnParentChoice {
    EWN_PARENT_STOCK_FALLBACK,
    EWN_PARENT_EQUIPMENT
} EwnParentChoice;

/* 12EC104 is the first fallback call after the fixed stock winners yield.
 * W's phase supplies the Equipment choice before the native fallback runs.
 * The parent uses the result for this pass and W keeps its native mode. */
static EwnParentChoice ewn_parent_choose(const EwnWorkerFrame* frame)
{
    EquipmentWheelSibling* sibling=&ewn_storage;
    EquipmentWheelDefinition offer;
    EwnOwner owner;
    volatile unsigned opened=0;
    LONG key;
    if(!ewn_worker_frame_current(frame))return EWN_PARENT_STOCK_FALLBACK;

    key=InterlockedCompareExchange(&ewn_key_state,0,0);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    EquipmentWheelSibling* custom=ewn_custom_active();
    if(custom){
        if(custom->owner!=frame->owner)return EWN_PARENT_STOCK_FALLBACK;
        if(key==EWN_KEY_LOST||!ewn_worker_owner_current(ewn_active_owner)||
           ewn_custom_unwound==custom->activation||!equipment_wheel_is_open(custom)){
            ewn_custom_release(frame->owner,0);
            return EWN_PARENT_STOCK_FALLBACK;
        }
        return EWN_PARENT_EQUIPMENT;
    }
#endif
    if(sibling->activation&&equipment_wheel_is_open(sibling)){
        if(key==EWN_KEY_LOST||!ewn_worker_owner_current(ewn_active_owner)){
            InterlockedIncrement(&ewn_cancel_key_lost);
            ewn_worker_cancel(sibling);
        }
    }else if(equipment_wheel_is_open(sibling)){
        ewn_worker_cancel(sibling); /* A prior interrupted OPEN owns no action. */
    }else{
        ewn_mode_withdraw(ewn_generation,sibling->activation);
        sibling->activation=0;
        if(!ewn_take_intent(&offer,&owner))return EWN_PARENT_STOCK_FALLBACK;
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(offer.direct_mode3){
            const EquipmentWheelEntry* row=&offer.entries[0];
            ewn_input_trace(EWN_INPUT_TAKE,offer.revision,(unsigned)key,row->selector,row->resource,0,(uintptr_t)frame->owner);
            if(key==EWN_KEY_LOST||!ewn_worker_owner_current(owner)){
                ewn_input_trace(EWN_INPUT_TAKE_OWNER,offer.revision,(unsigned)key,row->selector,row->resource,0,(uintptr_t)frame->owner);
                return EWN_PARENT_STOCK_FALLBACK;
            }
            if(!ewn_custom_register(frame,&(EwnRegisteredWheel){3,offer})){
                ewn_input_trace(EWN_INPUT_ENROLL,offer.revision,(unsigned)key,row->selector,row->resource,0,(uintptr_t)frame->owner);
                return EWN_PARENT_STOCK_FALLBACK;
            }
            if(ewn_worker_open_registered(frame,key,&offer,owner)==EWN_CUSTOM_WITNESSED){
                ewn_input_trace(EWN_INPUT_PARENT,offer.revision,(unsigned)key,row->selector,row->resource,
                                ewn_join_publication.activation,(uintptr_t)ewn_join_publication.child);
                /* A tap delivered after key-up can OPEN, but has no release to spend. */
                ewn_direct_release_activation=key==EWN_KEY_DOWN?ewn_join_publication.activation:0;
                r829_begin(ewn_join_publication.activation);
                return EWN_PARENT_EQUIPMENT;
            }
            return EWN_PARENT_STOCK_FALLBACK;
        }
#endif
        if(ewn_worker_open_registered(frame,key,&offer,owner)!=EWN_CUSTOM_UNREGISTERED)
            return EWN_PARENT_STOCK_FALLBACK;
#endif
        if(!ewn_offer_admitted(key,&offer,owner))return EWN_PARENT_STOCK_FALLBACK;
        ewn_revoke_confirm();
        ewn_active_owner=owner;
        sibling->activation=++ewn_next_activation;
        __try{
            opened=ewn_open_definition(sibling,&offer);
            if(ewn_diag_cur){ewn_diag_cur->opened=opened!=0;ewn_diag_cur->phase_open=sibling->child[EQUIPMENT_WHEEL_PHASE];}
            if(opened){
                const int prepared=ewn_prepare_rows(sibling,&offer);
                if(ewn_diag_cur)ewn_diag_cur->prepared=prepared!=0;
                if(prepared)sibling->definition=offer;
                else{
                    opened=0;
                    ewn_worker_cancel(sibling);
                }
            }
        }__finally{
            if(!opened)sibling->activation=0;
        }
        if(opened){InterlockedIncrement(&ewn_open_ok);r829_begin(sibling->activation);}
    }
    return ewn_worker_frame_current(frame)&&sibling->activation&&equipment_wheel_is_open(sibling)
        ? EWN_PARENT_EQUIPMENT : EWN_PARENT_STOCK_FALLBACK;
}

#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
static int ewn_mode3_input_route(const EwnWorkerFrame* frame,const EquipmentWheelSibling* sibling)
{
    uint32_t mode;
    if(sibling!=&ewn_custom_slots[0].sibling||!sibling->activation||
       frame->owner!=sibling->owner||!ewn_worker_frame_current(frame)||
       !equipment_wheel_is_open(sibling)||!ewn_custom_can_confirm(sibling)||
       equipment_wheel_link(sibling,EQUIPMENT_WHEEL_PARENT)!=equipment_wheel_link(&ewn_storage,EQUIPMENT_WHEEL_PARENT)||
       equipment_wheel_link(sibling,EQUIPMENT_WHEEL_CONTEXT)!=equipment_wheel_link(&ewn_storage,EQUIPMENT_WHEEL_CONTEXT))
        return 0;
    memcpy(&mode,sibling->child+0x1ce0,sizeof mode);
    return mode==3&&sibling->child[0x1cf0]==1;
}
#endif

#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
/* An empty sample pouch keeps its wedge and picture, dimmed and not eligible.
 * Native navigation and the confirm path both read the availability byte, so
 * the count is followed on every update of an open wheel. */
/* Strengths the stock wheel paints its pictures with (182ACCC..182AD43, colours at 21E2D20):
 * the pointed wedge, the other wedges, and a wedge with nothing in it. Stock repaints only when
 * the pointed wedge changes, so a count that changes in between is painted here. */
#define EWN_ALPHA_POINTED 1.0f
#define EWN_ALPHA_IDLE 0.7f
#define EWN_ALPHA_EMPTY 0.2f
static void ewn_apply_samples_state(EquipmentWheelSibling* sibling)
{
    static const unsigned char* dimmed;
    const EquipmentWheelDefinition* definition=&sibling->definition;
    unsigned char* row=sibling->child+0x1208;
    const int samples=definition->direct_mode3&&definition->entries[0].selector&&definition->registration[0];
    const int empty=samples&&ewn_samples_known_empty();
    if(samples)sibling->child[0x1cc8]=(unsigned char)!empty;
    if(empty){
        ewn_alpha_original(row,EWN_ALPHA_EMPTY);
        dimmed=sibling->child;
    }else if(dimmed==sibling->child){
        uint32_t pointed;
        memcpy(&pointed,sibling->child+0x1cd8,sizeof pointed);
        ewn_alpha_original(row,pointed==0?EWN_ALPHA_POINTED:EWN_ALPHA_IDLE);
        dimmed=NULL;
    }
}

/* The HUD radial parent returns early while a menu is up, so a cancel left to
 * it waits for the menu to close. Stock closes its own Drop wheel from the
 * character update (game.dll+A3E655 -> A51D80 -> A521F0 -> 182D0B0). EIF's
 * actor pass hook is in that same function, a few instructions later, so the
 * input thread only asks and the character update does the native cancel. */
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
/* LOST has revoked any old confirmation. Wait for the existing HUD lane
 * to finish its cancellation before another offer can change the key. */
static int ewn_route_idle(void)
{
    if(!TryAcquireSRWLockExclusive(&ewn_wheel_lane))return 0;
    const int idle=!ewn_custom_active()&&(!ewn_storage.enrolled||!ewn_storage.child||
                                          !equipment_wheel_is_open(&ewn_storage));
    if(idle)InterlockedExchange(&ewn_intent.ready,0);
    ReleaseSRWLockExclusive(&ewn_wheel_lane);
    return idle;
}
#endif

static void ewn_input_lost_dismiss(void)
{
    if(!ewn_storage.enrolled||!ewn_generation||
       ewn_generation!=(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0))return;
    EquipmentWheelSibling* custom=ewn_custom_active();
    if(!custom||custom->owner!=ewn_storage.owner||!equipment_wheel_is_open(custom))return;
    InterlockedExchange64(&ewn_dismiss_request,(LONG64)custom->activation);
}

static void ewn_actor_dismiss(uintptr_t actor_frame)
{
    static unsigned reported;
    const LONG64 wanted=InterlockedCompareExchange64(&ewn_dismiss_request,0,0);
    uint32_t actor=0;
    if(!wanted||!actor_frame||!ewn_read(&actor,actor_frame+0x2c,sizeof actor)||
       actor!=(uint32_t)InterlockedCompareExchange(&ewn_hud_actor,0,0))return;
    if(!TryAcquireSRWLockExclusive(&ewn_wheel_lane))return;   /* a HUD worker has the wheel; next frame */
    __try{
        EquipmentWheelSibling* custom=ewn_custom_active();
        /* A paused owner (death, ship) is left to the HUD update, as before:
         * the game's UI may be shutting down then. */
        if(!eif_resident_owner_unavailable&&custom&&custom->activation==(uint64_t)wanted&&
           custom->owner==ewn_storage.owner&&equipment_wheel_is_open(custom)&&
           ewn_generation==(uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0)&&
           InterlockedCompareExchange(&ewn_key_state,0,0)==EWN_KEY_LOST){
            ewn_custom_release(custom->owner,0);
            if(reported<8){
                ++reported;
                cand_log("EQUIPWHEEL DISMISS closed from the character update activation=%llu",
                         (unsigned long long)wanted);
            }
        }
        InterlockedCompareExchange64(&ewn_dismiss_request,0,wanted);
    }__finally{ReleaseSRWLockExclusive(&ewn_wheel_lane);}
}
#endif

static void ewn_parent_update_equipment(const EwnWorkerFrame* frame,EquipmentWheelSibling* sibling)
{
    /* Native Back and Select run first on the same admitted update. A
     * later opener release can only close an activation still open. */
    const uint64_t previous_select=ewn_select_activation;
    const uint64_t updating=sibling->activation;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    unsigned select_waiting=0;
#endif
    uint32_t previous_sector;
    memcpy(&previous_sector,sibling->child+0x1cd8,sizeof previous_sector);
    ewn_select_activation=updating;
    __try{
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        if(sibling==&ewn_custom_slots[0].sibling&&equipment_wheel_is_open(sibling))ewn_apply_samples_state(sibling);
#endif
        r832_update_enter(updating,frame->axis);
        int routed=0;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        routed=ewn_mode3_input_route(frame,sibling);
#endif
        const uintptr_t previous_route=ewn_active_route_child;
        ewn_active_route_child=routed?(uintptr_t)sibling->child:0;
        __try{
            sibling->ops->update(sibling->child,frame->seconds,frame->input,frame->axis);
        }__finally{
            ewn_active_route_child=previous_route;
        }
        if(sibling->activation==updating&&ewn_worker_frame_current(frame)){
            const unsigned open_after=equipment_wheel_is_open(sibling)!=0;
            r829_worker(R829_UPDATE_RETURN,updating,frame->generation,(uintptr_t)frame->owner,
                        (uintptr_t)sibling->child,frame->axis,open_after);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
            if(open_after&&routed&&ewn_mode3_input_route(frame,sibling)){
                uint32_t count,sector;
                memcpy(&count,sibling->child+0x1cd4,sizeof count);
                memcpy(&sector,sibling->child+0x1cd8,sizeof sector);
                ewn_direct_hover_label(sibling,count,sector);
                ewn_presentation_sample(frame,sibling->child,updating,1);
            }
#endif
            if(sibling==&ewn_storage&&ewn_active_owner.queue_names&&open_after&&previous_sector!=UINT32_MAX){
                uint32_t sector;
                memcpy(&sector,sibling->child+0x1cd8,sizeof sector);
                if(sector==previous_sector&&!ewn_temporary_hover_label(sibling,sector)){
                    CurrentPresenterRead read;
                    CurrentPresenterReaders* readers=ewn_hover_enter(ewn_hover_selector(sibling,sector),&read);
                    if(readers)cpr_leave(readers,&read);
                    else ewn_clear_hover(sibling);
                }
            }
            if(!open_after){
                r829_worker(R829_DIRECT_CLOSE,updating,frame->generation,(uintptr_t)frame->owner,
                            (uintptr_t)sibling->child,frame->axis,0);
                if(updating==r829_activation)r829_terminal();
            }
        }
        /* UPDATE owns Back, the original option-0 navigation and its
         * native widget presentation. Only Select uses the later entry. */
        if(sibling->activation==updating&&ewn_worker_frame_current(frame)&&
           equipment_wheel_is_open(sibling)){
            const unsigned select=ewn_mode_select(frame,updating);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
            select_waiting=select==EWN_SELECT_WAIT;
#endif
            if(select==EWN_SELECT_ACTOR_CLICK){
                r829_worker(R829_SELECT_END,updating,frame->generation,(uintptr_t)sibling->owner,
                            (uintptr_t)sibling->child,frame->axis,0);
                ewn_worker_confirm(sibling);
            }else if(select==EWN_SELECT_CANCEL){
                ewn_worker_cancel(sibling);
            }else if(select!=EWN_SELECT_WAIT){
                int use_native_select=sibling==&ewn_storage;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
                if(routed&&ewn_mode3_input_route(frame,sibling))use_native_select=1;
#endif
                if(use_native_select)ewn_active_select(sibling->child);
            }
        }
    }__finally{
        if(AbnormalTermination())ewn_mode_withdraw(frame->generation,updating);
        else ewn_mode_select_return(frame->generation,updating);
        r832_update_leave();
        ewn_select_activation=previous_select;
    }
    InterlockedIncrement(&ewn_update_ran);
    if(updating&&frame->generation==ewn_generation&&sibling->enrolled&&sibling->activation==updating){
        if(!equipment_wheel_is_open(sibling)){
            ewn_mode_withdraw(frame->generation,updating);
            sibling->activation=0;
        }else if(sibling==&ewn_storage&&InterlockedCompareExchange(&ewn_key_state,0,0)==EWN_KEY_UP&&
                 ewn_mode_release_allowed(frame->generation,updating))ewn_worker_confirm(sibling);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        else if(!select_waiting&&ewn_direct_release_activation==updating&&
                InterlockedCompareExchange(&ewn_key_state,0,0)==EWN_KEY_UP&&
                ewn_mode_release_allowed(frame->generation,updating)&&ewn_mode3_input_route(frame,sibling)){
            uint32_t sector,count;
            memcpy(&sector,sibling->child+0x1cd8,sizeof sector);
            memcpy(&count,sibling->child+0x1cd4,sizeof count);
            ewn_direct_release_activation=0;
            if(sector<count&&ewn_hover_selector(sibling,sector))ewn_worker_confirm(sibling);
            else ewn_worker_cancel(sibling);
        }
#endif
    }
}

/* On an Equipment win the parent skips its three stock sibling updates.
 * Reuse the original closed-phase maintenance in stock order. The special
 * widget and an active sibling stay under native parent arbitration. */
static void ewn_maintain_closed_siblings(const EwnWorkerFrame* frame)
{
    static const unsigned offsets[]={0x17620,0x15928,0x19318};
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];++i){
        if(!ewn_worker_frame_current(frame)||frame->owner!=ewn_storage.owner)return;
        unsigned char* child=frame->owner+offsets[i];
        if(child[EQUIPMENT_WHEEL_PHASE]==1)
            ewn_native.update(child,frame->seconds,frame->input,frame->axis);
    }
}

static unsigned ewn_parent_dispatch(const EwnWorkerFrame* frame)
{
    EwnParentChoice choice;
    __try{
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        if(ewn_worker_frame_current(frame)){
            ewn_presentation_sample(frame,frame->owner+0x19318,0,0);
            const EquipmentWheelSibling* dormant=&ewn_custom_slots[0].sibling;
            if(dormant->enrolled&&dormant->owner==frame->owner&&!dormant->activation)
                ewn_presentation_sample(frame,dormant->child,0,1);
        }
#endif
        choice=ewn_parent_choose(frame);
        if(choice==EWN_PARENT_EQUIPMENT){
            EquipmentWheelSibling* sibling=&ewn_storage;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
            EquipmentWheelSibling* custom=ewn_custom_active();
            if(custom)sibling=custom;
#endif
            ewn_mode_publish(frame,sibling->activation);
            ewn_parent_update_equipment(frame,sibling);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
            if(custom&&!equipment_wheel_is_open(custom))ewn_custom_release(frame->owner,0);
#endif
            ewn_maintain_closed_siblings(frame);
        }
    }__finally{
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        if(AbnormalTermination()&&ewn_custom_active())ewn_custom_unwound=ewn_join_publication.activation;
#endif
        ewn_diag_finish(&ewn_storage);
    }
    return choice==EWN_PARENT_EQUIPMENT;
}
