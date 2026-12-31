#ifdef EIF_LINKED_MOTION_007
#include "linked_item084.h"
#endif
#ifndef EIF_EQUIPMENT_WHEEL
typedef uint64_t (*UtilityWheelTestLabel)(uint32_t selector,uint64_t resource);
static uint32_t utility_wheel_test_slot;
static UtilityWheelTestLabel utility_wheel_test_label;
#endif
static struct {
    unsigned held,edges,opened,busy,no_presenter,no_label,no_slot,refused,present_failed;
    unsigned registered,register_refused,bound,unbound,deferred_wedges;
    uint32_t bound_selector;uint64_t bound_resource;
} utility_wheel_test;

#if defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_UTILITY_WHEEL_TEST_TEMPORARY)
/* Private four-wedge order: Samples, Throwable, Utility 1, Utility 2. The first consumer
 * configures Samples as a create-on-equip entry. The consumer supplies selector, resource
 * and registration (none defaults to a usable value); the provider route never names them.
 * Throwable is a stock wedge and offers no entry. The provider fixes each position's role
 * (equipment_wheel_sibling.inc); this table only chooses what each wedge offers. A vacant carried
 * utility offers nothing, so its position stays unavailable and the survivor never moves. */
#ifndef EIF_TEST_TEMP_SELECTOR
#define EIF_TEST_TEMP_SELECTOR 11u
#endif
#ifndef EIF_TEST_TEMP_RESOURCE
#define EIF_TEST_TEMP_RESOURCE 0u
#endif
#ifndef EIF_TEST_TEMP_REGISTRATION
#define EIF_TEST_TEMP_REGISTRATION 1u
#endif
static const EifEquipEntry* utility_wheel_samples_entry(void)
{
#ifdef EIF_SPLIT_PROVIDER
    return eif_closed_samples_entry();
#else
    static const EifEquipEntry entry={EIF_TEST_TEMP_SELECTOR,EIF_TEST_TEMP_RESOURCE,
                                     EIF_TEST_TEMP_REGISTRATION,EIF_CREATE_ON_EQUIP};
    return &entry;
#endif
}
enum {UWT_WEDGE_TEMPORARY,UWT_WEDGE_STOCK,UWT_WEDGE_CARRIED,UWT_WEDGES=4};
_Static_assert((unsigned)UWT_WEDGES==(unsigned)EWN_DRAW_POSITIONS,"four-wedge consumer needs four drawable positions");
static const struct {unsigned kind;uint32_t selector,label;} utility_wheel_test_order[UWT_WEDGES]={
#ifdef EIF_SPLIT_PROVIDER
    {UWT_WEDGE_TEMPORARY,11u,0x6989844c}, /* numbers in this table are read through uwt_selector */
#else
    {UWT_WEDGE_TEMPORARY,EIF_TEST_TEMP_SELECTOR,0x6989844c},
#endif
    {UWT_WEDGE_STOCK,0,0},
    {UWT_WEDGE_CARRIED,9,0x6989844c},
    {UWT_WEDGE_CARRIED,10,0x60ffccdf}};
static uint32_t uwt_selector(unsigned i)
{
#ifdef EIF_SPLIT_PROVIDER
    if(utility_wheel_test_order[i].kind==UWT_WEDGE_TEMPORARY){
        const EifEquipEntry* entry=utility_wheel_samples_entry();
        return entry ? entry->selector : 0;
    }
    if(utility_wheel_test_order[i].kind==UWT_WEDGE_CARRIED)return eif_wheel_number[i-UWT_WEDGE_CARRIED];
#endif
    return utility_wheel_test_order[i].selector;
}

/* Private binder: records what the provider copied. The real adapter configuration is
 * authored elsewhere; nothing here reaches the switch adapter. */
static int utility_wheel_test_bind(void* ctx,const EifEquipEntry* entry)
{
    (void)ctx;
    utility_wheel_test.bound_selector=entry->selector;utility_wheel_test.bound_resource=entry->resource;
    ++utility_wheel_test.bound;return 1;
}
static void utility_wheel_test_unbind(void* ctx,const EifEquipEntry* entry)
{
    (void)ctx;(void)entry;
    utility_wheel_test.bound_selector=0;utility_wheel_test.bound_resource=0;++utility_wheel_test.unbound;
}
#ifdef EIF_TEST_TEMP_REQUIRE_ITEM
/* EIF-SAMPLES-034: the entity is another mod's. Offering it before HellForge registered it would ask the game to spawn an unknown resource, so the entry
 * is registered only when HellForge reports the entity's own model record and, if it has an Interactable record HellForge can name, no usable zone in it. */
static int utility_wheel_test_item_ready(uint64_t resource)
{
    uint32_t stride=0,type,zone;uintptr_t at;
    if(!cand_api->component_record)return 0;
    if(!cand_api->component_record("UnitComponentData",resource,&stride)||stride!=136u)return 0;
    stride=0;at=cand_api->component_record("InteractableComponentData",resource,&stride);
    if(!at)return 1;   /* it has none, or this HellForge cannot name the component (it then refuses the item that needs it) */
    if(stride!=1104u)return 0;
    for(zone=0;zone<8u;++zone)if(cand_api->read(at+8u+136u*zone+0x28u,&type,4)||type)return 0;
    return 1;
}
#endif
/* Owner lane, once. A refusal leaves the entry unregistered, so it is never offered. */
static void utility_wheel_test_register(void)
{
    if(utility_wheel_test.registered||!pair_owner())return;
    const EifEquipEntry* entry=utility_wheel_samples_entry();
    if(!entry)return;
#ifdef EIF_TEST_TEMP_REQUIRE_ITEM
    if(!utility_wheel_test_item_ready(entry->resource)){++utility_wheel_test.register_refused;cand_log("TMP-ITEM ready=0 resource=%016llx",(unsigned long long)entry->resource);return;}
    cand_log("TMP-ITEM ready=1 resource=%016llx",(unsigned long long)entry->resource);
#endif
    /* The real adapter is tried first; while it is not ready (see pair_tmp_adapter_missing) the counters-only binder
     * below stays installed and the wheel gate refuses any equip. */
    if(!pair_tmp_adapter&&!pair_tmp_binder.bind){
        const unsigned before=pair_tmp_adapter_attempts;
        (void)pair_tmp_adapter_try();
        if(pair_tmp_adapter_attempts!=before)
            cand_log("TMP-ADAPTER ready=%u missing_mask=0x%x first_missing=%u",pair_tmp_adapter?1u:0u,pair_tmp_adapter_missing,
                     (unsigned)eif_tmpad_first_missing(&pair_tmp_adapter_store));
    }
    if((pair_tmp_binder.bind||pair_tmp_set_binder((EifTmpBinder){utility_wheel_test_bind,utility_wheel_test_unbind,NULL}))&&
       pair_tmp_register(*entry)==EIF_TMP_REG_OK)
        utility_wheel_test.registered=1;
    else ++utility_wheel_test.register_refused;
}
#endif

#ifdef EIF_SAMPLES_EQUIPMENT_HOLD
#if !defined(EWN_FOUR_WEDGE) || !defined(EIF_TMP_PREPICKUP) || !defined(EIF_SPLIT_PROVIDER) || defined(EIF_SAMPLES_DIRECT_TEST_BINDING)
#error Samples Equipment Hold requires the four-wedge split provider with temporary equip.
#endif
static int ewn_samples_offer(EquipmentWheelEntry* out,uint64_t* registration)
{
    const unsigned position=UWT_WEDGE_TEMPORARY;
    const uint32_t selector=uwt_selector(position);
#ifdef EIF_LINKED_MOTION_007
    const EifEquipEntry* samples=utility_wheel_samples_entry();
    if (!samples || !eif_linked_motion_entities_seen() || !pair_hip_throw_ready() ||
        !eif_linked_item084_ready(cand_api,cand_mod,samples->resource))
        return 0;
#endif
    if(!pair_tmp_adapter_try())return 0;
    utility_wheel_test_register();
    const EifEquipEntry* entry=eif_tmp_find(&pair_tmp_registry,selector);
    if(!eif_equip_entry_equal(entry,utility_wheel_samples_entry())||
       !ewn_position_offer_ok(position,selector,entry->registration)||pair_selector(selector))
        return 0;
    *out=(EquipmentWheelEntry){.selector=selector,.label=0x73b7bb6cu,   /* stock "SAMPLES", upper case */
                               .resource=entry->resource};
    *registration=entry->registration;
    return 1;
}
#endif

#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
#if !defined(EIF_TMP_PREPICKUP) || !defined(EIF_EQUIPMENT_WHEEL) || !defined(EIF_UTILITY_WHEEL_TEST_TEMPORARY)
#error The Samples direct binding requires the private temporary-equip test build.
#endif
/* Private consumer: submit the same selector and registration as a wheel confirmation. */
static void utility_wheel_test_direct(void)
{
    static unsigned attempted;
    const EifEquipEntry* entry;
    EifEquipConfirm confirm;
    enum PairDrawResult result;
    if(attempted){cand_log("TMP-DIRECT refused=already_attempted");return;}
    if(!pair_tmp_adapter_try()){cand_log("TMP-DIRECT refused=adapter_not_ready");return;}
    utility_wheel_test_register();
    entry=eif_tmp_find(&pair_tmp_registry,uwt_selector(UWT_WEDGE_TEMPORARY));
    if(!utility_wheel_test.registered||!eif_equip_entry_equal(entry,utility_wheel_samples_entry())){
        cand_log("TMP-DIRECT refused=registration");return;
    }
    confirm=(EifEquipConfirm){entry->selector,entry->registration,cand_registry()->incarnation};
    attempted=1;
    pair_tmp_trace.record=pair_selection.record;
    pair_tmp_trace.deadline=GetTickCount64()+15000u;
    pair_tmp_trace.state_logged=UINT32_MAX;
    InterlockedExchange(&pair_tmp_trace.thread,(LONG)GetCurrentThreadId());
    InterlockedExchange(&tmp_experiment_active,1);
    result=pair_wheel_draw_temporary(confirm,entry->resource);
    pair_tmp_trace_flush();
    cand_log("TMP-DIRECT result=%u selector=%u", (unsigned)result,confirm.selector);
    if(pair_tmp_adapter){
        const EifTmpAdapter* a=pair_tmp_adapter;
        cand_log("TMP-EXPERIMENT EQUIP owner=%u incarnation=%llu temp=%u generation=%u status=%u why=%u bound=%u hold=%u originals=%u incoming=%u final=%u",
                 a->owner_key,(unsigned long long)a->owner_incarnation,a->held_temp.id,a->held_temp.generation,
                 (unsigned)a->hook.last_status,(unsigned)a->hook.last_why,a->bound,a->hold_open,
                 a->hook.original_calls-a->calls0,a->incoming_seen,a->final_seen);
        if(!a->hold_open)tmp_experiment_end();
    }else tmp_experiment_end();
}
#endif

/* One key edge opens at most once. Losing the game window counts as held, so regaining focus with the key still down is not
 * an edge (the rule the dedicated slot keys use). */
static void utility_wheel_key_tick(unsigned foreground,unsigned down)
{
#if defined(EIF_SAMPLES_EQUIPMENT_HOLD) && !defined(EIF_RADIAL_061_HOST)
    (void)foreground;(void)down;
#else
    unsigned pressed;
#if defined(EIF_EQUIPMENT_WHEEL) && defined(EIF_SPLIT_PROVIDER) && !defined(EIF_SAMPLES_DIRECT_TEST_BINDING)
    /* Only an actual private press can acquire the lane. Idle F6 polling must
     * never overwrite the applied Hold/Released/Lost key state. */
    if(split_provider_wheel_lane==SPLIT_WHEEL_APPLIED)return;
    if(split_provider_wheel_lane==SPLIT_WHEEL_UNUSED&&foreground&&down&&!utility_wheel_test.held&&
       pair_owner()&&pair_identity())split_provider_wheel_lane=SPLIT_WHEEL_PRIVATE;
#endif
    if(!foreground){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(!utility_wheel_test.held)
            ewn_input_trace(EWN_INPUT_BACKGROUND,0,2,0,0,0,0);
#endif
        utility_wheel_test.held=1;
#ifndef EIF_SAMPLES_DIRECT_TEST_BINDING
        EWN_KEY(2);
#endif
        return;
    }
    pressed=down&&!utility_wheel_test.held;
    utility_wheel_test.held=down;
#ifndef EIF_SAMPLES_DIRECT_TEST_BINDING
    EWN_KEY(down?1:0);
#endif
    if(!pressed)return;
    ++utility_wheel_test.edges;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    ewn_input_trace(EWN_INPUT_EDGE,utility_wheel_test.edges,1,0,0,0,0);
#endif
    if(!pair_owner()||!pair_identity()){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        ewn_input_trace(EWN_INPUT_OWNER,utility_wheel_test.edges,1,0,0,0,0);
#endif
        return;
    }
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
    utility_wheel_test_direct();
#else
#ifdef EIF_EQUIPMENT_WHEEL
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    {
        PairSelectionMember* carried=pair_selector(EWN_CARRIED_SELECTOR_1);
        if(!carried||!carried->pickup){
            ewn_input_trace(EWN_INPUT_MEMBER,utility_wheel_test.edges,1,EWN_CARRIED_SELECTOR_1,0,0,0);
            ++utility_wheel_test.no_slot;return;
        }
        const MemberPresentation* presenter=pair_hud_presentation(carried);
        const EquipmentWheelDefinition custom={
            .direct_name_serial=presenter->handle.serial,
            .consumer=3,.definition=1,.revision=1,.typed_name=1,.direct_mode3=1,
            .entries={{.selector=EWN_CARRIED_SELECTOR_1,.resource=carried->pickup->runtime.platform.resource}},
            .presentation={.semantic=EWN_SEMANTIC_EQUIPMENT,.count=1}
        };
        const int offered=ewn_offer(&custom);
        ewn_input_trace(offered?EWN_INPUT_OFFER:EWN_INPUT_OFFER_REFUSED,custom.revision,1,
                        custom.entries[0].selector,custom.entries[0].resource,0,0);
        if(offered)++utility_wheel_test.opened;else ++utility_wheel_test.busy;
        return;
    }
#else
#ifdef EIF_UTILITY_WHEEL_TEST_TEMPORARY
    EquipmentWheelDefinition d={.consumer=1,.definition=1,.revision=utility_wheel_test.edges,.typed_name=1};
    d.presentation=ewn_control_presentation();
    utility_wheel_test_register();
    for(unsigned i=0;i<UWT_WEDGES;++i){
        switch(utility_wheel_test_order[i].kind){
        case UWT_WEDGE_TEMPORARY:
            /* The registered resource is offered; the provider re-checks it at row preparation. */
            const EifEquipEntry* entry=utility_wheel_samples_entry();
            if(utility_wheel_test.registered&&entry)d.entries[i]=(EquipmentWheelEntry){.selector=entry->selector,.label=utility_wheel_test_order[i].label,.resource=entry->resource};
            break;
        case UWT_WEDGE_CARRIED:{
            PairSelectionMember* member=pair_selector(uwt_selector(i));
            if(member)d.entries[i]=(EquipmentWheelEntry){.selector=uwt_selector(i),.label=utility_wheel_test_order[i].label,.resource=member->pickup->runtime.platform.resource};
            break;}
        default:break;}
    }
#else
    /* Position two is reserved for grenade, with no action configured. */
    const uint32_t selectors[EWN_DRAW_POSITIONS]={EWN_CARRIED_SELECTOR_1,EWN_CARRIED_SELECTOR_2};
    /* Known control tokens for this private harness. */
    const uint32_t labels[EWN_DRAW_POSITIONS]={0x6989844c,0x60ffccdf};
    EquipmentWheelDefinition d={.consumer=1,.definition=1,.revision=utility_wheel_test.edges,.typed_name=1};
    d.presentation=ewn_control_presentation();
    for(unsigned i=0;i<EWN_DRAW_POSITIONS;++i){
        PairSelectionMember* member=pair_selector(selectors[i]);
        if(member)d.entries[i]=(EquipmentWheelEntry){.selector=selectors[i],.label=labels[i],.resource=member->pickup->runtime.platform.resource};
    }
#endif
    {unsigned any=0;for(unsigned i=0;i<EWN_DRAW_POSITIONS;++i)any|=d.entries[i].selector!=0;
     if(!any){++utility_wheel_test.no_slot;return;}}
    if(ewn_offer(&d))++utility_wheel_test.opened;else ++utility_wheel_test.busy;
#endif
#else
    for(unsigned i=0;i<eif_pair_actor.count;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        uint32_t selector=member->pickup->selector;
        uint64_t resource,label,open=0;
        if(utility_wheel_test_slot&&selector!=utility_wheel_test_slot)continue;
        if(pair_selector(selector)!=member)continue;
        resource=member->pickup->runtime.platform.resource;
        label=utility_wheel_test_label?utility_wheel_test_label(selector,resource):0;
        if(!label){++utility_wheel_test.no_label;return;}
        switch(utility_wheel_open(selector,resource,label,&open)){
        case WHEEL_OPEN_OPENED:++utility_wheel_test.opened;break;
        case WHEEL_OPEN_BUSY:++utility_wheel_test.busy;break;
        case WHEEL_OPEN_NO_PRESENTER:++utility_wheel_test.no_presenter;break;
        case WHEEL_OPEN_PRESENT_FAILED:++utility_wheel_test.present_failed;break;
        default:++utility_wheel_test.refused;break;}
        return;
    }
    ++utility_wheel_test.no_slot;
#endif
#endif
#endif
}
