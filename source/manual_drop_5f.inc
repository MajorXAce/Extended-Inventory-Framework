/* Utility row drop through the stock default action 5F, event zero only.
 * Call-site bodies for the isolated HOST build. A module adapter must supply
 * the original actor, resolved native row and exact caller/continuations. */
enum ManualDropRoute { MANUAL_DROP_NATIVE, MANUAL_DROP_EXTRA, MANUAL_DROP_CANCEL };
typedef struct ManualDropFrame {
    void* manager;
    uintptr_t row;
    uint32_t owner, selected, mode, sector;
} ManualDropFrame;

typedef struct ManualDropSubject {
    ManualDropFrame frame;
    InventorySlotHandle handle;
    uint64_t registration;
    uint32_t entity;
} ManualDropSubject;

typedef struct ManualDropScope {
    ManualDropSubject subject;
    unsigned funnel_entered, funnel_running, application_seen, release_returned;
} ManualDropScope;

static __declspec(thread) ManualDropScope* manual_drop_scope;


/* Query the current owning registration, using the native selector to choose
 * one configured slot. A row names an owned item, so it may be held or stowed. */
static int manual_drop_capture(const ManualDropFrame* frame, PairSelectionMember** output,
                               ManualDropSubject* subject, ExtraPlatformCapture* capture)
{
    InventoryMemberQuery query;
    InventoryMemberResult result = {0};
    PairSelectionMember* member = pair_selector(frame->selected);
    if (InterlockedCompareExchange(&cand.snapshot_pending,0,0) ||
        !member || !pair_session_current() ||
        !pair_capture(member, capture) || !capture->interaction_admissible ||
        capture->inventory.avatar != frame->owner ||
        capture->inventory.row_address != frame->row ||
        capture->evidence.owner.binding.manager != (uintptr_t)frame->manager)
        return 0;
    query = (InventoryMemberQuery){IMR_OWNED, frame->owner, frame->selected, capture->inventory.held,
                                   GetCurrentThreadId(), 1, pair_selection.epoch};
    if (imr_lookup(cand_registry(), &query, &member->pickup->registered,
                   &capture->evidence, &result) != IMR_MEMBER)
        return 0;
    *output = member;
    *subject = (ManualDropSubject){.frame = *frame, .handle = result.handle,
        .registration = result.member_registration, .entity = result.member};
    return 1;
}

/* Insert after the real 9AE6E0 actor/row lookup at 9AE784. A valid extra
 * continues at 9AE865, missing the physical slot-3 release and its +8 clear.
 * An invalid one exits through the native no-application epilogue. */
static enum ManualDropRoute manual_drop_application(
    const ManualDropFrame* applied, EraReleaseFn release)
{
    ManualDropScope* scope = manual_drop_scope;
    PairSelectionMember* member;
    ManualDropSubject current = {0};
    ExtraPlatformCapture capture = {0};
    PshDeparture departure = {0};
    unsigned index;

    if (!scope || !scope->funnel_running || applied->owner != scope->subject.frame.owner)
        return MANUAL_DROP_NATIVE;
    if (applied->selected != scope->subject.frame.selected || !release || scope->application_seen)
        return MANUAL_DROP_CANCEL;
    scope->application_seen = 1;
    if (!manual_drop_capture(applied, &member, &current, &capture) ||
        !imr_handle_equal(scope->subject.handle, current.handle) ||
        scope->subject.registration != current.registration || scope->subject.entity != current.entity)
        return MANUAL_DROP_CANCEL;

    index = (unsigned)(member - pair_selection.members);
    if (psh_departures[index].used)
        return MANUAL_DROP_CANCEL;
    {
        Reader reader = {0};
        reader.api = member->pickup->runtime.api;
        reader.slot = -1;
        if (!extra_member_capture(extra_platform_read, &reader, capture.evidence.member.session,
                capture.evidence.member.registry, capture.inventory.roots[4], current.entity,
                member->pickup->runtime.platform.resource, &departure.expected))
            return MANUAL_DROP_CANCEL;
    }
    if (!entity_instance_equal(&capture.evidence.member, &departure.expected.instance) ||
        capture.evidence.parent != departure.expected.parent || !pair_member_current(member) ||
        !imr_handle_equal(current.handle, member->pickup->registered))
        return MANUAL_DROP_CANCEL;
    departure.used = 1;
    departure.manual = 1;
    departure.member = member;
    departure.handle = current.handle;
    departure.registration = current.registration;
    departure.owner = applied->owner;
    departure.entity = current.entity;
    departure.before = capture.evidence.owner;
    departure.inventory_manager = capture.inventory.roots[2];
    departure.record = capture.action.action.record;
    psh_departures[index] = departure; /* entered effect owns this observation, including unwind */
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
    if(capture.inventory.held==current.entity)
        recovery_departure_arm(applied->owner,member->pickup->selector,current.entity,departure.record);
#endif
    pair_native_before_effect();
    release(applied->manager, applied->owner, current.entity, 0, NULL, 1);
    scope->release_returned = 1;
    return MANUAL_DROP_EXTRA;
}

/* A95FE6 stock comparison stays in place for committed or ordinary calls.
 * An extra rejected after funnel entry reaches the native no-survivor exit. */
static int manual_drop_survivor_allowed(uint32_t owner, uint32_t selector)
{
    const ManualDropScope* scope = manual_drop_scope;
    return !scope || !scope->funnel_running || owner != scope->subject.frame.owner ||
           (selector == scope->subject.frame.selected && scope->release_returned);
}


