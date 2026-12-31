/* The one added-slot table: who holds what in slots 9 and up, keyed by (character, slot). EIF-SLOT-TABLE-026 with
 * EIF-MULTIPLAYER-022.
 *
 * Two writers: this PC's own items (stored at registration) and other players' items (stored when this PC attaches
 * them). Two readers: the game's slot lookup (slot_get.inc) and the join sync's held item (join_held.inc). Nothing is
 * remembered as true: a reader checks the entry against the game each time.
 *
 * Cleared: everything when the mission or session epoch changes; an entry when DestroyEntity removes its item or
 * character (carried_shadow.inc); other players' entries when the channel starts over. */
#ifndef EIF_CARRIED_STORE_INC
#define EIF_CARRIED_STORE_INC
#include "carried_table.h"

static CtTable ct_table;                        /* owner thread */
static uintptr_t ct_game;                       /* set by whichever reader installs */
static unsigned ct_full, ct_cleared;

/* 1 = the item still exists and is on the entry's character. */
static int ct_live(Reader* reader, const CtEntry* entry)
{
    EntityInstance now;
    ExtraMemberObservation seen = {0};
    uintptr_t wieldables = 0;
    return entity_instance_capture(extra_platform_read, reader, ct_table.session, entry->registry, entry->item, &now) &&
        now.generation == entry->generation && get_ptr(reader, ct_game + 0x3326dc0, &wieldables) &&
        extra_member_capture(extra_platform_read, reader, ct_table.session, entry->registry, wieldables, entry->item,
                             entry->resource, &seen) && seen.parent == entry->character;
}

#ifdef EIF_SLOT_TABLE_A_LOCAL
/* The independent legacy/peer writer cannot replace a committed local row. */
static int ct_local_conflict(const CtEntry* entry)
{
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        const CtEntry* local = &ct_table.entries[i];
        if (local->incarnation && (local->item == entry->item ||
            (local->character == entry->character && local->slot == entry->slot))) return 1;
    }
    return 0;
}
#endif

#if defined(EIF_SLOT_TABLE_A_LOCAL) && defined(EIF_JOIN_HELD) && \
    defined(EIF_HOST1_PUBLICATION_FIX) && defined(EIF_HOST1_ACQUISITION_CHANNEL)
/* Reuse the backing field for peers only after an exact attached publication
 * closes on mapping loss. Open and releasing publications leave it zero. */
static int ct_same_closed_peer(const CtEntry* row, const CtEntry* saved)
{
    return row && !row->registration && !row->incarnation &&
        row->character == saved->character && row->slot == saved->slot &&
        row->item == saved->item && row->generation == saved->generation &&
        row->registry == saved->registry && row->generations == saved->generations &&
        row->resource == saved->resource && row->serial == saved->serial;
}

static void ct_mark_closed_peer(const EntityInstance* owner, uint32_t slot, const EntityInstance* member,
                                uint64_t resource, uint64_t serial)
{
    if (!serial || !owner->session || owner->session != member->session ||
        owner->session != ct_table.session || owner->session != cand_session.epoch_cell ||
        !member->generations || owner->registry != member->registry ||
        GetCurrentThreadId() != cand_session.thread) return;

    const CtEntry published = {
        .character = owner->entity, .slot = slot, .item = member->entity, .generation = member->generation,
        .registry = member->registry, .resource = resource, .serial = serial
    };
    CtEntry* row = ct_find(&ct_table, owner->entity, slot);
    if (ct_same_closed_peer(row, &published)) row->generations = member->generations;
}

static int ct_closed_generation_replaced(const CtEntry* saved)
{
    const uintptr_t exe = h3_exe; /* Same startup-qualified executable as the peer attach sample. */
    const uint32_t index = saved->item & 0x3fffff;
    Reader reader = {0};
    reader.api = cand_api;
    reader.slot = -1;
    uintptr_t registry = 0, closing = 0;
    unsigned char first[16], last[16], generation, again;

    if (!exe || !get_ptr(&reader, exe + 0x1b135b8, &registry) || registry != saved->registry ||
        !binding_address(registry, 0x90) || !get(&reader, registry + 0x80, first, sizeof first)) return 0;
    const uint32_t capacity = binding_u32(first);
    const uint64_t backing = binding_u64(first + 8);
    if (!capacity || capacity > 0x400000 || index >= capacity || backing != saved->generations ||
        !binding_address(backing, capacity) || ((saved->item >> 22) & 0xff) != saved->generation) return 0;

    return get(&reader, (uintptr_t)backing + index, &generation, 1) &&
        get(&reader, registry + 0x80, last, sizeof last) && !memcmp(first, last, sizeof first) &&
        get(&reader, (uintptr_t)backing + index, &again, 1) && again == generation &&
        get_ptr(&reader, exe + 0x1b135b8, &closing) && closing == registry && h3_exe == exe &&
        generation != saved->generation;
}

static int ct_reclaim_closed_peer(const CtEntry* incoming)
{
    const uint64_t session = ct_table.session;
    if (!session || session != cand_session.epoch_cell || GetCurrentThreadId() != cand_session.thread) return 0;
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        const CtEntry saved = ct_table.entries[i];
        if (!saved.character || !saved.item || !saved.serial || !saved.generations ||
            saved.registration || saved.incarnation || !ct_closed_generation_replaced(&saved)) continue;

        if (session != ct_table.session || session != cand_session.epoch_cell ||
            GetCurrentThreadId() != cand_session.thread) return 0;
        CtEntry* row = ct_find(&ct_table, saved.character, saved.slot);
        if (!ct_same_closed_peer(row, &saved)) continue;
        if (ct_local_conflict(incoming)) return 0;
        memset(row, 0, sizeof *row);
        ++ct_cleared;
        return 1;
    }
    return 0;
}
#endif

static int ct_put(const CtEntry* entry)
{
    ct_session(&ct_table, cand_session.epoch_cell);
#ifdef EIF_SLOT_TABLE_A_LOCAL
    if (ct_local_conflict(entry)) return 0;
#endif
    if (ct_store(&ct_table, entry)) return 1;
#if defined(EIF_SLOT_TABLE_A_LOCAL) && defined(EIF_JOIN_HELD) && \
    defined(EIF_HOST1_PUBLICATION_FIX) && defined(EIF_HOST1_ACQUISITION_CHANNEL)
    /* In this profile only the peer writer uses this pressure path. */
    if (!entry->registration) {
        const int stored = entry->character && entry->item && entry->serial &&
            ct_reclaim_closed_peer(entry) && ct_store(&ct_table, entry);
        if (!stored) ++ct_full;
        return stored;
    }
#endif
    /* Full: drop the entries that no longer describe anything, then try once more. */
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        Reader reader = {0};
        reader.api = cand_api;
        reader.slot = -1;
#ifdef EIF_SLOT_TABLE_A_LOCAL
        if (ct_table.entries[i].incarnation) continue;
#endif
        if (ct_game && ct_table.entries[i].character && !ct_live(&reader, &ct_table.entries[i]))
            memset(&ct_table.entries[i], 0, sizeof ct_table.entries[i]);
    }
    if (ct_store(&ct_table, entry)) return 1;
    ++ct_full;
    return 0;
}

/* This PC's own item, at registration (pickup_frame_context.h). Its registration is never 0. */
void ct_stored(uint32_t character, uint32_t slot, const ExtraSlotEvidence* evidence, uint64_t resource,
    uint64_t registration, uint64_t serial)
{
    if (GetCurrentThreadId() != cand_session.thread) return;
    const CtEntry entry = {.character = character, .slot = slot, .item = evidence->member.entity,
        .generation = evidence->member.generation, .registry = evidence->member.registry,
        .resource = resource, .registration = registration, .serial = serial};
    const int stored = ct_put(&entry);
    cand_log("SLOT-TABLE store character=%x slot=%u item=%x stored=%d", character, slot, entry.item, stored);
}

#ifdef EIF_SLOT_TABLE_A_LOCAL
#include "carried_local_commit.inc"
#endif

#ifdef EIF_JOIN_HELD
/* Another player's item, once this PC has attached it. Registration 0 marks it as not this PC's own. */
static void ct_stored_other(uint32_t character, uint32_t slot, const EntityInstance* member, uint64_t resource,
    uint64_t serial)
{
    const CtEntry entry = {.character = character, .slot = slot, .item = member->entity,
        .generation = member->generation, .registry = member->registry, .resource = resource, .serial = serial};
    if (!ct_put(&entry))
        cand_log("SLOT-TABLE full character=%x slot=%u", character, slot);
}

/* Called only after the receive channel observes the same publication fully released. */
static void ct_peer_retire(const EntityInstance* owner,uint32_t slot,const EntityInstance* member,
                           uint64_t resource,uint64_t serial)
{
    if (!serial || !owner->session || owner->session != member->session ||
        owner->session != ct_table.session || owner->session != cand_session.epoch_cell ||
        owner->registry != member->registry || GetCurrentThreadId() != cand_session.thread) return;

    CtEntry* row = ct_find(&ct_table, owner->entity, slot);
    if (!row || row->registration || row->serial != serial || row->item != member->entity ||
        row->generation != member->generation || row->registry != member->registry || row->resource != resource) return;
#ifdef EIF_SLOT_TABLE_A_LOCAL
    if (row->incarnation) return;
#endif
    memset(row, 0, sizeof *row);
    ++ct_cleared;
}

/* The channel starts over: what other players carry is sent again. This PC's own entries stay. */
static void ct_forget_others(void)
{
    for (unsigned i = 0; i < CT_CAPACITY; ++i)
        if (ct_table.entries[i].character && !ct_table.entries[i].registration)
            memset(&ct_table.entries[i], 0, sizeof ct_table.entries[i]);
}
#endif
#endif
