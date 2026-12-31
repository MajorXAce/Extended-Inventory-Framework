#ifndef EIF_TEMPORARY_EQUIP_NATIVE_READS_H
#define EIF_TEMPORARY_EQUIP_NATIVE_READS_H
/* Provider-private native-backed READ side of EIF temporary equip. No export, no ABI,
 * no native write, spawn, install, retire or refresh. Every callback here is a guarded
 * read through the existing readers; a missing or unreadable operand refuses.
 *
 * Reused, unchanged: entity_instance_capture (liveness of a full u32 key against the
 * registry generation byte), bound_snapshot_capture / snapshot_binding_resolve (owner row),
 * extra_member_capture (member descriptor resource + parent), entity_instance_probe (to tell
 * "generation byte read and differs" from "unreadable"), and the owner gate
 * eif_tmpown_bind / eif_tmpown_confirm (full key, record, incarnation, retired, lifetime).
 *
 * eif_smp_ident is an internal pair here: id = the FULL original u32 key (bits 30..31
 * included, never masked), generation = the registry generation byte as validated by a fresh
 * capture. Every consumer compares both through eif_smp_eq, so an upper-bit alias is a
 * different id and never equal. No identity table or cache exists: the only retained state
 * is the provider's own EifTmpOwner bind (the existing owner gate) and the expected resource.
 *
 * Three kinds of evidence are kept apart:
 *   liveness            entity_instance_capture succeeded (resolved/alive only)
 *   held-row naming     the owner row names the key (read_held_row)
 *   object/parent/res.  extra_member_capture matched resource and parent (attached/owner/resource)
 * Liveness alone never sets owner, attached or resource, so eif_smp_auth_temp refuses it.
 *
 * Held authority (EIF-TEMPORARY-EQUIP-HELD-AUTHORITY-001). Owner row +16 is the selector 4/5
 * SLOT (actor_stock_record.h asr_target offsets {0,4,8,16,16,12}), not the actual held member.
 * The actual hand is the owner-keyed held manager row (game+3326420, the same table
 * constructor_held_member reads), read here by eif_tmprd_held_member, a SnapshotRead twin of that
 * function with the same checks (the original needs a ConstructorReadBudget and headers this
 * provider does not link; test_held_authority.c cross-checks the two when built with
 * -DHELD_CROSSCHECK). Four things stay separate and are never merged into one another:
 *   selected selector  owner row +28
 *   actual hand        held manager row for the owner's full key (+ liveness generation)
 *   slot control       eif_tmprd_selector_slot (control only, never authority)
 *   resource/parent    member manager (game+3326DC0) via extra_member_capture
 * Unavailable holder data, an unreadable/unstable hand, or a hand that contradicts the slot
 * layout for an extra selector refuses the row. Roots come from the `roots` callback on every
 * use (no cache); the fixed fields are only a HOST fallback.
 *
 * Source caveats (not proven by this file):
 *   - Whether a freshly created temporary is indexed by the member manager is not proved.
 *     A zero member manager means no object/parent/resource proof and every authentication
 *     refuses.
 *   - removal_pending is not observable by these reads and is reported false. */
#include "temporary_equip_owner.h"
#include "extra_member_reader.h"
#include "entity_instance_probe.h"
#include "sample_swap_hook.h"

enum { EIF_TMPRD_ROW_SLOT45 = 16, EIF_TMPRD_ROW_SELECTED = 28, EIF_TMPRD_FIRST_EXTRA = 9 };
static const unsigned eif_tmprd_slot_offsets[6] = {0, 4, 8, 12, 16, 24};
/* Native slot fields (constructor_native_context native_fields): an extra selector's hand is never one. */
static const unsigned eif_tmprd_native_fields[5] = {0, 4, 8, 12, 16};
/* asr_target: selector 1..6 -> row offset. Selectors 4 and 5 share +16. Control only. */
static const unsigned eif_tmprd_selector_offsets[6] = {0, 4, 8, 16, 16, 12};

/* Fresh provider state, fetched on every read. The header does the comparisons. */
typedef struct EifTmpRdLive {
    const void* record;          /* the actor record now current */
    uint64_t incarnation;        /* registry incarnation now current */
    uint64_t session;            /* session/epoch now current */
    unsigned owner_thread;       /* thread the owner lane belongs to */
    unsigned current_thread;     /* calling thread */
    int retired;                 /* registry/session/candidate retired or stopped */
} EifTmpRdLive;

typedef struct EifTmpReads {
    SnapshotRead read;
    void* read_user;
    const BoundSnapshot* retained;                  /* the registry's retained owner snapshot */
    int (*live)(void* user, EifTmpRdLive* out);     /* required */
    void* live_user;
    uint64_t extra_manager;                         /* HOST fallback for game+3326DC0; 0 = no object proof */
    uint64_t held_manager;                          /* HOST fallback for game+3326420; 0 = no hand data */
    /* Fresh roots on every use: member manager (game+3326DC0) and held manager (game+3326420).
     * Must itself verify the inventory/registry roots. NULL = use the fallback fields. */
    int (*roots)(void* user, uint64_t* member, uint64_t* held);
    void* roots_user;
    /* Local-actor authority from the existing actor owner (asr_capture proof, owner tick binding).
     * Called only after the owner gate; NULL = no local-owner authority from the reads. */
    int (*local)(void* user, uint32_t actor, const void* record, uint64_t session);
    void* local_user;
    /* Armed for one request/hold by eif_tmprd_arm; the bind IS the existing owner gate. */
    EifTmpOwner owner;
    uint64_t resource;                              /* registered resource for the armed request */
#ifdef EIF_W032_HELD_RULE
    uint32_t temp_selector, temp_key;               /* the admitted temporary of THIS request/hold, set by the adapter before each held read; 0 = none */
#endif
} EifTmpReads;

static int eif_tmprd_complete(const EifTmpReads* r) { return r && r->read && r->retained && r->live; }

static int eif_tmprd_valid_key(uint32_t k) { return k && k != UINT32_MAX; }

/* Fresh manager roots. A failing callback yields no manager at all, never the stale fallback. */
static void eif_tmprd_roots(const EifTmpReads* r, uint64_t* member, uint64_t* held)
{
    *member = 0; *held = 0;
    if (!r) return;
    if (r->roots) {
        uint64_t m = 0, h = 0;
        if (r->roots(r->roots_user, &m, &h)) { *member = m; *held = h; }
        return;
    }
    *member = r->extra_manager; *held = r->held_manager;
}

/* SnapshotRead twin of constructor_held_member (constructor_observation_context.h), same
 * checks in the same order: manager address, table header, power-of-two capacity <= 1M, actor
 * not the empty key, bucket probe <= 128 stopping at the empty key, row index < 16384, row
 * address, then table header / rows pointer / value read twice and compared. Out: the raw key
 * at row+0 (0 or UINT32_MAX mean an empty hand; the caller decides). */
static int eif_tmprd_rd(SnapshotRead read, void* user, uint64_t at, void* out, unsigned n)
{
    if (!read || !out || !at || !n || at > UINT64_MAX - (n - 1u)) return 0;
    return read(user, at, out, n) ? 1 : 0;
}
static int eif_tmprd_held_member(SnapshotRead read, void* user, uint64_t manager, uint32_t actor, uint32_t* out)
{
    unsigned char table[20], again[20], bucket[8];
    uint64_t rows = 0, rows2 = 0;
    uint32_t cap, empty, mult, index = UINT32_MAX, value = 0, value2 = 0;
    unsigned i;
    if (!out || !binding_address(manager, 0x68) || !eif_tmprd_rd(read, user, manager + 0x30, table, 20)) return 0;
    cap = binding_u32(table + 8); empty = binding_u32(table + 12); mult = binding_u32(table + 16);
    if (!cap || cap > 1048576 || (cap & (cap - 1)) || actor == empty ||
        !binding_address(binding_u64(table), (uint64_t)cap * 8)) return 0;
    for (i = 0; i < cap && i < 128; ++i) {
        uint32_t slot = (actor * mult + i) & (cap - 1);
        if (!eif_tmprd_rd(read, user, binding_u64(table) + (uint64_t)slot * 8, bucket, 8)) return 0;
        if (binding_u32(bucket) == actor) { index = binding_u32(bucket + 4); break; }
        if (binding_u32(bucket) == empty) return 0;
    }
    if (index >= 16384 || !eif_tmprd_rd(read, user, manager + 0x60, &rows, 8) ||
        !binding_address(rows, ((uint64_t)index + 1) * 0x1d0) ||
        !eif_tmprd_rd(read, user, rows + (uint64_t)index * 0x1d0, &value, 4) ||
        !eif_tmprd_rd(read, user, manager + 0x30, again, 20) || memcmp(table, again, 20) ||
        !eif_tmprd_rd(read, user, manager + 0x60, &rows2, 8) || rows != rows2 ||
        !eif_tmprd_rd(read, user, rows + (uint64_t)index * 0x1d0, &value2, 4) || value != value2) return 0;
    *out = value;
    return 1;
}

/* Owner gate on every read: session, thread, then full key / record / incarnation /
 * retired / lifetime through eif_tmpown_confirm. */
static EifTmpOwnerResult eif_tmprd_gate(EifTmpReads* r)
{
    EifTmpRdLive l;
    if (!eif_tmprd_complete(r) || !r->owner.live) return EIF_TMPOWN_NOT_BOUND;
    memset(&l, 0, sizeof l);
    if (!r->live(r->live_user, &l)) return EIF_TMPOWN_ARGUMENTS;
    if (l.session != r->retained->instance.session) return EIF_TMPOWN_STALE;
    if (!l.owner_thread || l.owner_thread != l.current_thread) return EIF_TMPOWN_REMOTE;
    return eif_tmpown_confirm(&r->owner, r->read, r->read_user, r->retained, r->owner.key,
                              l.incarnation, l.record, l.retired);
}

/* Bind for one request or open hold. The key must be the retained owner's full key. */
static int eif_tmprd_arm(EifTmpReads* r, const void* record, uint32_t key, uint64_t incarnation,
                         uint64_t resource)
{
    EifTmpRdLive l;
    if (!eif_tmprd_complete(r) || !resource || r->owner.live) return 0;
    memset(&l, 0, sizeof l);
    if (!r->live(r->live_user, &l) || l.session != r->retained->instance.session ||
        !l.owner_thread || l.owner_thread != l.current_thread ||
        l.record != record || l.incarnation != incarnation) return 0;
    if (eif_tmpown_bind(&r->owner, r->read, r->read_user, r->retained, key, incarnation, record,
                        l.retired) != EIF_TMPOWN_OK) return 0;
    r->resource = resource;
    return 1;
}

static void eif_tmprd_disarm(EifTmpReads* r)
{
    if (!r) return;
    eif_tmpown_release(&r->owner);
    r->resource = 0;
}

/* Gated current identity of the armed owner. */
static int eif_tmprd_owner_ident(EifTmpReads* r, eif_smp_ident* out)
{
    if (!r || !out || eif_tmprd_gate(r) != EIF_TMPOWN_OK) return 0;
    out->id = r->owner.key;
    out->generation = r->owner.instance.generation;
    return 1;
}

/* ---- SwWorld-shaped callbacks (ctx = EifTmpReads*) ---------------------------------- */
/* Only the armed owner's full key converts. Any other key, alias or generation: refused. */
static bool eif_tmprd_key_to_ident(void* c, uint32_t key, eif_smp_ident* out)
{
    EifTmpReads* r = c;
    if (!out) return false;
    out->id = 0; out->generation = 0;
    if (!r || !r->owner.live || key != r->owner.key) return false;
    return eif_tmprd_owner_ident(r, out) != 0;
}

/* Pure inverse: an ident whose generation disagrees with the key's own generation bits is no key. */
static uint32_t eif_tmprd_key_from_ident(void* c, eif_smp_ident id)
{
    (void)c;
    if (!eif_smp_usable(id) || id.generation > 0xffu || id.generation != ((id.id >> 22) & 0xffu)) return 0u;
    return id.id;
}

/* Liveness of any key in the retained registry. Not owner, parent or resource evidence. */
static bool eif_tmprd_entity_from_key(void* c, uint32_t key, eif_smp_ident* out)
{
    EifTmpReads* r = c;
    EntityInstance e = {0};
    if (!out) return false;
    out->id = 0; out->generation = 0;
    if (!r || !key || key == UINT32_MAX || eif_tmprd_gate(r) != EIF_TMPOWN_OK) return false;
    if (!entity_instance_capture(r->read, r->read_user, r->retained->instance.session,
                                 r->retained->instance.registry, key, &e)) return false;
    out->id = key; out->generation = e.generation;
    return true;
}

/* The actor record the gate is bound to, for the armed owner. Not a component+0x3D0 proof. */
static bool eif_tmprd_record_origin(void* c, eif_smp_ident owner, const uint8_t* record)
{
    EifTmpReads* r = c;
    eif_smp_ident cur = {0, 0};
    return r && record && r->owner.live && (const void*)record == r->owner.record &&
           eif_tmprd_owner_ident(r, &cur) && eif_smp_eq(cur, owner);
}

/* ---- eif_samples_ops-shaped read callbacks ------------------------------------------ */
static bool eif_tmprd_read_owner(void* c, uint32_t id, eif_smp_ident* cur)
{
    EifTmpReads* r = c;
    if (!cur) return false;
    cur->id = 0; cur->generation = 0;
    if (!r || !r->owner.live || id != r->owner.key) return false;
    return eif_tmprd_owner_ident(r, cur) != 0;
}

/* Fresh owner row, accepted only as the same lifetime and binding as the retained snapshot. */
static int eif_tmprd_snapshot(EifTmpReads* r, BoundSnapshot* s)
{
    memset(s, 0, sizeof *s);
    return eif_tmprd_gate(r) == EIF_TMPOWN_OK &&
           bound_snapshot_capture(r->read, r->read_user, r->retained->instance.session,
                                  r->retained->instance.registry, r->retained->binding.manager,
                                  r->owner.key, s) &&
           entity_instance_same_lifetime(&s->instance, &r->retained->instance) &&
           snapshot_binding_equal(&s->binding, &r->retained->binding);
}

/* Actual hand of the armed owner: the held manager row for its full key, fresh and gated.
 * *hand is 0 for an empty hand. Returns 0 when holder data is unavailable or unstable. */
static int eif_tmprd_actual_hand(EifTmpReads* r, uint32_t* hand)
{
    uint64_t member, held;
    uint32_t v = 0;
    if (!hand) return 0;
    *hand = 0;
    if (!r || eif_tmprd_gate(r) != EIF_TMPOWN_OK) return 0;
    eif_tmprd_roots(r, &member, &held);
    if (!held || !eif_tmprd_held_member(r->read, r->read_user, held, r->owner.key, &v)) return 0;
    *hand = eif_tmprd_valid_key(v) ? v : 0u;
    return 1;
}

/* CONTROL ONLY. The row slot a stock selector 1..6 names (4 and 5 share +16). It is a slot
 * location, never the actual hand, and nothing in this file accepts it as held authority. */
static int eif_tmprd_selector_slot(EifTmpReads* r, eif_smp_ident owner, uint32_t selector, uint32_t* key)
{
    eif_smp_ident cur = {0, 0};
    BoundSnapshot s;
    if (!key) return 0;
    *key = 0;
    if (!r || selector < 1 || selector > 6 || !eif_tmprd_owner_ident(r, &cur) || !eif_smp_eq(cur, owner) ||
        !eif_tmprd_snapshot(r, &s)) return 0;
    *key = binding_u32(s.row + eif_tmprd_selector_offsets[selector - 1]);
    return 1;
}

/* Local-actor authority: the owner gate (session, thread, full key, record, incarnation) and the
 * existing actor owner's own proof that this key and record are the local avatar. Fresh each call. */
static int eif_tmprd_is_local(EifTmpReads* r, eif_smp_ident owner)
{
    eif_smp_ident cur = {0, 0};
    EifTmpRdLive l;
    if (!r || !r->local || !eif_tmprd_owner_ident(r, &cur) || !eif_smp_eq(cur, owner)) return 0;
    memset(&l, 0, sizeof l);
    if (!r->live(r->live_user, &l)) return 0;
    return r->local(r->local_user, r->owner.key, r->owner.record, l.session) ? 1 : 0;
}

/* Confirmed held row. selected = owner row +28 (selector). member = the ACTUAL hand from the
 * held manager, with its own registry generation. Row +16 is only the selector 4/5 slot and is
 * never read as the hand. Refused (row_valid false) when: holder data is unavailable or
 * unstable, the named hand is not live, or an extra selector's hand also sits in a native slot
 * field (the layout contradicts itself). A hand that disagrees with the slot is reported as
 * the hand; the module compares it with the temporary. */
static bool eif_tmprd_read_held_row(void* c, eif_smp_ident owner, eif_smp_held_row* out)
{
    EifTmpReads* r = c;
    eif_smp_ident cur = {0, 0};
    BoundSnapshot s, closing;
    EntityInstance e = {0};
    uint32_t hand = 0, again = 0, selected;
    unsigned i;
    if (!out) return false;
    memset(out, 0, sizeof *out);
    if (!r || !r->owner.live || !eif_tmprd_owner_ident(r, &cur) || !eif_smp_eq(cur, owner) ||
        !eif_tmprd_snapshot(r, &s) || !eif_tmprd_actual_hand(r, &hand)) return false;
    selected = binding_u32(s.row + EIF_TMPRD_ROW_SELECTED);
#ifdef EIF_W032_HELD_RULE
    /* Native 9ABA20 stores every temporary in row+0x10, whatever selector is selected. So for the admitted
     * temporary under its own selector that field must EQUAL the hand, and no other slot field may name it.
     * Every other extra-selector hand keeps the original rule (a slot field naming it is a contradiction). */
    if (hand && r->temp_key && hand == r->temp_key && selected == r->temp_selector) {
        if (binding_u32(s.row + 16) != hand) return false;
        for (i = 0; i < 4; ++i)
            if (binding_u32(s.row + eif_tmprd_native_fields[i]) == hand) return false;
    } else
#endif
    if (hand && selected >= EIF_TMPRD_FIRST_EXTRA)
        for (i = 0; i < 5; ++i)
            if (binding_u32(s.row + eif_tmprd_native_fields[i]) == hand) return false;
    if ((hand && !entity_instance_capture(r->read, r->read_user, s.instance.session,
                                          s.instance.registry, hand, &e)) ||
        !eif_tmprd_actual_hand(r, &again) || again != hand ||
        !eif_tmprd_snapshot(r, &closing) ||
        !entity_instance_equal(&s.instance, &closing.instance) ||
        memcmp(s.row, closing.row, sizeof s.row))
        return false;
    out->selected = selected;
    out->member.id = hand; out->member.generation = e.generation;
    out->empty = !hand; out->row_valid = true;
    return true;
}

/* Liveness first (resolved/alive/self). Object proof (resource, parent == armed owner's full
 * key) only when the member table matches the armed resource. Otherwise owner stays zero,
 * attached false and resource 0, and eif_smp_auth_temp refuses. */
static bool eif_tmprd_resolve_entity(void* c, uint32_t id, eif_smp_entity* out)
{
    EifTmpReads* r = c;
    EntityInstance e = {0};
    ExtraMemberObservation m;
    uint64_t xmgr, hmgr;
    if (!out) return false;
    memset(out, 0, sizeof *out);
    if (!r || !id || id == UINT32_MAX || eif_tmprd_gate(r) != EIF_TMPOWN_OK) return false;
    eif_tmprd_roots(r, &xmgr, &hmgr);
    (void)hmgr;
    if (!entity_instance_capture(r->read, r->read_user, r->retained->instance.session,
                                 r->retained->instance.registry, id, &e)) return false;
    out->resolved = true; out->alive = true; out->removal_pending = false;
    out->self.id = id; out->self.generation = e.generation;
    memset(&m, 0, sizeof m);
    if (!xmgr || !r->resource ||
        !extra_member_capture(r->read, r->read_user, r->retained->instance.session,
                              r->retained->instance.registry, xmgr, id, r->resource, &m) ||
        !entity_instance_same_lifetime(&m.instance, &e)) return true;
    out->resource = binding_u64(m.descriptor);
    if (m.parent == r->owner.key) {
        out->attached = true;
        out->owner.id = r->owner.key;
        out->owner.generation = r->owner.instance.generation;
    }
    return true;
}

/* ---- departure witness for an ordinary weapon swap ---------------------------------- */
typedef enum {
    EIF_TMPRD_DEP_UNKNOWN = 0,     /* gate/read refusal or unreadable generation: nothing proven */
    EIF_TMPRD_DEP_PRESENT,         /* the owner row still names the temporary */
    EIF_TMPRD_DEP_LEFT_HELD_ROW,   /* off the owner row, alive; parent still the owner or unproven. NOT a departure */
    EIF_TMPRD_DEP_DETACHED,        /* alive, same lifetime, member table says parent is no longer the owner */
    EIF_TMPRD_DEP_INCARNATION_ENDED        /* coherent mismatch for the original key's generation */
} EifTmpRdDeparture;

static int eif_tmprd_departure_witnessed(EifTmpRdDeparture d)
{ return d == EIF_TMPRD_DEP_DETACHED || d == EIF_TMPRD_DEP_INCARNATION_ENDED; }

/* Same reads as above, fresh. Only DETACHED or INCARNATION_ENDED is a witnessed departure; leaving
 * the hand alone is not, and no caller may retire on it. Presence is the ACTUAL hand (held
 * manager), not the row slots: a slot that names the temporary while the hand is elsewhere is
 * contradictory evidence and stays UNKNOWN. The hand is read before and after, and any result
 * other than UNKNOWN requires both reads to agree. */
static EifTmpRdDeparture eif_tmprd_departure_core(EifTmpReads* r, eif_smp_ident owner, eif_smp_ident temp,
                                                  uint32_t hand)
{
    eif_smp_ident cur = {0, 0};
    BoundSnapshot s;
    EntityInstance e = {0};
    EntityInstanceProbe p, recheck;
    BoundSnapshot closing;
    ExtraMemberObservation m;
    uint64_t xmgr, hmgr;
    unsigned i;
    if (!r || !r->owner.live || !eif_smp_usable(temp) || temp.id == r->owner.key ||
        !eif_tmprd_owner_ident(r, &cur) || !eif_smp_eq(cur, owner) || !eif_tmprd_snapshot(r, &s))
        return EIF_TMPRD_DEP_UNKNOWN;
    if (hand == temp.id) return EIF_TMPRD_DEP_PRESENT;
    for (i = 0; i < 6; ++i)
        if (binding_u32(s.row + eif_tmprd_slot_offsets[i]) == temp.id) return EIF_TMPRD_DEP_UNKNOWN;
    eif_tmprd_roots(r, &xmgr, &hmgr);
    (void)hmgr;
    memset(&p, 0, sizeof p);
    memset(&m, 0, sizeof m);
    if (entity_instance_probe(r->read, r->read_user, r->retained->instance.session,
                              r->retained->instance.registry, temp.id, &e, &p)) {
        if (e.generation != temp.generation) return EIF_TMPRD_DEP_UNKNOWN;
        if (xmgr && r->resource &&
            extra_member_capture(r->read, r->read_user, r->retained->instance.session,
                                 r->retained->instance.registry, xmgr, temp.id,
                                 r->resource, &m) &&
            entity_instance_same_lifetime(&m.instance, &e))
            return m.parent == r->owner.key ? EIF_TMPRD_DEP_LEFT_HELD_ROW : EIF_TMPRD_DEP_DETACHED;
        return EIF_TMPRD_DEP_LEFT_HELD_ROW;
    }
    /* The probe exits on the first generation mismatch, before its normal
     * header and byte rechecks. Repeat the mismatch and close with a coherent
     * owner snapshot, which also rejects a relocated generation array. */
    if (!p.header_seen || !p.first_seen || p.expected_generation != temp.generation ||
        p.first_generation == p.expected_generation || p.generations != s.instance.generations ||
        p.capacity != s.instance.capacity)
        return EIF_TMPRD_DEP_UNKNOWN;
    if (entity_instance_probe(r->read, r->read_user, s.instance.session, s.instance.registry,
                              temp.id, &e, &recheck) ||
        !recheck.header_seen || !recheck.first_seen ||
        recheck.generations != p.generations || recheck.capacity != p.capacity ||
        recheck.first_generation != p.first_generation ||
        !eif_tmprd_snapshot(r, &closing) ||
        !entity_instance_equal(&s.instance, &closing.instance) ||
        memcmp(s.row, closing.row, sizeof s.row))
        return EIF_TMPRD_DEP_UNKNOWN;
    return EIF_TMPRD_DEP_INCARNATION_ENDED;
}

static EifTmpRdDeparture eif_tmprd_departure(EifTmpReads* r, eif_smp_ident owner, eif_smp_ident temp)
{
    uint32_t first = 0, last = 0;
    EifTmpRdDeparture d;
    if (!r || !r->owner.live || !eif_tmprd_actual_hand(r, &first)) return EIF_TMPRD_DEP_UNKNOWN;
    d = eif_tmprd_departure_core(r, owner, temp, first);
    if (d == EIF_TMPRD_DEP_UNKNOWN) return d;
    return eif_tmprd_actual_hand(r, &last) && last == first ? d : EIF_TMPRD_DEP_UNKNOWN;
}
#endif
