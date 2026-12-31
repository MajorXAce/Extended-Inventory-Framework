/* State-4 radial sibling. These are call-site bodies for the isolated HOST
 * prototype. Native target selection, patch installation and parent storage
 * binding are intentionally outside this translation unit. */
enum {
    EQUIPMENT_WHEEL_BYTES = 0x1cf8,
    EQUIPMENT_WHEEL_CLASS = 1,
    EQUIPMENT_WHEEL_MODE = 2,
    EQUIPMENT_WHEEL_SELECT_OPTION = 1,
    EQUIPMENT_WHEEL_PARENT = 0xf0,
    EQUIPMENT_WHEEL_CONTEXT = 0xf8,
    EQUIPMENT_WHEEL_PHASE = 0x1cd0
};

typedef struct EquipmentWheelOps {
    void (*construct)(void*, uint64_t, unsigned, unsigned, unsigned);
    void (*attach)(void*, void*);
    void (*traverse)(void*);
    void (*release)(void*);
    int (*open)(void*, UtilityWheelRegion);
    void (*update)(void*, float, unsigned, unsigned);
    void (*end)(void*, unsigned);
} EquipmentWheelOps;

/* Private four-wedge gate. Only the private test build with the Equipment wheel widens the drawable
 * range; every other build keeps the two-position layout, selectors and gates unchanged.
 * The constant is one of several coupled gates, all derived from it or from the role table below:
 *   storage   EquipmentWheelDefinition entries[]/registration[]      (sized by EWN_DRAW_POSITIONS)
 *   count     presentation.count must equal EWN_DRAW_POSITIONS here (native +1CD4 via the layout tail)
 *   rows      ewn_prepare_rows rows 0..EWN_DRAW_POSITIONS-1 at +1208+i*158, availability +1CC8+i
 *   angle     presentation.angle (consumer data; 0.0 is NOT proven to centre wedge 0 at twelve o'clock)
 *   offer     the consumer fills entries[]; ewn_position_offer_ok drops any entry the position cannot carry
 *   hover     ewn_hover_selector / ewn_selected_label read entries[] under the same bound
 *   selection ewn_take_confirm recomputes role and action from the position, never from the entry alone
 *   end       ewn_worker_confirm publishes sector < count && sector < EWN_DRAW_POSITIONS */
#if defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_UTILITY_WHEEL_TEST_TEMPORARY)
#define EWN_FOUR_WEDGE 1
enum { EWN_POSITION_COUNT=6, EWN_DRAW_POSITIONS=4, EWN_NATIVE_POSITIONS=8 };
#else
enum { EWN_POSITION_COUNT=6, EWN_DRAW_POSITIONS=2, EWN_NATIVE_POSITIONS=8 };
#endif
_Static_assert(EWN_DRAW_POSITIONS<=EWN_NATIVE_POSITIONS,"draw positions exceed native rows");
/* Native row array +1208, stride 158, eight rows end exactly at the availability bytes +1CC8..+1CCF, then phase +1CD0. */
_Static_assert(0x1208+EWN_NATIVE_POSITIONS*0x158==0x1cc8&&0x1cc8+EWN_NATIVE_POSITIONS==EQUIPMENT_WHEEL_PHASE,"native row geometry");

/* Fixed position roles. Clockwise from twelve o'clock in the four-wedge build: Samples, Throwable,
 * Utility 1, Utility 2. The role is a provider constant of the position, never consumer data. In the
 * default build both positions are carried utility positions with no fixed selector (unchanged). */
enum { EWN_ROLE_NONE, EWN_ROLE_SAMPLES, EWN_ROLE_THROWABLE, EWN_ROLE_UTILITY };
enum { EWN_ACT_NONE, EWN_ACT_SAMPLES, EWN_ACT_UTILITY };   /* Throwable has no action by construction */
#ifdef EIF_SPLIT_PROVIDER
/* The two carried wedges show USS's two slots, under whatever numbers they were given. */
#define EWN_CARRIED_SELECTOR_1 eif_wheel_number[0]
#define EWN_CARRIED_SELECTOR_2 eif_wheel_number[1]
#else
enum { EWN_CARRIED_SELECTOR_1=9, EWN_CARRIED_SELECTOR_2=10 };
#endif

static unsigned ewn_position_role(unsigned position)
{
#ifdef EWN_FOUR_WEDGE
    static const unsigned char roles[EWN_DRAW_POSITIONS]={EWN_ROLE_SAMPLES,EWN_ROLE_THROWABLE,EWN_ROLE_UTILITY,EWN_ROLE_UTILITY};
#else
    static const unsigned char roles[EWN_DRAW_POSITIONS]={EWN_ROLE_UTILITY,EWN_ROLE_UTILITY};
#endif
    return position<EWN_DRAW_POSITIONS?roles[position]:EWN_ROLE_NONE;
}

/* Carried selector bound to a position; 0 means unconstrained (default build, unchanged). */
static uint32_t ewn_position_fixed_selector(unsigned position)
{
#ifdef EWN_FOUR_WEDGE
    return position==2?EWN_CARRIED_SELECTOR_1:position==3?EWN_CARRIED_SELECTOR_2:0;
#else
    (void)position;return 0;
#endif
}

/* Offer-time check, no owner-lane state: may this position carry this entry? `registration` is the
 * provider-resolved registry identity (nonzero only for a registered create-on-equip entry). A vacant
 * entry (selector 0) is never carried. Throwable never carries an entry. */
static int ewn_position_offer_ok(unsigned position,uint32_t selector,uint64_t registration)
{
    const uint32_t fixed=ewn_position_fixed_selector(position);
    if(!selector)return 0;
    switch(ewn_position_role(position)){
    case EWN_ROLE_SAMPLES:return registration!=0;
    case EWN_ROLE_UTILITY:return registration==0&&(!fixed||selector==fixed);
    default:return 0;}
}

/* Confirmation-time action: the offer check plus agreement with carried membership. A carried action
 * needs a current member; a Samples action needs none and must not name one. */
static unsigned ewn_position_action(unsigned position,uint32_t selector,int has_member,uint64_t registration)
{
    if(!ewn_position_offer_ok(position,selector,registration))return EWN_ACT_NONE;
    if(ewn_position_role(position)==EWN_ROLE_SAMPLES)return has_member?EWN_ACT_NONE:EWN_ACT_SAMPLES;
    return has_member?EWN_ACT_UTILITY:EWN_ACT_NONE;
}
enum { EWN_SEMANTIC_EQUIPMENT=1 };
typedef struct EwnPresentation {
    unsigned semantic, title, count;
    float angle;
    uint64_t material[3]; /* background, selected fill, selected contour */
} EwnPresentation;

static EwnPresentation ewn_control_presentation(void)
{
    return (EwnPresentation){EWN_SEMANTIC_EQUIPMENT,0x6989844c,4,0.0f,
        {UINT64_C(0x87fafa265a2aac61),UINT64_C(0xb9479366d1f18d56),UINT64_C(0x15a9602dcfb8844e)}};
}

static int ewn_valid_presentation(const EwnPresentation* p)
{
    return p&&p->semantic==EWN_SEMANTIC_EQUIPMENT&&
#ifdef EWN_FOUR_WEDGE
        p->count==EWN_DRAW_POSITIONS&&
#endif
        p->count>=EWN_DRAW_POSITIONS&&p->count<=EWN_NATIVE_POSITIONS&&
        p->angle>=-360.0f&&p->angle<=360.0f&&p->material[0]&&p->material[1]&&p->material[2];
}
typedef struct EquipmentWheelEntry {
    uint32_t selector;
    uint32_t label;
    uint64_t resource;
} EquipmentWheelEntry;
_Static_assert(sizeof(EquipmentWheelEntry)==16,"private entry size");

typedef struct EquipmentWheelDefinition {
    uint64_t consumer, definition, revision;
    uint32_t selector;
    uint64_t resource, typed_name;
    EquipmentWheelEntry entries[EWN_DRAW_POSITIONS];
    EwnPresentation presentation;
    /* Provider-written at row preparation from the provider registry; a consumer value is
     * overwritten there. Nonzero only for an entry that matched a registered create-on-equip entry. */
    uint64_t registration[EWN_DRAW_POSITIONS];
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    unsigned direct_mode3;
    uint64_t direct_name_serial;
    uint64_t member_serial[EWN_DRAW_POSITIONS];
#endif
} EquipmentWheelDefinition;

typedef struct EquipmentWheelSibling {
    _Alignas(16) unsigned char child[EQUIPMENT_WHEEL_BYTES];
    const EquipmentWheelOps* ops;
    void* owner;
    uint64_t activation;
    EquipmentWheelDefinition definition;
    unsigned constructed, enrolled, offering;
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
    uint64_t placement;
#endif
} EquipmentWheelSibling;

static EquipmentWheelSibling* equipment_wheel_sibling;

static uintptr_t equipment_wheel_link(const EquipmentWheelSibling* sibling, unsigned offset)
{
    uintptr_t value;
    memcpy(&value, sibling->child + offset, sizeof value);
    return value;
}

static int equipment_wheel_is_open(const EquipmentWheelSibling* sibling)
{
    return sibling->child[EQUIPMENT_WHEEL_PHASE] == 0;
}

static int equipment_wheel_open_presenter(uint64_t open, const UtilityWheelRegion* region)
{
    EquipmentWheelSibling* sibling = equipment_wheel_sibling;
    if (!sibling || !sibling->enrolled || !sibling->offering)
        return 0;
    sibling->activation = open;
    return sibling->ops->open(sibling->child, *region);
}

static void equipment_wheel_close_presenter(uint64_t open)
{
    EquipmentWheelSibling* sibling = equipment_wheel_sibling;
    if (!sibling || sibling->activation != open)
        return;
    sibling->activation = 0;
    memset(&sibling->definition, 0, sizeof sibling->definition);
    /* Native END has already marked the child closed before action dispatch. */
    if (equipment_wheel_is_open(sibling))
        sibling->ops->end(sibling->child, 1);
}

static const UtilityWheelPresenter equipment_wheel_presenter = {
    equipment_wheel_open_presenter, equipment_wheel_close_presenter
};

/* Extend the last attach / 12E9FD3 parent traversal while stock's selector
 * and parent are unchanged. The caller owns zeroed, stable sibling storage.
 * The context comparison uses the actual context of the fixed stock sibling. */
static void equipment_wheel_construct_sibling(
    EquipmentWheelSibling* sibling, void* owner, void* parent, uintptr_t context,
    uint64_t placement, const EquipmentWheelOps* ops, unsigned mode)
{
    unsigned header;

    sibling->owner = owner;
    sibling->ops = ops;
#ifdef EIF_ASTRA_NATIVE_JOIN_REVIEW
    sibling->placement = placement;
#endif
    ops->construct(sibling->child, placement, 0x258, mode, EQUIPMENT_WHEEL_SELECT_OPTION);
    sibling->constructed = 1;
    memcpy(&header, sibling->child, sizeof header);
    if (((header >> 18) & 15u) != EQUIPMENT_WHEEL_CLASS) {
        /* The expected release does not own an unrecognized object. */
        sibling->owner = NULL;
        return;
    }
    if (mode != EQUIPMENT_WHEEL_MODE) {
        unsigned actual_mode;
        memcpy(&actual_mode, sibling->child + 0x1ce0, sizeof actual_mode);
        if (actual_mode != mode || equipment_wheel_is_open(sibling))
            goto release;
    }
    if (equipment_wheel_link(sibling, EQUIPMENT_WHEEL_CONTEXT) == context) {
        ops->attach(parent, sibling->child);
        sibling->enrolled = equipment_wheel_link(sibling, EQUIPMENT_WHEEL_PARENT) ==
                            (uintptr_t)parent;
    }
    if (sibling->enrolled)
        return;

release:
    sibling->owner = NULL;
    ops->release(sibling->child);
    sibling->constructed = 0;
}

#if defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
typedef struct EwnRegisteredWheel {
    unsigned mode;
    EquipmentWheelDefinition definition;
} EwnRegisteredWheel;

/* The provider owns both the registration snapshot and the destination slot.
 * The request names a revision; its row and presentation are not authoritative. */
static int equipment_wheel_enroll_registered(
    EquipmentWheelSibling* slot, const EquipmentWheelSibling* donor,
    uint64_t placement, const EwnRegisteredWheel* registration,
    const EquipmentWheelDefinition* request)
{
    const EquipmentWheelDefinition* definition=&registration->definition;
    if (slot==donor || slot->constructed || !donor->enrolled || !donor->owner ||
        registration->mode!=3 || definition->presentation.semantic!=EWN_SEMANTIC_EQUIPMENT ||
        definition->presentation.count!=1 || !definition->consumer || !definition->definition ||
        !definition->revision || !definition->typed_name || !definition->entries[0].selector ||
        !definition->entries[0].resource || request->consumer!=definition->consumer ||
        request->definition!=definition->definition || request->revision!=definition->revision)
        return 0;
    for (unsigned i=1;i<EWN_DRAW_POSITIONS;++i)
        if (definition->entries[i].selector) return 0;

    const uintptr_t parent=equipment_wheel_link(donor,EQUIPMENT_WHEEL_PARENT);
    const uintptr_t context=equipment_wheel_link(donor,EQUIPMENT_WHEEL_CONTEXT);
    if (!parent || !context) return 0;
    equipment_wheel_construct_sibling(slot,donor->owner,(void*)parent,context,
                                      placement,donor->ops,registration->mode);
    if (!slot->enrolled) return 0;
    slot->definition=*definition;
    return 1;
}
#endif

static void equipment_wheel_setup(
    EquipmentWheelSibling* sibling, void* owner, void* parent, uintptr_t context,
    uint64_t placement, const EquipmentWheelOps* ops)
{
    if (context && !equipment_wheel_sibling && !sibling->constructed)
        equipment_wheel_construct_sibling(sibling,owner,parent,context,placement,ops,EQUIPMENT_WHEEL_MODE);

    ops->traverse(parent);
    if (sibling->enrolled && sibling->owner == owner && !equipment_wheel_sibling) {
        equipment_wheel_sibling = sibling;
#ifndef EIF_R776_HOST
        utility_wheel_presenter = &equipment_wheel_presenter;
#endif
    }
}

/* Splice after the fixed wheel release at 12EA8BA, still before P release.
 * Match stock: no extra END or resource release during context work. */
static void equipment_wheel_fixed_cleanup(EquipmentWheelSibling* sibling, void* owner)
{
    uint64_t activation;
    if (!sibling->constructed || sibling->owner != owner)
        return;
    activation = sibling->activation;
    sibling->activation = 0;
    sibling->enrolled = 0;
    sibling->owner = NULL;
    memset(&sibling->definition, 0, sizeof sibling->definition);
    if (equipment_wheel_sibling == sibling) {
        equipment_wheel_sibling = NULL;
        if (utility_wheel_presenter == &equipment_wheel_presenter)
            utility_wheel_presenter = NULL;
#ifndef EIF_R776_HOST
        utility_wheel_release(activation);
#else
        (void)activation;
#endif
    }
    sibling->ops->release(sibling->child);
    sibling->constructed = 0;
}

/* Called inside the stock winner arm, before its original update. */
static void equipment_wheel_stock_wins(EquipmentWheelSibling* sibling, void* owner)
{
    if (sibling->enrolled && sibling->owner == owner && sibling->activation)
        utility_wheel_release(sibling->activation);
}

/* Called where the existing sibling tests found no stock winner. An intent
 * is one consumer-owned definition snapshot, offered only on this owner lane. */
static int equipment_wheel_update(
    EquipmentWheelSibling* sibling, void* owner, const EquipmentWheelDefinition* intent,
    float seconds, unsigned input, unsigned axis)
{
    uint64_t activation;
    if (sibling != equipment_wheel_sibling || !sibling->enrolled || sibling->owner != owner)
        return 0;

    if (!sibling->activation && intent && intent->consumer && intent->definition && intent->revision) {
        sibling->definition = *intent;
        sibling->offering = 1;
        __try {
            EquipmentWheelDefinition definition = sibling->definition;
            (void)utility_wheel_open(definition.selector, definition.resource, definition.typed_name, NULL);
        } __finally {
            sibling->offering = 0;
            if (!sibling->activation)
                memset(&sibling->definition, 0, sizeof sibling->definition);
        }
    }
    if (sibling != equipment_wheel_sibling || !sibling->enrolled || sibling->owner != owner)
        return 0;
    activation = sibling->activation;
    sibling->ops->update(sibling->child, seconds, input, axis);
    if (activation && sibling->activation == activation && !equipment_wheel_is_open(sibling))
        utility_wheel_release(activation); /* UPDATE can close without END. */
    return sibling->activation != 0;
}

/* Capture before Native END changes phase. Feed the captured id to its action
 * splice, not an id read later from a reused child. A return of one consumes
 * the stock mode-2 action even when the private action is stale or refused. */
static uint64_t equipment_wheel_end_entry(
    const EquipmentWheelSibling* sibling, const void* owner, const void* child)
{
    if (!sibling->enrolled || sibling->owner != owner || sibling->child != child)
        return 0;
    return sibling->activation;
}

static int equipment_wheel_end_action(
    EquipmentWheelSibling* sibling, void* owner, void* child, uint64_t activation, unsigned sector)
{
    if (sibling->child != child)
        return 0;
    /* This address is private even after retirement. A late equipment action
     * must never fall through to the stock mode-2 dispatcher. */
    if (activation && equipment_wheel_end_entry(sibling, owner, child) == activation &&
        !equipment_wheel_is_open(sibling))
        (void)utility_wheel_confirm(activation, sector);
    return 1;
}

/* Native cancel also reaches the original END epilogue without an action. */
static void equipment_wheel_end_exit(
    EquipmentWheelSibling* sibling, void* owner, void* child, uint64_t activation)
{
    if (activation && equipment_wheel_end_entry(sibling, owner, child) == activation &&
        !equipment_wheel_is_open(sibling))
        utility_wheel_release(activation);
}



