/* Included on the existing game-thread publication path.
 *
 * Extra items travel on the game's own pickup (D5B79752) and drop (FE5BF7A3) messages, with our slot number, and a
 * joining player gets them inside the game's join sync. The receiving PC records or releases the item here; the game
 * attaches it. */
#include "host1_acquisition_channel.h"

static SRWLOCK ac_lock = SRWLOCK_INIT;
static uint64_t ac_epoch;
static uint32_t ac_mode;                 /* AC_OFF or AC_ON (in a mission) */
enum { AC_OFF, AC_ON };

/* Extra items on other players' characters, as the game's messages told them. */
enum { AC_IN_ATTACHING, AC_IN_ATTACHED, AC_IN_RELEASING };
enum { AC_ATTACH_MS = 2000 };
typedef struct AcNative {
    H3Sample sample;
    uintptr_t manager;
    uint32_t stock, held;
} AcNative;
#ifdef EIF_JOIN_HELD
static void ct_stored_other(uint32_t character, uint32_t slot, const EntityInstance* member, uint64_t resource,
    uint64_t serial);                                                        /* carried_store.inc */
static void ct_forget_others(void);
static void ct_peer_retire(const EntityInstance*,uint32_t,const EntityInstance*,uint64_t,uint64_t);
#ifdef EIF_SLOT_TABLE_A_LOCAL
static void ct_mark_closed_peer(const EntityInstance*,uint32_t,const EntityInstance*,uint64_t,uint64_t);
#endif
#endif
typedef struct AcIn {
    AcWire wire;                         /* actor and member network ids, selector; serial 0 = free */
    AcNative native;
    unsigned state, leaving;
    uint64_t since;
    int seen_association, seen_holder, seen_parent, seen_held;
} AcIn;
static AcIn ac_in[AC_ITEMS];
static uint64_t ac_next;                 /* numbers records for the log */

static unsigned ac_ready;
static unsigned ac_carried(AcCarried* out, unsigned capacity);
static uint32_t h1_selected(uint32_t actor);
static uint32_t ac_scope(void);
typedef void (*AcReleaseNative)(void*, uint32_t, uint32_t, uint8_t, void*, uint8_t);
static AcReleaseNative ac_release_native;

/* The one fact native code cannot look up on this PC: which item a teammate carries in an extra slot. Native
 * already replicates the draw with the real selector. One entry per item of ac_in, same position.
 * Guarded by ac_lock; the game thread writes it, bridges copy it. */
enum { AC_SLOT_EMPTY, AC_SLOT_ATTACHED, AC_SLOT_RELEASING };
typedef struct AcTeamSlot {
    EntityInstance actor, member;
    uint64_t serial;
    uint32_t selector, phase;
} AcTeamSlot;
static AcTeamSlot ac_team[AC_ITEMS];

static void ac_team_write(unsigned index, AcTeamSlot slot)
{
    static const char* const names[] = {"cleared", "attached", "releasing"};
    AcquireSRWLockExclusive(&ac_lock);
    ac_team[index] = slot;
    ReleaseSRWLockExclusive(&ac_lock);
    cand_log("EIF22 slot phase=%s serial=%llu actor=%x selector=%u member=%x",
             names[slot.phase], (unsigned long long)slot.serial, slot.actor.entity,
             slot.selector, slot.member.entity);
}

/* Other players' items are kept for one mission. A friend joining or leaving, or the host changing, keeps them: each
 * record is checked against the game before it is used, and nothing would send them again. Returns AC_ON while in a
 * mission. */
static uint32_t ac_scope(void)
{
    const uint64_t epoch = cand_session.epoch_cell;
    const uint32_t mode = ac_ready && !cand.stopped && cand_api->game_state(cand_mod) == HF_STATE_MISSION ? AC_ON
                                                                                                           : AC_OFF;
    if (ac_epoch != epoch || ac_mode != mode) {
        AcquireSRWLockExclusive(&ac_lock);
        ac_epoch = epoch;
        ac_mode = mode;
        memset(ac_in, 0, sizeof ac_in);
        memset(ac_team, 0, sizeof ac_team);
#ifdef EIF_JOIN_HELD
        ct_forget_others();
#endif
        ReleaseSRWLockExclusive(&ac_lock);
    }
    return mode;
}

/* Same type-70 table as BBE170. Refuse an ambiguous manager. */
static int ac_manager(Reader* reader, uintptr_t registry, uintptr_t* manager)
{
    uint32_t count;
    *manager = 0;
    if (!get(reader, registry + 0x4cf8, &count, 4) || count > 64) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        unsigned char row[16];
        if (!get(reader, registry + 0x4d00 + (uintptr_t)i * 16, row, sizeof row)) return 0;
        if (u32(row + 8) != 70) continue;
        if (*manager || !address_ok(ptr_value(row), 72)) return 0;
        *manager = ptr_value(row);
    }
    return *manager != 0;
}

/* B0B020's member hash and association list, read without invoking the remover.
 * Return 1 for the exact association, 0 for absent, -1 for an unresolved read
 * or a conflicting type-70 association. */
static int ac_association(Reader* reader, uintptr_t registry, const AcNative* native)
{
    unsigned char hash[20];
    uintptr_t buckets, lists;
    uint32_t cap, empty, mult, index = UINT32_MAX;
    const uint32_t key = native->sample.member.entity;
    if (!get(reader, registry + 0x4b8, hash, sizeof hash)) return -1;
    buckets = ptr_value(hash);
    cap = u32(hash + 8);
    empty = u32(hash + 12);
    mult = u32(hash + 16);
    if (!cap) return 0;
    if (cap > 1048576 || (cap & (cap - 1)) || !address_ok(buckets, (size_t)cap * 8)) return -1;
    for (uint32_t i = 0; i < cap && i < 128; ++i) {
        uint32_t row[2], bucket = (key * mult + i) & (cap - 1);
        if (!get(reader, buckets + (uintptr_t)bucket * 8, row, sizeof row)) return -1;
        if (row[0] == key) { index = row[1]; break; }
        if (row[0] == empty) return 0;
    }
    uint32_t count, list_capacity, matches = 0;
    uintptr_t rows;
    if (!get(reader, registry + 0x494, &list_capacity, 4) || list_capacity > 1048576 ||
        index >= list_capacity || !get_ptr(reader, registry + 0x4a8, &lists) ||
        !get(reader, lists + (uintptr_t)index * 16 + 8, &count, 4) || count > 64) return -1;
    if (!count) return 0;
    if (!get_ptr(reader, lists + (uintptr_t)index * 16, &rows)) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        unsigned char row[24];
        if (!get(reader, rows + (uintptr_t)i * 24, row, sizeof row)) return -1;
        uintptr_t manager = ptr_value(row);
        if (!manager || u32(row + 8) != 70) continue;
        if (manager != native->manager || u32(row + 16) != native->sample.actor.entity) return -1;
        ++matches;
    }
    return matches <= 1 ? (int)matches : -1;
}

static int ac_observe(const AcWire* wire, AcNative* current)
{
    Reader reader = {0};
    uintptr_t registry;
    uint32_t actor = cand_api->entity_of_network(cand_mod, wire->actor);
    uint32_t member = cand_api->entity_of_network(cand_mod, wire->member);
    reader.api = cand_api;
    reader.slot = -1;
    if (!h3_sample_any(ac_epoch, wire->actor, actor, wire->member, member, &current->sample) ||
        !h1_stock(actor, &current->stock, &current->held) || current->stock == member ||
        !get_ptr(&reader, h1_game + 0x3326e68, &registry) ||
        !ac_manager(&reader, registry, &current->manager)) return -1;
    return ac_association(&reader, registry, current);
}

/* The item or the character no longer exists on this PC: there is nothing left to take off anyone. */
static int ac_gone(uint32_t actor_net, uint32_t actor, uint32_t member_net, uint32_t member)
{
    return cand_api->entity_of_network(cand_mod, actor_net) != actor ||
        cand_api->entity_of_network(cand_mod, member_net) != member;
}

/* ------------------------------------------------------------------ everyone else's items */

static void ac_in_finish(unsigned index)
{
    if (ac_team[index].phase != AC_SLOT_EMPTY) ac_team_write(index, (AcTeamSlot){0});
    ac_in[index] = (AcIn){0};
}

static void ac_in_attached(unsigned index, const AcNative* current)
{
    AcIn* item = &ac_in[index];
    item->state = AC_IN_ATTACHED;
    item->native = *current;
#ifdef EIF_JOIN_HELD
    ct_stored_other(current->sample.actor.entity, item->wire.selector, &current->sample.member,
                    current->sample.resource, item->wire.serial);
#endif
    cand_log("EIF23 attached record=%llu actor=%x member=%x selector=%u holder=%u/%x parent=%u/%x held=%x stock=%x",
             (unsigned long long)item->wire.serial, item->wire.actor, item->wire.member, item->wire.selector,
             current->sample.holder_read, current->sample.holder,
             current->sample.owner_read, current->sample.owner, current->held, current->stock);
    ac_team_write(index, (AcTeamSlot){.actor = current->sample.actor, .member = current->sample.member,
        .serial = item->wire.serial, .selector = item->wire.selector, .phase = AC_SLOT_ATTACHED});
}

/* One item's next step. Returns 1 when a native call was made. A problem with one item never stops the others. */
static int ac_in_step(unsigned index)
{
    AcIn* item = &ac_in[index];
    AcNative current = {0};
    if (item->native.sample.resource &&
        ac_gone(item->wire.actor, item->native.sample.actor.entity,
                item->wire.member, item->native.sample.member.entity)) {
#if defined(EIF_JOIN_HELD) && defined(EIF_SLOT_TABLE_A_LOCAL)
        if (item->state == AC_IN_ATTACHED && !item->leaving)
            ct_mark_closed_peer(&item->native.sample.actor, item->wire.selector, &item->native.sample.member,
                                item->native.sample.resource, item->wire.serial);
#endif
        ac_in_finish(index);
        return 0;
    }
    if (item->state == AC_IN_ATTACHED && !item->leaving) return 0;
    const int association = ac_observe(&item->wire, &current);
    if (item->state == AC_IN_ATTACHING) {
        if (association == 1) ac_in_attached(index, &current);
        else if (GetTickCount64() - item->since >= AC_ATTACH_MS) {
            /* The signal to stop and report: the game took our message and did not attach the item. */
            cand_log("EIF23 REJECTED actor=%x member=%x selector=%u observed=%d not attached after %u ms",
                     item->wire.actor, item->wire.member, item->wire.selector, association, AC_ATTACH_MS);
            ac_in_finish(index);
        }
        return 0;
    }
    if (association < 0) return 0;
    if (current.manager != item->native.manager || !h3_same(&current.sample, &item->native.sample)) {
        cand_log("EIF23 release refused record=%llu selector=%u reason=identity",
                 (unsigned long long)item->wire.serial, item->wire.selector);
        ac_in_finish(index);
        return 0;
    }
    if (item->state == AC_IN_ATTACHED) {
        if (association != 1) { ac_in_finish(index); return 0; }   /* the game already took it off */
        item->state = AC_IN_RELEASING;
        item->seen_association = item->seen_holder = item->seen_parent = item->seen_held = -1;
        cand_log("EIF23 release record=%llu actor=%x member=%x selector=%u", (unsigned long long)item->wire.serial,
                 item->wire.actor, item->wire.member, item->wire.selector);
        /* Before the native call: no new draw of a departing item, but it stays answerable as the outgoing item. */
        AcTeamSlot slot = ac_team[index];
        slot.phase = AC_SLOT_RELEASING;
        ac_team_write(index, slot);
        ac_release_native((void*)current.manager, current.sample.actor.entity,
                          current.sample.member.entity, 0, NULL, 1);
        return 1;
    }
    {
        const int holder = current.sample.holder_read && !valid_id(current.sample.holder);
        const int parent = current.sample.owner_read && !valid_id(current.sample.owner);
        const int held = current.held != current.sample.member.entity;
        if (association != item->seen_association || holder != item->seen_holder ||
            parent != item->seen_parent || held != item->seen_held) {
            cand_log("EIF23 detach record=%llu association=%d holder_clear=%d parent_clear=%d held_clear=%d",
                     (unsigned long long)item->wire.serial, association, holder, parent, held);
            item->seen_association = association;
            item->seen_holder = holder;
            item->seen_parent = parent;
            item->seen_held = held;
        }
        if (association == 0 && holder && parent && held) {
#ifdef EIF_JOIN_HELD
            ct_peer_retire(&item->native.sample.actor, item->wire.selector, &item->native.sample.member,
                           item->native.sample.resource, item->wire.serial);
#endif
            ac_in_finish(index);
        }
    }
    return 0;
}

/* Release now, before the game's own handler for the message runs. */
static void ac_native_release(unsigned index)
{
    ac_in[index].leaving = 1;
    if (ac_in[index].state == AC_IN_ATTACHED) (void)ac_in_step(index);
    else if (ac_in[index].state == AC_IN_ATTACHING) ac_in_finish(index);
}

static int ac_native_find(uint32_t actor, uint32_t selector)
{
    for (unsigned i = 0; i < AC_ITEMS; ++i)
        if (ac_in[i].wire.serial && !ac_in[i].leaving && ac_in[i].wire.actor == actor &&
            ac_in[i].wire.selector == selector) return (int)i;
    return -1;
}

/* A received pickup for an extra slot, before the game applies it. 1 = we already have exactly this: skip it. */
static int ac_native_pickup(uint32_t actor, uint32_t member, uint32_t selector)
{
    if (actor >= 0x7fff || member >= 0x7fff || actor == member) return 0;
    if (ac_mode == AC_OFF) {
        cand_log("EIF23 pickup not recorded actor=%x selector=%u reason=no-scope", actor, selector);
        return 0;
    }
    const int there = ac_native_find(actor, selector);
    if (there >= 0) {
        if (ac_in[there].wire.member == member) return 1;
        ac_native_release((unsigned)there);             /* a swap: the game releases only its own five slots */
    }
    for (unsigned i = 0; i < AC_ITEMS; ++i)             /* the same item recorded elsewhere is stale */
        if (ac_in[i].wire.serial && !ac_in[i].leaving && ac_in[i].wire.member == member) ac_in_finish(i);
    for (unsigned i = 0; i < AC_ITEMS; ++i) {
        AcIn* item = &ac_in[i];
        if (item->wire.serial) continue;
        *item = (AcIn){.wire = {.serial = ++ac_next, .actor = actor, .member = member, .selector = selector},
                       .state = AC_IN_ATTACHING, .since = GetTickCount64()};
        AcNative current = {0};
        if (ac_observe(&item->wire, &current) >= 0) item->native = current;
        return 0;
    }
    cand_log("EIF23 pickup not recorded actor=%x selector=%u places=%u", actor, selector, AC_ITEMS);
    return 0;
}

/* After the game's handler: record it at once, so the switch and draw that follow find the item. */
static void ac_native_picked(uint32_t actor, uint32_t selector)
{
    const int at = ac_native_find(actor, selector);
    if (at < 0 || ac_in[at].state != AC_IN_ATTACHING) return;
    AcNative current = {0};
    const int association = ac_observe(&ac_in[at].wire, &current);
    if (association == 1) ac_in_attached((unsigned)at, &current);
    else cand_log("EIF23 pickup not attached yet actor=%x selector=%u observed=%d", actor, selector, association);
}

static void ac_native_drop(uint32_t actor, uint32_t selector)
{
    const int there = ac_mode == AC_OFF ? -1 : ac_native_find(actor, selector);
    if (there >= 0) ac_native_release((unsigned)there);
}

/* Records this PC holds for a character: its death handler ran here too if this is called from it. */
static unsigned ac_native_count(uint32_t actor)
{
    unsigned count = 0;
    for (unsigned i = 0; i < AC_ITEMS; ++i)
        if (ac_in[i].wire.serial && ac_in[i].native.sample.actor.entity == actor) ++count;
    return count;
}

/* The listed item at this selector on this character, for the owner's exact draw. 0 = none. */
static uint32_t ac_listed_item(uint32_t actor, uint32_t selector)
{
    AcCarried carried[AC_ITEMS];
    const unsigned count = ac_carried(carried, AC_ITEMS);
    for (unsigned i = 0; i < count; ++i)
        if (carried[i].actor == actor && carried[i].selector == selector) return carried[i].member;
    return 0;
}

static void ac_startup(const StartupReader* reader)
{
    static const uint8_t release[] = {0x40,0x53,0x56,0x41,0x56,0x48,0x81,0xec,0xa0,0,0,0};
    static const StartupPin pins[] = {
        {0x9a8840, sizeof release, release, 1},
    };
    if (!h3_exe) {
        cand_log("EIF17 startup refused: image unavailable");
        return;
    }
    for (unsigned i = 0; i < sizeof pins / sizeof *pins; ++i) {
        if (!startup_pin_matches(reader, &pins[i])) {
            cand_log("EIF17 startup refused: stock entry %x", (unsigned)pins[i].rva);
            return;
        }
    }
    ac_release_native = (AcReleaseNative)(reader->game + 0x9a8840);
    ac_ready = 1;
    cand_log("EIF17 startup ready");
}

#ifndef AC_NO_TEAMMATE_BRIDGE
#include "host1_teammate_rows.inc"
#endif

static void ac_tick(void)
{
#ifndef AC_NO_TEAMMATE_BRIDGE
    ac_team_flush();
#endif
    if (ac_scope() == AC_OFF) return;
    for (unsigned i = 0; i < AC_ITEMS; ++i)
        if (ac_in[i].wire.serial && ac_in_step(i)) return;    /* one native effect per tick */
}
