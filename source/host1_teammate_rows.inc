/* One row-based ownership decision shared by the inventory bridges.
 *
 * Native replicates a teammate's draw and return with the real selector (9),
 * then runs the same selection code this PC uses for its own player. The local
 * pair tables only describe the local player, so before MP022 a teammate's row
 * was refused (B7D864 skips the native draw) or given no member.
 *
 * Teammate row + usable channel entry: supply that member and take the same
 * extra continuation the local player takes. Teammate row otherwise: original
 * code (every indexed table except LABEL has its own range check). A teammate
 * row never sets the local provider stop, because nothing about it is local
 * state. Anything that cannot be proven to be a teammate's row keeps the
 * existing local decision, including its refusals and stop.
 *
 * Included from host1_acquisition_native.inc. Bridges may run on any native
 * thread and must not log: receipts are copied and flushed from ac_tick. */

/* Native frame operands per bridge. Returns 0 if the site has no usable row. */
static int ac_bridge_operands(unsigned kind, const ExtraRegisterFrame* frame, Reader* reader,
    uintptr_t manager, uint64_t rows, uint64_t* row, uint32_t* selector)
{
    const uint64_t* g = frame->gpr;
    uint64_t base = 0, offset = 0;
    switch (kind) {
    case XR_OUT:
        *row = g[XR_R15]; *selector = (uint32_t)g[XR_RDX];
        return g[XR_R13] == manager;
    case XR_IN:
        base = g[XR_RDX]; offset = g[XR_RCX]; *selector = (uint32_t)g[XR_RBP];
        if (g[XR_R13] != manager) return 0;
        break;
    case XR_LABEL:
        *row = g[XR_R15]; *selector = (uint32_t)g[XR_RBP];
        return g[XR_R13] == manager;
    case XR_APPLY_CURRENT:
        base = g[XR_R12]; offset = g[XR_R8]; *selector = (uint32_t)g[XR_R15];
        if (g[XR_R13] != manager || base != rows) return 0;
        break;
    case XR_APPLY_REQUESTED:
        base = rows; offset = g[XR_RDX]; *selector = (uint32_t)g[XR_RBP];
        if (g[XR_R13] != manager) return 0;
        break;
    case XR_DESIRED:
        *row = g[XR_R10]; *selector = (uint32_t)g[XR_RBP];
        return 1;
    case XR_PENDING:
        base = rows; offset = g[XR_RDX]; *selector = (uint32_t)g[XR_RCX];
        if (g[XR_RDI] != manager) return 0;
        break;
    case XR_ACTION: case XR_CURRENT:
        /* No selector register yet: the site is about to read row+1C. */
        if (kind == XR_ACTION) {
            if (g[XR_RDX] > UINT64_MAX / 8) return 0;
            offset = g[XR_RDX] * 8;
        }
        if (g[XR_R8] > UINT64_MAX - offset) return 0;
        *row = g[XR_R8] + offset;
        return *row >= rows && get(reader, (uintptr_t)*row + 28, selector, 4);
    default:
        return 0;
    }
    if (base > UINT64_MAX - offset) return 0;
    *row = base + offset;
    return 1;
}

/* Prove that this invocation concerns another player's row, and whose. */
static int ac_teammate_resolve(unsigned kind, const ExtraRegisterFrame* frame,
    uint32_t* actor, uint32_t* selector, uint64_t* row)
{
    Reader reader = {0};
    SnapshotBinding binding = {0};
    uintptr_t manager = 0, descriptor = 0;
    unsigned char arrays[24];
    uint64_t index;
    const uint32_t local = (uint32_t)InterlockedCompareExchange(&cand.registered_owner, 0, 0);
    const int has_actor = kind == XR_OUT || kind == XR_IN || kind == XR_LABEL ||
        kind == XR_APPLY_CURRENT || kind == XR_APPLY_REQUESTED;
    /* The local player's own calls leave before any new read. */
    if (has_actor && (uint32_t)frame->gpr[XR_RBX] == local) return 0;
    if (!h1_game || cand_api->size < offsetof(HfApi, is_authority) + sizeof cand_api->is_authority ||
        !cand_api->is_authority) return 0;
    reader.api = cand_api;
    reader.slot = -1;
    if (!get_ptr(&reader, h1_game + 0x3326738, &manager) ||
        !get(&reader, manager + 0x40, arrays, sizeof arrays)) return 0;
    const uint64_t descriptors = binding_u64(arrays), rows = binding_u64(arrays + 16);
    if (!ac_bridge_operands(kind, frame, &reader, manager, rows, row, selector)) return 0;
    if (*row < rows || (*row - rows) % 48) return 0;
    index = (*row - rows) / 48;
    if (index >= 4096 || !get_ptr(&reader, (uintptr_t)(descriptors + index * 8), &descriptor) ||
        !get(&reader, descriptor + 8, actor, 4) || !valid_id(*actor)) return 0;
    /* The row's own descriptor names the player; the table must agree. */
    if (!snapshot_binding_resolve(extra_platform_read, &reader, manager, *actor, &binding) ||
        binding.row != *row || binding.descriptor != descriptor) return 0;
    if (has_actor && (uint32_t)frame->gpr[XR_RBX] != *actor) return 0;
    /* SDK authority 0 is a resolved replica; -1 supplies no proof. */
    return *actor != local && cand_api->is_authority(cand_mod, *actor) == 0 &&
        (uint32_t)InterlockedCompareExchange(&cand.registered_owner, 0, 0) == local;
}

/* The entry as of this call, for this character and selector. A releasing item cannot be drawn again but stays
 * the outgoing item until native detach is confirmed. */
static AcTeamSlot ac_team_snapshot(uint32_t actor, uint32_t selector)
{
    AcTeamSlot found = {0};
    AcquireSRWLockShared(&ac_lock);
    for (unsigned i = 0; i < AC_ITEMS; ++i)
        if (ac_team[i].phase != AC_SLOT_EMPTY && ac_team[i].actor.entity == actor &&
            ac_team[i].selector == selector) found = ac_team[i];
    ReleaseSRWLockShared(&ac_lock);
    return found;
}

static int ac_team_usable(const AcTeamSlot* slot, unsigned kind, uint32_t actor, uint32_t selector)
{
    Reader reader = {0};
    uintptr_t registry = 0;
    EntityInstance now_actor, now_member;
    if (slot->phase == AC_SLOT_EMPTY || cand.stopped || slot->selector != selector ||
        slot->actor.entity != actor || slot->actor.session != cand_session.epoch_cell) return 0;
    if (slot->phase == AC_SLOT_RELEASING && kind != XR_OUT && kind != XR_APPLY_CURRENT) return 0;
    reader.api = cand_api;
    reader.slot = -1;
    /* A reused entity id is a different item: compare lifetimes, not ids. */
    return h3_exe && get_ptr(&reader, h3_exe + 0x1b135b8, &registry) &&
        entity_instance_capture(h3_read, &reader, slot->actor.session, registry, actor, &now_actor) &&
        entity_instance_same_lifetime(&now_actor, &slot->actor) &&
        entity_instance_capture(h3_read, &reader, slot->member.session, registry,
                                slot->member.entity, &now_member) &&
        entity_instance_same_lifetime(&now_member, &slot->member);
}

#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
static void sor_flush(void);
static void sor_prepare(unsigned,ExtraRegisterFrame*,uint32_t,uint32_t,uint64_t,
                        unsigned,uint32_t,unsigned*,uint32_t*);
#endif

/* One receipt per teammate bridge decision, copied without logging. Calls that
 * involve an extra item get the large budget so ordinary teammate swaps cannot
 * use it up before the test item is drawn. */
enum { AC_TEAM_EXTRA_RECEIPTS = 96, AC_TEAM_STOCK_RECEIPTS = 8 };
typedef struct AcTeamReceipt {
    volatile LONG ready;
    LONG ordinal, guard;
    uint64_t time, row, serial;
    uint32_t kind, actor, selector, phase, member, held, held_read, result;
} AcTeamReceipt;
static AcTeamReceipt ac_team_receipts[AC_TEAM_EXTRA_RECEIPTS + AC_TEAM_STOCK_RECEIPTS];
static volatile LONG ac_team_used[2], ac_team_ordinal;

static void ac_team_record(unsigned kind, uint32_t actor, uint32_t selector, uint64_t row,
    const AcTeamSlot* slot, uint32_t member, unsigned result)
{
    const unsigned extra = selector >= AC_MIN_SELECTOR ||
        (slot->phase != AC_SLOT_EMPTY && slot->actor.entity == actor);
    const LONG limit = extra ? AC_TEAM_EXTRA_RECEIPTS : AC_TEAM_STOCK_RECEIPTS;
    uint32_t stock = 0, held = 0;
    if (InterlockedCompareExchange(&ac_team_used[extra], 0, 0) >= limit) return;
    const LONG index = InterlockedIncrement(&ac_team_used[extra]) - 1;
    if (index >= limit) return;
    AcTeamReceipt* r = &ac_team_receipts[(extra ? 0 : AC_TEAM_EXTRA_RECEIPTS) + index];
    r->held_read = (uint32_t)h1_stock(actor, &stock, &held);
    r->held = held;
    r->ordinal = InterlockedIncrement(&ac_team_ordinal);
    r->time = GetTickCount64();
    r->guard = InterlockedCompareExchange(&cand.bridge_failed, 0, 0);
    r->row = row;
    r->serial = slot->serial;
    r->phase = slot->phase;
    r->kind = kind;
    r->actor = actor;
    r->selector = selector;
    r->member = member;
    r->result = result;
    InterlockedExchange(&r->ready, 1);
}

static void ac_team_flush(void)
{
#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
    sor_flush();
#endif
    static const char* const bridges[XR_BRIDGE_COUNT] = {"outgoing", "incoming", "label",
        "action", "desired", "current", "pending", "apply-current", "apply-requested"};
    static const char* const routes[] = {"original", "extra", "skip"};
    for (unsigned i = 0; i < AC_TEAM_EXTRA_RECEIPTS + AC_TEAM_STOCK_RECEIPTS; ++i) {
        AcTeamReceipt* r = &ac_team_receipts[i];
        if (InterlockedCompareExchange(&r->ready, 2, 1) != 1) continue;
        cand_log("EIF22 teammate ordinal=%ld time=%llu bridge=%s actor=%x row=%llx selector=%u phase=%u serial=%llu member=%x held=%u/%x route=%s guard=%ld",
            r->ordinal, (unsigned long long)r->time, bridges[r->kind], r->actor,
            (unsigned long long)r->row, r->selector, r->phase, (unsigned long long)r->serial,
            r->member, r->held_read, r->held, routes[r->result], r->guard);
    }
}

/* 1 = a teammate's row: *result is final for this call. */
static int ac_teammate_prepare(unsigned kind, ExtraRegisterFrame* frame,
                               unsigned* result, unsigned* no_stop)
{
    uint32_t actor = 0, selector = 0, member = 0;
    uint64_t row = 0;
    if (!frame || kind >= XR_BRIDGE_COUNT ||
        !ac_teammate_resolve(kind, frame, &actor, &selector, &row)) return 0;
    const AcTeamSlot slot = ac_team_snapshot(actor, selector);
#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
    const uint32_t raw_removal = (uint32_t)frame->gpr[XR_RDI];
#endif
    *result = XR_NATIVE;
    if (selector >= AC_MIN_SELECTOR && kind == XR_LABEL) {
        /* The one unguarded table: skip the label, without a stop. */
        *result = XR_REFUSE;
        *no_stop = 1;
    } else if (selector >= AC_MIN_SELECTOR &&
               (kind == XR_OUT || kind == XR_IN || kind == XR_APPLY_CURRENT ||
                kind == XR_APPLY_REQUESTED) &&
               ac_team_usable(&slot, kind, actor, selector)) {
        /* The same registers extra_runtime_query writes for a local member. */
        member = slot.member.entity;
        if (kind == XR_OUT) frame->gpr[XR_RDI] = member;
        else if (kind == XR_IN) { frame->gpr[XR_RDI] = member; frame->gpr[XR_RDX] = row; }
        else if (kind == XR_APPLY_CURRENT) { frame->gpr[XR_R8] = row; frame->gpr[XR_RCX] = member; }
        else frame->gpr[XR_RDX] = member;
        *result = XR_EXTRA;
    }
#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
    sor_prepare(kind, frame, actor, selector, row, slot.phase, raw_removal, result, &member);
#endif
    ac_team_record(kind, actor, selector, row, &slot, member, *result);
    return 1;
}
