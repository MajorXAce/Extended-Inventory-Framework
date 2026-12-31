/* EIF-SLOT-TABLE-026 step 1, the parts that read the game. Two separate switches:
 *
 *   EIF_SLOT_SHADOW          fill the table beside today's records and compare the two at every lookup. Log only:
 *                            no lookup answer changes. Leave it out of release builds.
 *   EIF_SLOT_FREE_DESTROYED  when a carried item is destroyed in a way EIF did not see, record the departure so the
 *                            existing owner tick frees that slot (was EIF-LOST-UTILITY-RECOVERY-032). This one
 *                            changes behavior.
 *
 * The table itself is always kept: it answers the game's slot lookup (slot_get.inc). It and both switches use one hook
 * on DestroyEntity, by name, with the original always called once. */
#ifndef EIF_CARRIED_SHADOW_INC
#define EIF_CARRIED_SHADOW_INC
#include "carried_store.inc"

typedef void (*CtDestroy)(void* world, void* record, uint8_t forced);
static CtDestroy ct_destroy_original;
static unsigned ct_installed;

static volatile LONG ct_off_destroy;

#ifdef EIF_SLOT_SHADOW
static unsigned ct_count[CT_KINDS], ct_parent_mismatch;
static volatile LONG ct_off_lookup;
static uint64_t ct_reported_at, ct_reported_total;
enum { CT_LINES = 6 };                          /* per kind */

static void ct_summary(int now_anyway)
{
    const uint64_t now = GetTickCount64();
    uint64_t total = ct_parent_mismatch + ct_full + ct_cleared +
        (uint64_t)ct_off_lookup + (uint64_t)ct_off_destroy;
    for (unsigned i = 0; i < CT_KINDS; ++i) total += ct_count[i];
    if (total == ct_reported_total || (!now_anyway && now - ct_reported_at < 30000)) return;
    ct_reported_at = now;
    ct_reported_total = total;
    cand_log("SLOT-TABLE summary agree=%u agree_none=%u refused_has_item=%u MISSING=%u DIFFERENT=%u parent_mismatch=%u full=%u cleared=%u off_thread_lookup=%ld off_thread_destroy=%ld",
        ct_count[CT_AGREE], ct_count[CT_AGREE_NONE], ct_count[CT_REFUSED_HAS_ITEM], ct_count[CT_MISSING],
        ct_count[CT_DIFFERENT], ct_parent_mismatch, ct_full, ct_cleared, ct_off_lookup, ct_off_destroy);
}

/* The entry's item if it exists, is on that character and is in none of the game's own five slots; else 0. */
static uint32_t ct_counted(const CtEntry* entry, const ExtraSlotEvidence* current, int drawing)
{
    Reader reader = {0};
    EntityInstance now;
    ExtraMemberObservation seen = {0};
    uintptr_t wieldables = 0;
    if (!entry) return 0;
    reader.api = cand_api;
    reader.slot = -1;
    if (!entity_instance_capture(extra_platform_read, &reader, ct_table.session, entry->registry, entry->item, &now) ||
        now.generation != entry->generation) return 0;
    if (!get_ptr(&reader, cand_session.runtime.platform.game + 0x3326dc0, &wieldables) ||
        !extra_member_capture(extra_platform_read, &reader, ct_table.session, entry->registry, wieldables,
                              entry->item, entry->resource, &seen)) return 0;
    if (seen.parent != entry->character) {
        if (++ct_parent_mismatch <= CT_LINES)
            cand_log("SLOT-TABLE parent-mismatch character=%x slot=%u item=%x parent=%x drawing=%d",
                     entry->character, entry->slot, entry->item, seen.parent, drawing);
        return 0;
    }
    if (current && current->owner.binding.owner == entry->character) {
        static const unsigned native[6] = {0, 4, 8, 12, 16, 24};
        for (unsigned i = 0; i < 6; ++i)
            if (binding_u32(current->owner.row + native[i]) == entry->item) return 0;
    }
    return entry->item;
}

/* Why today's records refused, in the order imr_lookup_registry asks. */
static const char* ct_refusal(const InventoryMembershipRegistry* registry, const InventoryMemberQuery* query,
    const InventorySlotHandle* expected, const ExtraSlotEvidence* current)
{
    if (!registry) return "no_records";
    if (registry->retired) return "retired";
    if (!query->session_ready || query->session != registry->session) return "session";
    if (query->owner != registry->owner.binding.owner) return "other_owner";
    if (!imr_same_owner(registry, current)) return "owner_changed";
    if (query->use != IMR_OWNED && query->use != IMR_SELECTED) return "use";
    for (unsigned i = 0; i < IMR_CAPACITY; ++i) {
        const InventoryRegistryEntry* item = &registry->entries[i];
        if (!item->used || item->selector != query->selector) continue;
        if (expected && (expected->serial != item->serial || expected->index != i)) return "stale_handle";
        if (item->state->registration != item->registration) return "registration";
        if (!extra_slot_current(item->state, current)) return "member_changed";
        if (query->use == IMR_SELECTED && item->transition->active) return "draw_active";
        if (query->use == IMR_SELECTED && binding_u32(current->owner.row + 28) != query->selector)
            return "not_selected";
        if (query->use == IMR_SELECTED && query->held != current->member.entity) return "not_held";
        return "other";
    }
    return "no_record";
}

void ct_shadow_lookup(const InventoryMembershipRegistry* registry, const InventoryMemberQuery* query,
    const InventorySlotHandle* expected, const ExtraSlotEvidence* current, unsigned answer,
    const InventoryMemberResult* output, const char* file, int line)
{
    static const char* const names[CT_KINDS] = {"agree", "agree-none", "refused-has-item", "MISSING", "DIFFERENT"};
    if (!query || query->selector < IMR_FIRST_EXTRA_SELECTOR) return;
    if (GetCurrentThreadId() != cand_session.thread) {
        InterlockedIncrement(&ct_off_lookup);
        return;
    }
    ct_session(&ct_table, cand_session.epoch_cell);
    const CtEntry* entry = ct_find(&ct_table, query->owner, query->selector);
    int drawing = 0;
    if (registry)
        for (unsigned i = 0; i < IMR_CAPACITY; ++i)
            if (registry->entries[i].used && registry->entries[i].selector == query->selector)
                drawing = registry->entries[i].transition->active;
    const int answered = answer == IMR_MEMBER && output;
    const uint32_t record_item = answered ? output->member : 0;
    const uint32_t table_item = ct_counted(entry, current, drawing);
    const CtKind kind = ct_classify(answered, record_item, table_item);
    if (++ct_count[kind] <= CT_LINES && kind >= CT_REFUSED_HAS_ITEM) {
        const char* leaf = strrchr(file, '\\');
        cand_log("SLOT-TABLE %s character=%x slot=%u records=%x table=%x reason=%s at=%s:%d",
                 names[kind], query->owner, query->selector, record_item, table_item,
                 answered ? "-" : ct_refusal(registry, query, expected, current), leaf ? leaf + 1 : file, line);
    }
    ct_summary(0);
}

#endif /* EIF_SLOT_SHADOW */

#if defined(EIF_SLOT_FREE_DESTROYED) && !defined(EIF_SLOT_TABLE_A_LOCAL)
static void ct_legacy_local_retire(const PshDeparture* departure,uint32_t selector)
{
    if (ct_table.session != departure->handle.session || ct_table.session != cand_session.epoch_cell) return;

    const EntityInstance* member = &departure->expected.instance;
    CtEntry* row = ct_find(&ct_table, departure->owner, selector);
    if (!row || row->registration != departure->registration || row->serial != departure->handle.serial ||
        row->item != member->entity || row->registry != member->registry || row->generation != member->generation ||
        row->resource != binding_u64(departure->expected.descriptor)) return;
    memset(row, 0, sizeof *row);
    ++ct_cleared;
}
#endif

#ifdef EIF_SLOT_FREE_DESTROYED
#ifndef EIF_DEATH_DROP
#error EIF_SLOT_FREE_DESTROYED uses the departure record built with EIF_DEATH_DROP
#endif
typedef struct CtLost {
    PshDeparture departure;
    unsigned index;
    int armed;
} CtLost;

/* Read the departure while the item still exists. Today's records only: the table is not consulted. */
static void ct_lost_before(uint32_t id, CtLost* lost)
{
    const InventoryMembershipRegistry* registry = cand_registry();
    PairSelectionMember* items[IMR_CAPACITY];
    if (!registry) return;
    const uint32_t body = registry->owner.binding.owner;
    const unsigned count = ddr_items_of(body, registry->owner.binding.manager, items);
    for (unsigned i = 0; i < count; ++i) {
        const EntityInstance* member = &items[i]->pickup->runtime.extra.evidence.member;
        const unsigned index = (unsigned)(items[i] - pair_selection.members);
        if (member->entity != id || psh_departures[index].used) continue;   /* a path that saw it already */
        if (ddr_departure(items[i], body, registry->owner.binding.manager, &lost->departure) ||
            !lost->departure.used) return;
        lost->index = index;
        lost->armed = 1;
        return;
    }
}

static void ct_lost_after(const CtLost* lost)
{
    if (!lost->armed || psh_departures[lost->index].used) return;
    const PairSelectionMember* member = &pair_selection.members[lost->index];
    if (member != lost->departure.member || !member->pickup ||
        !imr_handle_equal(member->pickup->registered, lost->departure.handle)) return;

    PshDeparture* observation = &psh_destroy_observations[lost->index];
    if (observation->used && imr_handle_equal(observation->handle, lost->departure.handle)) return;

    *observation = lost->departure;
    observation->from_destroy = 1;
    cand_log("SLOT-LOST observation queued item=%x", observation->entity);
}
#endif /* EIF_SLOT_FREE_DESTROYED */

static void ct_destroy_detour(void* world, void* record, uint8_t forced)
{
    uint32_t id = 0;
    __try { if (record) id = *(const uint32_t*)((const char*)record + 8); }
    __except (EXCEPTION_EXECUTE_HANDLER) { id = 0; }
    if (id && cand_session.thread && GetCurrentThreadId() != cand_session.thread) {
        InterlockedIncrement(&ct_off_destroy);
        id = 0;                                     /* counted, otherwise left alone */
    }
#ifdef EIF_SLOT_FREE_DESTROYED
    CtLost lost = {0};
    if (id) {
        __try { ct_lost_before(id, &lost); }
        __except (EXCEPTION_EXECUTE_HANDLER) { lost.armed = 0; cand_log("SLOT-LOST fault=%08lx", GetExceptionCode()); }
    }
#endif
    Reader reader = {0};
    EntityInstance before = {0}, after = {0};
    int tracked = 0;
    reader.api = cand_api;
    reader.slot = -1;
    if (id && ct_table.session == cand_session.epoch_cell && ct_tracks(&ct_table, id)
#ifdef EIF_SLOT_FREE_DESTROYED
        && !lost.armed /* the captured local item retires through its exact owner drain */
#endif
    )
        for (unsigned i = 0; i < CT_CAPACITY && !tracked; ++i)
            if (ct_table.entries[i].character)
                tracked = entity_instance_capture(extra_platform_read, &reader, ct_table.session,
                    ct_table.entries[i].registry, id, &before);
    ct_destroy_original(world, record, forced);
    /* Clear only if it is really gone: DestroyEntity has exits that destroy nothing. */
    if (tracked && (!entity_instance_capture(extra_platform_read, &reader, before.session, before.registry, id,
                                             &after) || after.generation != before.generation)) {
        const unsigned cleared = ct_forget(&ct_table, id);
        ct_cleared += cleared;
        cand_log("SLOT-TABLE destroyed id=%x cleared=%u", id, cleared);
#ifdef EIF_SLOT_SHADOW
        ct_summary(1);
#endif
    }
#ifdef EIF_SLOT_FREE_DESTROYED
    __try { ct_lost_after(&lost); }
    __except (EXCEPTION_EXECUTE_HANDLER) { cand_log("SLOT-LOST fault=%08lx", GetExceptionCode()); }
#endif
}

/* From GAME_LOADED. Refused: no table clearing and no freeing; everything else is as before. */
static void ct_install(void)
{
    if (ct_installed) return;
    if (cand_api->size < offsetof(HfApi, hook_function) + sizeof cand_api->hook_function || !cand_api->hook_function ||
        cand_api->hook_function(cand_mod, "DestroyEntity", (void*)ct_destroy_detour,
                                (void**)&ct_destroy_original, 0)) {
        cand_log("SLOT-TABLE install=REFUSED");
        return;
    }
    ct_installed = 1;
    cand_log("SLOT-TABLE install=HOOKED shadow=%d free_destroyed=%d",
#ifdef EIF_SLOT_SHADOW
             1,
#else
             0,
#endif
#ifdef EIF_SLOT_FREE_DESTROYED
             1
#else
             0
#endif
    );
}
#endif
