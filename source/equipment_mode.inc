/* One mode publication for the existing W activation. No child pointer is
 * published. The lock covers only copied identity and the Select claim. */
typedef struct EwnModeInput {
    uintptr_t parent, root, actors;
    uint32_t actor, lane;
} EwnModeInput;

enum { EWN_MODE_WITHDRAWN, EWN_MODE_ACTIVE, EWN_MODE_ACTOR, EWN_MODE_CLICK, EWN_MODE_WORKER };
typedef struct EwnMode {
    EwnModeInput input;
    uint64_t generation, activation;
    unsigned state;
    EwiActorLayout selected_layout;
    uint64_t selected_incarnation;
} EwnMode;

static SRWLOCK ewn_mode_lock = SRWLOCK_INIT;
static EwnMode ewn_mode;
static const uint32_t* (*ewn_resolve_binding)(void*, uint64_t, unsigned char);
static void (*ewn_consume_binding)(void*, uint64_t, float);

static int ewn_mode_input(uint32_t actor, EwnModeInput* input)
{
    Reader reader = {0};
    uintptr_t game;
    uint32_t lanes;
    reader.api = cand_api;
    reader.slot = -1;
    input->actor = actor;
    if (!valid_id(actor) ||
        !ewn_read(&game, ewn_game + 0x346d538, sizeof game) || !game ||
        !ewn_read(&input->root, ewn_select_input_cell, sizeof input->root) || !input->root ||
        !ewn_read(&input->actors, ewn_game + 0x3326d20, sizeof input->actors) || !input->actors ||
        !ewn_read(&lanes, input->actors + 0x70, sizeof lanes) ||
        !lookup(&reader, input->actors + 0xf8, actor, &input->lane) || input->lane >= lanes)
        return 0;
    input->parent = game + 0x24e340;
    return 1;
}

static int ewn_same_mode_input(const EwnModeInput* a, const EwnModeInput* b)
{
    return a->parent == b->parent && a->root == b->root && a->actors == b->actors &&
           a->actor == b->actor && a->lane == b->lane;
}

static void ewn_mode_withdraw(uint64_t generation, uint64_t activation)
{
    AcquireSRWLockExclusive(&ewn_mode_lock);
    if ((!generation || generation == ewn_mode.generation) &&
        (!activation || activation == ewn_mode.activation))
        ewn_mode.state = EWN_MODE_WITHDRAWN;
    ReleaseSRWLockExclusive(&ewn_mode_lock);
}

static void ewn_mode_publish(const EwnWorkerFrame* frame, uint64_t activation)
{
    EwnModeInput input;
    unsigned needed;
    AcquireSRWLockShared(&ewn_mode_lock);
    needed = ewn_mode.activation != activation || ewn_mode.generation != frame->generation;
    ReleaseSRWLockShared(&ewn_mode_lock);
    if (!needed || !ewn_mode_input(frame->axis, &input) ||
        input.parent != (uintptr_t)frame->owner)
        return;
    AcquireSRWLockExclusive(&ewn_mode_lock);
    if ((ewn_mode.activation != activation || ewn_mode.generation != frame->generation) &&
        (uint64_t)InterlockedCompareExchange64(&ewn_offer_generation, 0, 0) == frame->generation &&
        InterlockedCompareExchange(&ewn_key_state, 0, 0) != EWN_KEY_LOST)
        ewn_mode = (EwnMode){input, frame->generation, activation, EWN_MODE_ACTIVE,{0},0};
    ReleaseSRWLockExclusive(&ewn_mode_lock);
}

static unsigned ewn_mode_consume(uintptr_t root)
{
    const unsigned char* input = (const void*)root;
    const uint32_t* selected = ewn_resolve_binding((void*)root, UINT64_C(0xa00000000), 1);
    uint32_t count;
    unsigned consumed=0;
    if (!selected)
        return 0;
    memcpy(&count, input + 0xa7ae8, sizeof count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t* keys;
        memcpy(&keys, input + 0xa7ac8, sizeof keys);
        const uint64_t key = keys[i];
        const uint32_t* binding = ewn_resolve_binding((void*)root, key, 1);
        if (binding && !((*binding ^ *selected) & UINT32_C(0xfff000ff))) {
            ewn_consume_binding((void*)root, key, -1.0f);
            ++consumed;
        }
        memcpy(&count, input + 0xa7ae8, sizeof count);
    }
    return consumed;
}

static void ewn_mode_actor(uintptr_t actor_frame)
{
    EwnMode observed;
    EwnModeInput input;
    uint32_t actor, select;
    unsigned char root_select;
    uint64_t descriptors[2];
    uintptr_t current_root;
    EwiActorLayout layout,closing;
    EwnModeInput current;
    const uint64_t incarnation=cand_registry()->incarnation;
    int acquired = 0;
    unsigned consumed=0;
    AcquireSRWLockShared(&ewn_mode_lock);
    observed = ewn_mode;
    ReleaseSRWLockShared(&ewn_mode_lock);
    if (observed.state != EWN_MODE_ACTIVE || !actor_frame ||
        !ewn_read(&actor, actor_frame + 0x2c, sizeof actor) || actor != observed.input.actor ||
        !ewn_mode_input(actor, &input) || !ewn_same_mode_input(&observed.input, &input) ||
        !ewi_actor_layout(ewi_read_actor_code,NULL,ewn_game,ewn_game_size,&layout) ||
        input.lane>=layout.capacity ||
        !ewn_read(descriptors, input.actors + layout.flags + (uintptr_t)input.lane * 0x1238, sizeof descriptors) ||
        !ewn_read(&select, input.actors + layout.select + (uintptr_t)input.lane * 0xa7aec + 10*32, sizeof select) ||
        !ewn_read(&root_select, input.root + 0x328 + 10*32, sizeof root_select) ||
        !ewn_mode_input(actor,&current) || !ewn_same_mode_input(&input,&current) ||
        !ewi_actor_layout(ewi_read_actor_code,NULL,ewn_game,ewn_game_size,&closing) ||
        closing.flags!=layout.flags || closing.select!=layout.select || closing.capacity!=layout.capacity ||
        cand_registry()->incarnation!=incarnation)
        return;
    /* These are stock's published modes, written by Drop/Comms and Emote
     * arbitration. Equipment never sets or clears their descriptor words. */
    if ((descriptors[0] & (UINT64_C(1) << 16)) ||
        (descriptors[1] & ((UINT64_C(1) << 27) | (UINT64_C(1) << 40)))) {
        ewn_mode_withdraw(observed.generation, observed.activation);
        return;
    }
    if (!(select & 0x7fffffff) || !root_select ||
        !ewn_read(&current_root, ewn_select_input_cell, sizeof current_root) || current_root != input.root)
        return;
    AcquireSRWLockExclusive(&ewn_mode_lock);
    if (ewn_mode.state == EWN_MODE_ACTIVE && ewn_mode.generation == observed.generation &&
        ewn_mode.activation == observed.activation &&
        (uint64_t)InterlockedCompareExchange64(&ewn_offer_generation, 0, 0) == observed.generation &&
        InterlockedCompareExchange(&ewn_key_state, 0, 0) != EWN_KEY_LOST &&
        InterlockedCompareExchange(&pair_selection.ready, 0, 0) &&
        !InterlockedCompareExchange(&pair_selection.blocked, 0, 0)) {
        ewn_mode.selected_layout=layout;
        ewn_mode.selected_incarnation=incarnation;
        ewn_mode.state = EWN_MODE_ACTOR;
        acquired = 1;
    }
    ReleaseSRWLockExclusive(&ewn_mode_lock);
    if (!acquired)
        return;
    /* A stock winner can withdraw after acceptance. Preserve the native
     * fanout, but deliver no close input for that withdrawn activation. */
    __try {
        consumed=ewn_mode_consume(input.root);
    } __finally {
        AcquireSRWLockExclusive(&ewn_mode_lock);
        if (ewn_mode.generation == observed.generation && ewn_mode.activation == observed.activation &&
            ewn_mode.state == EWN_MODE_ACTOR)
            ewn_mode.state = AbnormalTermination() ? EWN_MODE_WITHDRAWN : consumed ? EWN_MODE_CLICK : EWN_MODE_ACTIVE;
        ReleaseSRWLockExclusive(&ewn_mode_lock);
    }
}

enum { EWN_SELECT_STOCK, EWN_SELECT_ACTOR_CLICK, EWN_SELECT_WAIT, EWN_SELECT_WORKER, EWN_SELECT_CANCEL };

static unsigned ewn_mode_select(const EwnWorkerFrame* frame, uint64_t activation)
{
    unsigned select = EWN_SELECT_STOCK;
    EwnModeInput accepted;
    EwiActorLayout selected={0},current;
    uint64_t incarnation=0;
    AcquireSRWLockExclusive(&ewn_mode_lock);
    if (ewn_mode.generation == frame->generation && ewn_mode.activation == activation) {
        if (ewn_mode.state == EWN_MODE_ACTIVE) {
            ewn_mode.state = EWN_MODE_WORKER;
            select = EWN_SELECT_WORKER;
        } else if (ewn_mode.state == EWN_MODE_CLICK) {
            accepted = ewn_mode.input;
            selected=ewn_mode.selected_layout;
            incarnation=ewn_mode.selected_incarnation;
            ewn_mode.state = EWN_MODE_WITHDRAWN;
            select = EWN_SELECT_ACTOR_CLICK;
        } else if (ewn_mode.state != EWN_MODE_WITHDRAWN) {
            select = EWN_SELECT_WAIT;
        } else {
            select = EWN_SELECT_CANCEL;
        }
    }
    ReleaseSRWLockExclusive(&ewn_mode_lock);
    if (select == EWN_SELECT_ACTOR_CLICK) {
        EwnModeInput input;
        if (!ewn_mode_input(frame->axis, &input) || !ewn_same_mode_input(&input, &accepted) ||
            !ewi_actor_layout(ewi_read_actor_code,NULL,ewn_game,ewn_game_size,&current) ||
            current.flags!=selected.flags || current.select!=selected.select ||
            current.capacity!=selected.capacity || cand_registry()->incarnation!=incarnation)
            select = EWN_SELECT_CANCEL;
    }
    return select;
}

static int ewn_mode_release_allowed(uint64_t generation, uint64_t activation)
{
    int allowed;
    AcquireSRWLockShared(&ewn_mode_lock);
    allowed = ewn_mode.generation != generation || ewn_mode.activation != activation ||
        ewn_mode.state != EWN_MODE_WITHDRAWN;
    ReleaseSRWLockShared(&ewn_mode_lock);
    return allowed;
}

static void ewn_mode_select_return(uint64_t generation, uint64_t activation)
{
    AcquireSRWLockExclusive(&ewn_mode_lock);
    if (ewn_mode.generation == generation && ewn_mode.activation == activation &&
        ewn_mode.state == EWN_MODE_WORKER)
        ewn_mode.state = EWN_MODE_ACTIVE;
    ReleaseSRWLockExclusive(&ewn_mode_lock);
}
