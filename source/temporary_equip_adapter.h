#ifndef EIF_TEMPORARY_EQUIP_ADAPTER_H
#define EIF_TEMPORARY_EQUIP_ADAPTER_H
/* Provider-private adapter between the registered create-on-equip entry
 * (temporary_equip_entry.h) and the already tested switch adapter
 * (sample_swap_hook.h -> sample_equip_cancel.c). No export, no public ABI.
 *
 * What it does:
 *   - bind():   copies the provider-registered selector and resource into the switch
 *               configuration (eif_samples_config_init). Nothing names Samples here.
 *   - begin()/state_take(): match registration, the ACTUAL owner key read from the
 *               request record and the record pointer across the pair_enter_equip /
 *               A93E90 call. The state gate spends this once.
 *   - consumers: count the exact member reaching the incoming (9AAC0F) and final
 *               (A94D5B) consumers; the hook entries route explicit swaps.
 *   - finish(): a state receipt is NOT an equip. Success requires the switch module's
 *               EQUIPPED status, a held token, the exact spawned temporary seen by BOTH
 *               consumers, and the same owner/record/registration.
 *   - retire:   verified only when the exact temporary is retired through the module
 *               on an explicit swap and the persistent child row (identity, total) is
 *               unchanged. This file never writes a sample count.
 *
 * Native-backed reads (EifTmpAdNative.reads, temporary_equip_native_reads.h) supply:
 *   KEY_TO_IDENT, KEY_FROM_IDENT, ENTITY_FROM_KEY, RECORD_ORIGIN, READ_OWNER, READ_HELD_ROW,
 *   RESOLVE_ENTITY (liveness; object proof only with a member-table source).
 * IS_LOCAL_OWNER is supplied from the reads only when the provider set EifTmpReads.local (the
 * existing actor owner's proof); READ_HELD_ROW reports the ACTUAL hand from the held manager, not
 * owner row +16 (the selector 4/5 slot). They stay HELD (no native source here): READ_CHILD_ROW,
 * RETIRE_TEMPORARY, ORIGINAL, SITE_INSTALL. REQUEST_REFRESH is a separate presentation result and is not
 * required for an equip or swap: a missing/failed refresh is reported, never invented.
 * What it does not do: supply any native write. Every operation without a pinned contract
 * leaves the adapter not ready, so bind/begin refuse and no native call is made. */
#include <stdint.h>
#include <string.h>
#include "temporary_equip_entry.h"
#include "sample_swap_hook.h"
#include "temporary_equip_native_reads.h"
#include "temporary_equip_sites.h"

/* Operations the switch adapter needs, in the order a request first needs them. */
typedef enum {
    EIF_TMPAD_NEED_RECORD_OWNER_KEY,  /* record+0x00 full owner key (A92EBD, A94378 read it) */
    EIF_TMPAD_NEED_KEY_TO_IDENT,      /* full owner key -> (id, generation)                  */
    EIF_TMPAD_NEED_KEY_FROM_IDENT,
    EIF_TMPAD_NEED_ENTITY_FROM_KEY,   /* member key at A94C69 / 9AAC0F -> live identity      */
    EIF_TMPAD_NEED_IS_LOCAL_OWNER,
    EIF_TMPAD_NEED_RECORD_ORIGIN,     /* record == owner component + 0x3D0                   */
    EIF_TMPAD_NEED_READ_OWNER,
    EIF_TMPAD_NEED_READ_CHILD_ROW,    /* persistent attached child + Samples total           */
    EIF_TMPAD_NEED_READ_HELD_ROW,
    EIF_TMPAD_NEED_RESOLVE_ENTITY,
    EIF_TMPAD_NEED_RETIRE_TEMPORARY,
    EIF_TMPAD_NEED_REQUEST_REFRESH,
    EIF_TMPAD_NEED_ORIGINAL,          /* displaced A94340 call, run exactly once             */
    EIF_TMPAD_NEED_SITE_INSTALL,      /* detours at A93949/A954A5/A94C57/A94C69/9AAC0F/A94D5B */
    EIF_TMPAD_NEED_COUNT
} EifTmpAdNeed;

/* Operations with a pinned contract in this provider. Only the record's owner key
 * (stock +0x00, cross-checked against the registered owner binding) qualifies. The
 * original-byte HOSTs pin the call-site windows but author the key encoding, entity
 * table, rows, retire and refresh; nothing in the provider supplies them. */
#if defined(EIF_TMPAD_AUTHORED_FIXTURE_PINS)
#ifndef EIF_UTILITY_WHEEL_TEST_TEMPORARY
#error EIF_TMPAD_AUTHORED_FIXTURE_PINS is for the private offline test build only
#endif
#define EIF_TMPAD_PINNED_MASK ((1u<<EIF_TMPAD_NEED_COUNT)-1u) /* authored fixture, not native evidence */
#else
/* RECORD_OWNER_KEY: stock record +0. ORIGINAL and SITE_INSTALL: temporary_equip_sites.asm shims and
 * temporary_equip_site_install.h, proved offline over the retained original bytes (native_sites_*_host.py). Offline
 * proof is not live acceptance; READ_CHILD_ROW stays unpinned (generic entries need no child). */
#define EIF_TMPAD_PINNED_MASK ((1u<<EIF_TMPAD_NEED_RECORD_OWNER_KEY)|(1u<<EIF_TMPAD_NEED_ORIGINAL)|(1u<<EIF_TMPAD_NEED_SITE_INSTALL))
#endif

/* Needs a bound native-reads provider supplies (see header). */
#define EIF_TMPAD_BIT(n) (1u<<(n))
#define EIF_TMPAD_READS_MASK (EIF_TMPAD_BIT(EIF_TMPAD_NEED_KEY_TO_IDENT)|EIF_TMPAD_BIT(EIF_TMPAD_NEED_KEY_FROM_IDENT)|\
    EIF_TMPAD_BIT(EIF_TMPAD_NEED_ENTITY_FROM_KEY)|EIF_TMPAD_BIT(EIF_TMPAD_NEED_RECORD_ORIGIN)|\
    EIF_TMPAD_BIT(EIF_TMPAD_NEED_READ_OWNER)|EIF_TMPAD_BIT(EIF_TMPAD_NEED_READ_HELD_ROW)|\
    EIF_TMPAD_BIT(EIF_TMPAD_NEED_RESOLVE_ENTITY))
/* Presentation (fill/blink) is a separate result, not a readiness or equip requirement. */
#define EIF_TMPAD_OPTIONAL_MASK EIF_TMPAD_BIT(EIF_TMPAD_NEED_REQUEST_REFRESH)

typedef enum { EIF_TMPAD_PRES_NONE = 0, EIF_TMPAD_PRES_REFRESH_OK, EIF_TMPAD_PRES_REFRESH_FAILED,
               EIF_TMPAD_PRES_UNAVAILABLE } EifTmpAdPresentation;

#define EIF_TMPAD_PASS (-1) /* adapter not configured: stock proceeds, nothing was done */

typedef struct {
    const eif_samples_ops* ops;      /* reads and authored retire/refresh */
    const SwWorld* world;
    void (*original)(void* ctx, uint8_t* record, SwPath path);
    void* original_ctx;
    int sites_installed;             /* set only by a pinned detour installer (none exists) */
    EifTmpReads* reads;              /* native-backed read side; NULL = none */
    int child_optional;              /* generic entry: no attached child is required, read or counted */
    /* Optional provider decision: is the owner's current NON-empty hand a supported member (selector, hand entity)? */
    int (*held_supported)(void* user, uint32_t selector, uint32_t hand_key);
    void* held_user;
} EifTmpAdNative;

typedef struct {
    unsigned open;                   /* 1 while one queued request is in flight */
    const void* record;              /* the exact action record the state gate took */
    uint32_t owner_key;
    uint64_t owner_incarnation;
    uint32_t selector;               /* the dedicated selector natively pending */
    uint32_t previous;               /* stock selector 1..6 in hand when the request began (0 = none, abort unavailable) */
    uint64_t started;                /* caller clock, milliseconds */
    unsigned opened_total,retired_total,aborted_total;
    unsigned seen[16];               /* ordinary native observations of the dedicated selector while in flight, by bridge kind (XR_OUT..XR_APPLY_REQUESTED) */
    uint32_t last_mode,last_phase,last_pending;   /* the record words as last logged */
    unsigned refused;                /* 026: a creation call was refused before any native effect; the tick asks once for the previous item */
    unsigned creations;              /* 026: creation calls admitted for this request */
    unsigned refuse_step;            /* 026: which admission check refused the creation call (1 owner lane, 2 identity/session, 3 record, 4 owner key, 5 registration, 6 selected hand, 7 owner read gate, 8 begin, 9 state take) */
    unsigned windows;                /* 026: creation windows seen for the in-flight record (FRESH or EXISTING) */
    uint32_t hand_selected, hand_member;   /* 026: the registered-utility hand the request was admitted against (0 = none/stock); the stow leaves it in the row until A94340 withdraws it */
} EifTmpAdDeferred;

typedef struct EifTmpAdapter {
    EifTmpAdNative native;
    eif_samples_ops ops;             /* recording wrapper over native.ops, ctx = this */
    SwWorld world;                   /* composed: reads where attached, else native.world; ctx = this */
    eif_samples_config cfg;
    eif_samples_token tok;
    SwHook hook;
    uint32_t utility[2];             /* ordinary carried utility selectors (unchanged) */
    unsigned bound;
    EifEquipEntry entry;             /* the registered entry currently bound */
    /* invocation (one admitted request) */
    unsigned begun, state_taken, bad;
    const void* record;
    uint32_t owner_key;
    uint64_t owner_incarnation;
    eif_smp_ident owner;
    eif_smp_child_row child_before;
    unsigned calls0;
    /* receipts */
    unsigned incoming_seen, final_seen;
    eif_smp_ident incoming_member, final_member;
    /* EIF-SAMPLES-029 receipts per consumer (0 incoming 9AAC33, 1 final A94D62): calls, the step that decided the last call (1 unbound/no cfg, 2 no witness member key,
     * 3 admission state refused, 4 key not resolvable, 5 counted), the hook witness flags (1 spawn_armed 2 current_record 4 bound_valid) and the row's held-slot key. */
    unsigned consumer_calls[2], consumer_step[2], consumer_flags[2], consumer_slot[2], consumer_key[2];
    unsigned hold_open, equipped, swap_verified, equip_refused;
    eif_smp_ident held_temp;
    unsigned retire_calls, retire_ok, refresh_calls;
    eif_smp_ident retired_temp, retired_owner;
    /* presentation and departure are separate from the equip/swap result */
    EifTmpAdPresentation presentation;
    unsigned refresh_unavailable;
    EifTmpRdDeparture departure;
    unsigned swap_unwitnessed;
    uint32_t begin_hand_selected, begin_hand_member;   /* 026: the actual hand read at begin (reads armed); copied into the in-flight request if native queues it */
    unsigned settled_receipt_due;    /* 026: one follow-up receipt line after the first owner tick that follows a creation */
    unsigned window_open;            /* 026: inside one admitted creation call: the unchanged admitted utility hand is accepted without a capture that cannot settle mid-transition */
    unsigned departed_observed;      /* 026: holds closed by observing the native departure (no native call) */
    /* EIF-SAMPLES-025: a request that native QUEUED (the state call returned with the transition pending and no creation) is neither a held temporary nor a failed
     * draw. It is one bounded in-flight record: same registration, owner, record and selector, no member. It never sets hold_open and never carries a token. */
    EifTmpAdDeferred deferred;
} EifTmpAdapter;

static int eif_tmpad_have(const EifTmpAdapter* a, unsigned need)
{
    const EifTmpAdNative* n = &a->native;
    const SwWorld* w = n->world;
    const eif_samples_ops* o = n->ops;
    if (need >= EIF_TMPAD_NEED_COUNT) return 0;
    if (n->child_optional && need == EIF_TMPAD_NEED_READ_CHILD_ROW) return 1; /* nothing to read in this mode */
    if (n->reads && need == EIF_TMPAD_NEED_IS_LOCAL_OWNER && n->reads->local) return eif_tmprd_complete(n->reads);
    if (n->reads && (EIF_TMPAD_READS_MASK & (1u << need))) return eif_tmprd_complete(n->reads);
    if (!(EIF_TMPAD_PINNED_MASK & (1u << need))) return 0;
    switch (need) {
    case EIF_TMPAD_NEED_RECORD_OWNER_KEY: return 1;
    case EIF_TMPAD_NEED_KEY_TO_IDENT: return w && w->key_to_ident;
    case EIF_TMPAD_NEED_KEY_FROM_IDENT: return w && w->key_from_ident;
    case EIF_TMPAD_NEED_ENTITY_FROM_KEY: return w && w->entity_from_key;
    case EIF_TMPAD_NEED_IS_LOCAL_OWNER: return w && w->is_local_owner;
    case EIF_TMPAD_NEED_RECORD_ORIGIN: return w && w->record_origin;
    case EIF_TMPAD_NEED_READ_OWNER: return o && o->read_owner;
    case EIF_TMPAD_NEED_READ_CHILD_ROW: return o && o->read_child_row;
    case EIF_TMPAD_NEED_READ_HELD_ROW: return o && o->read_held_row;
    case EIF_TMPAD_NEED_RESOLVE_ENTITY: return o && o->resolve_entity;
    case EIF_TMPAD_NEED_RETIRE_TEMPORARY: return o && o->retire_temporary;
    case EIF_TMPAD_NEED_REQUEST_REFRESH: return o && o->request_refresh;
    case EIF_TMPAD_NEED_ORIGINAL: return n->original != NULL;
    case EIF_TMPAD_NEED_SITE_INSTALL: return n->sites_installed != 0;
    }
    return 0;
}

/* An operation the adapter may do without. REQUEST_REFRESH is always optional. RETIRE_TEMPORARY is
 * optional only while native reads can WITNESS departure (eif_tmpad_after_swap then accepts a fresh
 * DETACHED/INCARNATION_ENDED read and never needs a write): a retirement is a native write and is
 * added only if the original swap is shown to leave the temporary behind. */
static int eif_tmpad_optional(const EifTmpAdapter* a, unsigned need)
{
    if (EIF_TMPAD_OPTIONAL_MASK & (1u << need)) return 1;
    return need == EIF_TMPAD_NEED_RETIRE_TEMPORARY && a->native.reads && eif_tmprd_complete(a->native.reads);
}

/* First operation without a pinned, present implementation; EIF_TMPAD_NEED_COUNT if none. */
static unsigned eif_tmpad_first_missing(const EifTmpAdapter* a)
{
    unsigned i;
    if (!a) return 0;
    for (i = 0; i < EIF_TMPAD_NEED_COUNT; ++i)
        if (!eif_tmpad_optional(a, i) && !eif_tmpad_have(a, i)) return i;
    return EIF_TMPAD_NEED_COUNT;
}

/* Bit set of every required operation still missing (diagnostics only, same rule as above). */
static unsigned eif_tmpad_missing_mask(const EifTmpAdapter* a)
{
    unsigned i, m = 0;
    if (!a) return (1u << EIF_TMPAD_NEED_COUNT) - 1u;
    for (i = 0; i < EIF_TMPAD_NEED_COUNT; ++i)
        if (!eif_tmpad_optional(a, i) && !eif_tmpad_have(a, i)) m |= 1u << i;
    return m;
}

static int eif_tmpad_ready(const EifTmpAdapter* a)
{
    return a && eif_tmpad_first_missing(a) == EIF_TMPAD_NEED_COUNT;
}

/* ---- wrappers: native-backed reads where attached, else the supplied base ops ----- */
#define EIF_TMPAD_BASE(c) (((EifTmpAdapter*)(c))->native.ops)
#define EIF_TMPAD_READS(c) (((EifTmpAdapter*)(c))->native.reads)
static bool eif_tmpad_w_read_owner(void* c, uint32_t id, eif_smp_ident* cur)
{
    const eif_samples_ops* b = EIF_TMPAD_BASE(c);
    if (EIF_TMPAD_READS(c)) return eif_tmprd_read_owner(EIF_TMPAD_READS(c), id, cur);
    return b && b->read_owner && b->read_owner(b->ctx, id, cur);
}
/* The persistent child row has no native reader here: always the base op, else refused. */
static bool eif_tmpad_w_read_child_row(void* c, eif_smp_ident o, eif_smp_child_row* out)
{
    const eif_samples_ops* b = EIF_TMPAD_BASE(c);
    return b && b->read_child_row && b->read_child_row(b->ctx, o, out);
}
static bool eif_tmpad_w_read_held_row(void* c, eif_smp_ident o, eif_smp_held_row* out)
{
    const eif_samples_ops* b = EIF_TMPAD_BASE(c);
#ifdef EIF_W032_HELD_RULE
    if (EIF_TMPAD_READS(c)) {
        const EifTmpAdapter* a = c;
        EIF_TMPAD_READS(c)->temp_selector = a->cfg.valid ? a->cfg.sample_selector : 0u;
        EIF_TMPAD_READS(c)->temp_key = !a->cfg.valid ? 0u : a->hook.bound_valid ? a->hook.bound_temp.id : a->tok.active ? a->tok.temp.id :
            a->hook.last_bound_valid ? a->hook.last_bound.id : 0u;   /* the equip check runs after the witness is dropped and before the token opens; cleared when the hold closes */
    }
#endif
    if (EIF_TMPAD_READS(c)) return eif_tmprd_read_held_row(EIF_TMPAD_READS(c), o, out);
    return b && b->read_held_row && b->read_held_row(b->ctx, o, out);
}
static bool eif_tmpad_w_held_supported(void* c, eif_smp_ident o, const eif_smp_held_row* row)
{
    const EifTmpAdNative* n = &((const EifTmpAdapter*)c)->native;
    uint32_t slot = 0;
    if (!row || !row->row_valid || row->empty || row->member.id == 0u) return false;
    /* A stock weapon physically held: the actual hand (held manager, already liveness-checked by the held read) must be the
     * entity the OWNER ROW names in the slot of the selected stock selector. A hand that disagrees with the selection refuses. */
    {
        const EifTmpAdapter* ad = (const EifTmpAdapter*)c;
        if (ad->window_open && row->selected > 6u && row->selected == ad->deferred.hand_selected && row->member.id == ad->deferred.hand_member) return true;   /* 026 */
    }
    if (row->selected >= 1u && row->selected <= 6u)
        return n->reads && eif_tmprd_selector_slot(n->reads, o, row->selected, &slot) && slot == row->member.id;
    /* Anything above the stock range must be a current registered member that is really in hand (provider decision). */
    return n->held_supported && n->held_supported(n->held_user, row->selected, row->member.id) != 0;
}
static bool eif_tmpad_w_resolve(void* c, uint32_t id, eif_smp_entity* out)
{
    const eif_samples_ops* b = EIF_TMPAD_BASE(c);
    if (EIF_TMPAD_READS(c)) return eif_tmprd_resolve_entity(EIF_TMPAD_READS(c), id, out);
    return b && b->resolve_entity && b->resolve_entity(b->ctx, id, out);
}
/* equip/exit are never taken from the base: the hook's bridge runs the displaced original. */
static eif_smp_native_status eif_tmpad_w_equip(void* c, eif_smp_ident o, uint64_t r, uint32_t f,
                                               uint32_t cf, eif_smp_ident* t)
{ (void)c; (void)o; (void)r; (void)f; (void)cf; memset(t, 0, sizeof *t); return EIF_SMP_NATIVE_REFUSED; }
static eif_smp_native_status eif_tmpad_w_exit(void* c, eif_smp_ident o, eif_smp_exit_kind k, uint32_t to)
{ (void)c; (void)o; (void)k; (void)to; return EIF_SMP_NATIVE_REFUSED; }
/* Retire is a native write that stays held: no base op means refused, and nothing here
 * ever calls it to make up for a departure nobody observed. */
static eif_smp_native_status eif_tmpad_w_retire(void* c, eif_smp_ident o, eif_smp_ident t)
{
    EifTmpAdapter* a = c;
    eif_smp_native_status s = EIF_SMP_NATIVE_REFUSED;
    if (a->native.ops && a->native.ops->retire_temporary)
        s = a->native.ops->retire_temporary(a->native.ops->ctx, o, t);
    ++a->retire_calls;
    a->retired_temp = t;
    a->retired_owner = o;
    if (s == EIF_SMP_NATIVE_OK) ++a->retire_ok;
    return s;
}
/* No refresh is ever fabricated: an absent op is a failed, unavailable refresh. */
static bool eif_tmpad_w_refresh(void* c, eif_smp_ident o, eif_smp_ident t)
{
    EifTmpAdapter* a = c;
    ++a->refresh_calls;
    if (!a->native.ops || !a->native.ops->request_refresh) { ++a->refresh_unavailable; return false; }
    return a->native.ops->request_refresh(a->native.ops->ctx, o, t);
}

/* ---- composed SwWorld (ctx = adapter) ---------------------------------------------- */
static bool eif_tmpad_k2i(void* c, uint32_t key, eif_smp_ident* out)
{
    EifTmpAdapter* a = c;
    if (out) { out->id = 0; out->generation = 0; }
    if (!a || !out) return false;
    if (a->native.reads) return eif_tmprd_key_to_ident(a->native.reads, key, out);
    return a->native.world && a->native.world->key_to_ident &&
           a->native.world->key_to_ident(a->native.world->ctx, key, out);
}
static uint32_t eif_tmpad_i2k(void* c, eif_smp_ident id)
{
    EifTmpAdapter* a = c;
    if (!a) return 0u;
    if (a->native.reads) return eif_tmprd_key_from_ident(a->native.reads, id);
    return a->native.world && a->native.world->key_from_ident ?
           a->native.world->key_from_ident(a->native.world->ctx, id) : 0u;
}
static bool eif_tmpad_e2k(void* c, uint32_t key, eif_smp_ident* out)
{
    EifTmpAdapter* a = c;
    if (out) { out->id = 0; out->generation = 0; }
    if (!a || !out) return false;
    if (a->native.reads) return eif_tmprd_entity_from_key(a->native.reads, key, out);
    return a->native.world && a->native.world->entity_from_key &&
           a->native.world->entity_from_key(a->native.world->ctx, key, out);
}
static bool eif_tmpad_rorigin(void* c, eif_smp_ident owner, const uint8_t* record)
{
    EifTmpAdapter* a = c;
    if (!a) return false;
    if (a->native.reads) return eif_tmprd_record_origin(a->native.reads, owner, record);
    return a->native.world && a->native.world->record_origin &&
           a->native.world->record_origin(a->native.world->ctx, owner, record);
}
/* Taken from the reads only through the provider's local-actor callback (the existing actor
 * owner's proof, joined with the owner gate); otherwise the base world, else refused. */
static bool eif_tmpad_islocal(void* c, eif_smp_ident owner)
{
    EifTmpAdapter* a = c;
    if (a && a->native.reads && a->native.reads->local) return eif_tmprd_is_local(a->native.reads, owner) != 0;
    return a && a->native.world && a->native.world->is_local_owner &&
           a->native.world->is_local_owner(a->native.world->ctx, owner);
}

/* The wrapper table must be complete for the hook; whether it may be USED is eif_tmpad_ready. */
static void eif_tmpad_init(EifTmpAdapter* a, EifTmpAdNative native, uint32_t utility_a, uint32_t utility_b)
{
    memset(a, 0, sizeof *a);
    a->native = native;
    a->utility[0] = utility_a;
    a->utility[1] = utility_b;
    a->ops.ctx = a;
    a->ops.read_owner = eif_tmpad_w_read_owner;
    a->ops.read_child_row = eif_tmpad_w_read_child_row;
    a->ops.child_optional = native.child_optional != 0;
    a->ops.read_held_row = eif_tmpad_w_read_held_row;
    a->ops.held_supported = (native.held_supported || native.reads) ? eif_tmpad_w_held_supported : NULL;
    a->ops.resolve_entity = eif_tmpad_w_resolve;
    a->ops.equip_temporary_held = eif_tmpad_w_equip;
    a->ops.native_exit = eif_tmpad_w_exit;
    a->ops.retire_temporary = eif_tmpad_w_retire;
    a->ops.request_refresh = eif_tmpad_w_refresh;
    a->world.ctx = a;
    a->world.key_to_ident = eif_tmpad_k2i;
    a->world.key_from_ident = eif_tmpad_i2k;
    a->world.entity_from_key = eif_tmpad_e2k;
    a->world.record_origin = eif_tmpad_rorigin;
    a->world.is_local_owner = eif_tmpad_islocal;
    a->hook.cfg = &a->cfg;
    a->hook.tok = &a->tok;
    a->hook.ops = &a->ops;
    a->hook.world = &a->world;
    a->hook.original = native.original;
    a->hook.original_ctx = native.original_ctx;
}

static int eif_tmpad_record_owner(const void* record, uint32_t* out)
{
    if (!record || !out) return 0;
    memcpy(out, (const uint8_t*)record + SW_REC_OWNER, sizeof *out);
    return 1;
}

/* Binder seam. Refuses unless every required operation is pinned and present, so the
 * configuration is never published for an adapter that cannot complete the equip. */
static int eif_tmpad_bind(void* ctx, const EifEquipEntry* e)
{
    EifTmpAdapter* a = ctx;
    eif_samples_config c;
    if (!a || !e || a->bound || a->begun || a->tok.active || a->hold_open || a->deferred.open || !eif_tmpad_ready(a)) return 0;
    if (eif_samples_config_init(&c, e->selector, a->utility[0], a->utility[1], e->resource) != EIF_SMP_CFG_OK) return 0;
    c.leave_partial = true;   /* EIF-SAMPLES-028: never retire or exit natively after a partial/unverified creation */
    a->cfg = c;
    a->entry = *e;
    a->bound = 1;
    return 1;
}

/* Never drops a configuration an open hold still needs for its swap/recovery. */
static void eif_tmpad_unbind(void* ctx, const EifEquipEntry* e)
{
    EifTmpAdapter* a = ctx;
    (void)e;
    if (!a || a->tok.active || a->hold_open || a->deferred.open) return;
    if (a->native.reads) eif_tmprd_disarm(a->native.reads);
    memset(&a->cfg, 0, sizeof a->cfg);
    memset(&a->entry, 0, sizeof a->entry);
    a->bound = 0;
    a->begun = a->state_taken = a->bad = 0;
}

static EifTmpBinder eif_tmpad_binder(EifTmpAdapter* a)
{
    EifTmpBinder b;
    b.bind = eif_tmpad_bind;
    b.unbind = eif_tmpad_unbind;
    b.ctx = a;
    return b;
}

/* Wheel gate, after bind: pin the registration, the actual owner and the record. */
static int eif_tmpad_begin(EifTmpAdapter* a, const EifEquipEntry* e, const void* record,
                           uint32_t owner_key, uint64_t owner_incarnation)
{
    eif_smp_ident owner = {0, 0};
    eif_smp_child_row row;
    memset(&row, 0, sizeof row);
    if (!a || !e || !record || !owner_key || owner_key == UINT32_MAX || !owner_incarnation ||
        a->begun || a->tok.active || a->hold_open || !a->bound || !a->cfg.valid || !eif_tmpad_ready(a)) return 0;
    if (a->entry.selector != e->selector || a->entry.registration != e->registration ||
        a->entry.resource != e->resource || a->cfg.sample_selector != e->selector ||
        a->cfg.container_resource != e->resource) return 0;
    /* Native-backed reads bind the owner gate (full key, record, incarnation, session, thread)
     * before any identity is converted; every refusal below disarms it again. */
    if (a->native.reads && !eif_tmprd_arm(a->native.reads, record, owner_key, owner_incarnation, e->resource)) return 0;
    if (!a->world.key_to_ident(a->world.ctx, owner_key, &owner) || !eif_smp_usable(owner) ||
        !a->world.record_origin(a->world.ctx, owner, (const uint8_t*)record) ||
        !a->world.is_local_owner(a->world.ctx, owner) ||
        (!a->ops.child_optional && (!a->ops.read_child_row(a->ops.ctx, owner, &row) || !row.row_valid))) {
        if (a->native.reads) eif_tmprd_disarm(a->native.reads);
        return 0;
    }
    a->begin_hand_selected = a->begin_hand_member = 0u;
    {
        eif_smp_held_row hand;
        memset(&hand, 0, sizeof hand);
        if (a->ops.read_held_row && a->ops.read_held_row(a->ops.ctx, owner, &hand) && hand.row_valid && !hand.empty) {
            a->begin_hand_selected = hand.selected; a->begin_hand_member = hand.member.id;
        }
    }
    a->record = record;
    a->owner_key = owner_key;
    a->owner_incarnation = owner_incarnation;
    a->owner = owner;
    a->child_before = row;
    a->calls0 = a->hook.original_calls;
    a->incoming_seen = a->final_seen = 0;
    memset(a->consumer_calls, 0, sizeof a->consumer_calls); memset(a->consumer_step, 0, sizeof a->consumer_step);
    memset(a->consumer_flags, 0, sizeof a->consumer_flags); memset(a->consumer_slot, 0, sizeof a->consumer_slot); memset(a->consumer_key, 0, sizeof a->consumer_key);
    memset(&a->held_temp, 0, sizeof a->held_temp);
    memset(&a->retired_temp, 0, sizeof a->retired_temp);
    memset(&a->incoming_member, 0, sizeof a->incoming_member);
    memset(&a->final_member, 0, sizeof a->final_member);
    a->state_taken = a->bad = 0;
    a->presentation = EIF_TMPAD_PRES_NONE;
    a->refresh_unavailable = 0;
    a->departure = EIF_TMPRD_DEP_UNKNOWN;
    a->begun = 1;
    return 1;
}

/* State gate: same registration, same actual owner key, same record, same incarnation,
 * once. A second call or any mismatch poisons the invocation so finish() refuses. */
static int eif_tmpad_state_take(EifTmpAdapter* a, const EifEquipEntry* e, const void* record,
                                uint32_t requested, uint32_t owner_key, uint64_t owner_incarnation)
{
    int ok;
    if (!a || !e) return 0;
    ok = a->begun && !a->state_taken && !a->bad && a->record == record && a->owner_key == owner_key &&
         a->owner_incarnation == owner_incarnation && a->entry.selector == requested &&
         e->selector == requested && e->registration == a->entry.registration && e->resource == a->entry.resource &&
         (!a->native.reads || eif_tmpad_islocal(a, a->owner)); /* confirmation re-joins the local actor */
    if (a->begun && (a->state_taken || !ok)) a->bad = 1;
    if (a->begun) a->state_taken = 1;
    return ok;
}

/* Consumer shims. `final` selects A94D5B over 9AAC0F. The module's own qualification
 * decides the member; the adapter only records which exact member each consumer got. */
static uint32_t eif_tmpad_consumer(EifTmpAdapter* a, uint32_t requested, uint32_t row_member_key, int final)
{
    uint32_t key;
    eif_smp_ident m = {0, 0};
    if (!a || !a->bound || !a->cfg.valid) return 0u;
    key = sw_consumer_member(&a->hook, requested, row_member_key);
    {   /* receipt only: which step decided, with the witness flags and operands as they were at this call */
        unsigned i = final ? 1u : 0u;
        ++a->consumer_calls[i]; a->consumer_slot[i] = row_member_key; a->consumer_key[i] = key;
        a->consumer_flags[i] = (a->hook.spawn_armed ? 1u : 0u) | (a->hook.current_record ? 2u : 0u) | (a->hook.bound_valid ? 4u : 0u);
        a->consumer_step[i] = !key ? 2u : !(a->begun && a->state_taken && !a->bad && requested == a->cfg.sample_selector) ? 3u : 5u;
    }
    if (key && a->begun && a->state_taken && !a->bad && requested == a->cfg.sample_selector &&
        (!a->native.reads || eif_tmpad_islocal(a, a->owner)) &&
        a->world.entity_from_key(a->world.ctx, key, &m)) {
        if (final) { ++a->final_seen; a->final_member = m; }
        else { ++a->incoming_seen; a->incoming_member = m; }
    }
    return key;
}

/* Event window (9AACBC), now owned by the existing XR_LABEL bridge (EIF-SAMPLES-022): the SAME member witness the incoming consumer uses
 * (sw_consumer_member: exact bound owner/record/spawned temporary inside the admitted original, or the committed hold's exact held member),
 * but it records no receipt (the equip needs incoming+final receipts only) and never answers for any other selector. Returns the member key, or 0 = refuse. */
static uint32_t eif_tmpad_event_member(EifTmpAdapter* a, uint32_t selector, uint32_t row_member_key)
{
    uint32_t key;
    if (!a || !a->bound || !a->cfg.valid || selector != a->cfg.sample_selector) return 0u;
    if (a->begun && (!a->state_taken || a->bad)) return 0u;   /* inside an invocation only after its state gate, never once poisoned */
    key = sw_consumer_member(&a->hook, selector, row_member_key);
    if (key && a->begun && a->native.reads && !eif_tmpad_islocal(a, a->owner)) return 0u;
    return key;
}

/* Handoff join for native-backed reads: the local actor, owner gate and the ACTUAL hand all name
 * the same owner and the exact temporary, with the registered selector selected. Row +16 is never
 * consulted. Without native reads (authored module state) this adds nothing. */
static int eif_tmpad_joined(EifTmpAdapter* a)
{
    eif_smp_held_row h;
    eif_smp_ident cur = {0, 0};
    if (!a->native.reads) return 1;
    memset(&h, 0, sizeof h);
    return eif_tmpad_islocal(a, a->owner) && eif_tmprd_owner_ident(a->native.reads, &cur) &&
           eif_smp_eq(cur, a->owner) && a->ops.read_held_row(a->ops.ctx, a->owner, &h) &&
           h.row_valid && !h.empty && h.selected == a->cfg.sample_selector &&
           eif_smp_eq(h.member, a->tok.temp);
}

/* End of the admitted request. Equipped only when the exact spawned temporary reached
 * the module (held token) AND both consumers, for the registered owner/record. */
static int eif_tmpad_finish(EifTmpAdapter* a, const EifEquipEntry* e, const void* record,
                            uint32_t owner_key, uint64_t owner_incarnation, int state_admitted)
{
    int ok = 0;
    if (!a) return 0;
    if (state_admitted && a->begun && a->state_taken && !a->bad && e && a->record == record &&
        a->owner_key == owner_key && a->owner_incarnation == owner_incarnation &&
        e->registration == a->entry.registration && e->selector == a->entry.selector &&
        a->tok.active && a->tok.phase == EIF_SMP_PHASE_HELD && eif_smp_usable(a->tok.temp) &&
        eif_smp_eq(a->tok.owner, a->owner) && eif_smp_eq(a->tok.child, a->child_before.child) &&
        (a->hook.last_status == EIF_SMP_S_EQUIPPED || a->hook.last_status == EIF_SMP_S_EQUIPPED_REFRESH_FAILED) &&
        a->hook.last_why == SW_WHY_EQUIP &&
        a->hook.original_calls == a->calls0 + 1u &&
        a->incoming_seen >= 1u && a->final_seen >= 1u &&
        eif_smp_eq(a->incoming_member, a->tok.temp) && eif_smp_eq(a->final_member, a->tok.temp) &&
        eif_tmpad_joined(a))
        ok = 1;
    a->hold_open = a->tok.active ? 1u : 0u; /* even an unverified hold is kept for recovery/swap */
    if (ok) {
        a->held_temp = a->tok.temp; ++a->equipped;
        /* Equipped and presented are different results: a refresh that failed or was never
         * supplied is reported as such and is never turned into a success. */
        a->presentation = a->hook.last_status == EIF_SMP_S_EQUIPPED ? EIF_TMPAD_PRES_REFRESH_OK :
                          a->refresh_unavailable ? EIF_TMPAD_PRES_UNAVAILABLE : EIF_TMPAD_PRES_REFRESH_FAILED;
    } else ++a->equip_refused;
    a->begun = a->state_taken = 0;
    if (!a->tok.active && a->native.reads) eif_tmprd_disarm(a->native.reads); /* an open hold keeps the gate for its swap witness */
    return ok;
}

/* After an explicit swap routed through the module. Verified only if the token ended, the
 * module reported the exit, the child's identity and count are unchanged, AND the departure
 * of the exact temporary was observed:
 *   native reads attached: a fresh read says DETACHED or INCARNATION_ENDED (leaving the held row alone
 *                          is not enough);
 *   no reads (authored):   the module's own retire of exactly that temporary succeeded.
 * An unwitnessed departure is counted, never compensated: this function calls no retire. */
static void eif_tmpad_after_swap(EifTmpAdapter* a)
{
    eif_smp_child_row row;
    int exited, witnessed;
    memset(&row, 0, sizeof row);
    if (!a || !a->hold_open || a->tok.active) return;
    a->hold_open = 0;
#ifdef EIF_W032_HELD_RULE
    a->hook.last_bound_valid = false;   /* the admission ended with the hold */
#endif
    exited = a->hook.last_status == EIF_SMP_S_EXITED || a->hook.last_status == EIF_SMP_S_EXITED_REFRESH_FAILED;
    if (a->native.reads) {
        a->departure = eif_tmprd_departure(a->native.reads, a->owner, a->held_temp);
        witnessed = eif_tmprd_departure_witnessed(a->departure) &&
                    (!a->retire_calls || (eif_smp_eq(a->retired_temp, a->held_temp) && eif_smp_eq(a->retired_owner, a->owner)));
    } else {
        witnessed = a->retire_ok >= 1u && eif_smp_eq(a->retired_temp, a->held_temp) &&
                    eif_smp_eq(a->retired_owner, a->owner);
    }
    if (exited) {
        a->presentation = a->hook.last_status == EIF_SMP_S_EXITED ? EIF_TMPAD_PRES_REFRESH_OK :
                          a->refresh_unavailable ? EIF_TMPAD_PRES_UNAVAILABLE : EIF_TMPAD_PRES_REFRESH_FAILED;
        /* generic mode: no child row exists to compare; the count check is a separate read-only USS step */
        if (witnessed && (a->ops.child_optional ||
            (a->ops.read_child_row(a->ops.ctx, a->owner, &row) && row.row_valid &&
             eif_smp_eq(row.child, a->child_before.child) && row.total == a->child_before.total)))
            ++a->swap_verified;
        else
            ++a->swap_unwitnessed;
    }
    eif_tmpad_unbind(a, NULL); /* the hold is gone: the next registration may bind */
}

/* C entry points for the selector-5 frame shims (EIF_TMPSITE_SPAWN at A94C57, EIF_TMPSITE_HANDOFF at A94C69).
 * They act only inside the admitted invocation (state gate spent, not poisoned) AND only while the module runs its
 * owned original (the hook's own armed/current-record guard); every other call is stock: the resource is returned
 * unchanged and nothing is bound. Selector 4/5 and carried draws therefore never see a changed operand. */
static uint64_t eif_tmpad_spawn(EifTmpAdapter* a, uint32_t allocated_key, uint64_t stock_resource)
{
    if (!a || !a->bound || !a->cfg.valid || !a->begun || !a->state_taken || a->bad) return stock_resource;
    return sw_spawn_issue(&a->hook, allocated_key, stock_resource);
}
/* Frame resource (A94AF6): the selector-5 frame uses one resource id for its table lookup, its registration call and its spawn.
 * Inside an admitted equip it is the registered resource; anywhere else the stock id passes through untouched. */
static uint64_t eif_tmpad_resource(EifTmpAdapter* a, uint64_t stock_resource)
{
    if (!a || !a->bound || !a->cfg.valid || !a->begun || !a->state_taken || a->bad) return stock_resource;
    return sw_spawn_resource(&a->hook, stock_resource);
}
/* Donor-branch admission (A94784): the registered selector enters the selector-5 creation frame only inside the
 * admitted invocation while the module's owned original runs; every other selector (stock 4/5/6 included) gets 0. */
static uint32_t eif_tmpad_admitted(EifTmpAdapter* a, uint32_t selector)
{
    uint32_t admitted;
    if (!a || !a->bound || !a->cfg.valid || !a->begun || !a->state_taken || a->bad) return 0u;
    admitted = sw_admitted_selector(&a->hook);
    return admitted != 0u && admitted == selector ? admitted : 0u;
}
/* EIF-SAMPLES-024: the request is in flight AFTER the state gate and BEFORE the original call (the A93430 desired-member lookup at A93589 runs there, upstream of the
 * FRESH window). eif_tmpad_admitted() is armed only during the original call, so it cannot serve that point. This witness is exact: the same invocation (begun, state
 * taken, not poisoned), the same action record the state gate took, and the dedicated selector. */
static uint32_t eif_tmpad_state_admitted(const EifTmpAdapter* a, const void* record, uint32_t selector)
{
    /* EIF-SAMPLES-026: while the delayed request is in flight native may re-evaluate the desired member (A93430 from the tick); that is the same request. */
    if (a && a->bound && a->cfg.valid && a->deferred.open && !a->deferred.refused && !a->begun && record && a->deferred.record == record &&
        selector != 0u && selector == a->cfg.sample_selector) return selector;
    if (!a || !a->bound || !a->cfg.valid || !a->begun || !a->state_taken || a->bad || !record || a->record != record) return 0u;
    return selector != 0u && selector == a->cfg.sample_selector ? selector : 0u;
}
/* EIF-SAMPLES-025: after the admitted state call returned WITHOUT a creation, native may have queued the request. Called by the wheel gate only, after
 * eif_tmpad_finish: no token, no hold, the same registration/owner/record as the invocation that just ended. Opens the single in-flight record. */
static int eif_tmpad_defer_open(EifTmpAdapter* a, const EifEquipEntry* e, const void* record, uint32_t owner_key, uint64_t owner_incarnation,
                                uint32_t previous, uint64_t now)
{
    if (!a || !e || !record || !a->bound || !a->cfg.valid || a->deferred.open || a->begun || a->tok.active || a->hold_open ||
        a->record != record || a->owner_key != owner_key || a->owner_incarnation != owner_incarnation ||
        e->registration != a->entry.registration || e->selector != a->cfg.sample_selector) return 0;
    a->deferred.open = 1; a->deferred.record = record; a->deferred.owner_key = owner_key; a->deferred.owner_incarnation = owner_incarnation;
    a->deferred.selector = e->selector; a->deferred.previous = previous; a->deferred.started = now; ++a->deferred.opened_total;
    memset(a->deferred.seen, 0, sizeof a->deferred.seen);
    a->deferred.last_mode = e->selector; a->deferred.last_phase = 1u; a->deferred.last_pending = e->selector;
    a->deferred.refused = a->deferred.creations = a->deferred.refuse_step = a->deferred.windows = 0u;
    a->deferred.hand_selected = a->deferred.hand_member = 0u;
    if (a->begin_hand_selected > 6u && a->begin_hand_selected != e->selector) {   /* the registered-utility hand this request was admitted against */
        a->deferred.hand_selected = a->begin_hand_selected; a->deferred.hand_member = a->begin_hand_member;
    }
    return 1;
}
/* The exact in-flight request: same record, owner, incarnation and the dedicated selector. A pending request is never a held temporary. */
static int eif_tmpad_defer_matches(const EifTmpAdapter* a, const void* record, uint32_t owner_key, uint64_t owner_incarnation)
{
    return a && a->deferred.open && a->bound && a->cfg.valid && record && a->deferred.record == record && a->deferred.owner_key == owner_key &&
           a->deferred.owner_incarnation == owner_incarnation && a->deferred.selector == a->cfg.sample_selector;
}
/* Close the record (completion elsewhere, withdrawal, mismatch, or after the one abort request). Releases the configuration through the normal unbind. */
static void eif_tmpad_defer_close(EifTmpAdapter* a, int aborted)
{
    if (!a || !a->deferred.open) return;
    a->deferred.open = 0; ++a->deferred.retired_total; if (aborted) ++a->deferred.aborted_total;
    a->deferred.record = NULL; a->deferred.selector = 0; a->deferred.previous = 0; a->deferred.hand_selected = a->deferred.hand_member = 0u; a->window_open = 0;
    eif_tmpad_unbind(a, NULL);
}
/* EIF-SAMPLES-026: close a hold by OBSERVING the native departure. Native removes the temporary itself on any ordinary withdrawal (A94340 -> 9AB740 on the held
 * slot), including paths outside the two creation windows (death, state cancel, a swap that never reached a hook). No native call is made here; a departure is
 * accepted only when the held row no longer names the exact temporary AND, with native reads attached, the fresh departure read is DETACHED/INCARNATION_ENDED. */
static int eif_tmpad_observe_departure(EifTmpAdapter* a)
{
    eif_smp_held_row h;
    eif_smp_ident cur = {0, 0};
    EifTmpRdDeparture dep = EIF_TMPRD_DEP_UNKNOWN;
    int orphaned = 0;
    if (!a || !a->hold_open || !a->tok.active || a->begun) return 0;
    memset(&h, 0, sizeof h);
    if (!a->ops.read_owner(a->ops.ctx, a->owner.id, &cur) || !eif_smp_eq(cur, a->owner)) orphaned = 1;   /* turnover: native cleanup owns it */
    if (!orphaned) {
        if (!a->ops.read_held_row(a->ops.ctx, a->owner, &h) || !h.row_valid) return 0;   /* unknown: keep */
        if (!h.empty && eif_smp_eq(h.member, a->tok.temp) && h.selected == a->cfg.sample_selector) return 0;   /* still held */
        if (a->native.reads) {
            dep = eif_tmprd_departure(a->native.reads, a->owner, a->tok.temp);
            if (!eif_tmprd_departure_witnessed(dep)) return 0;
        }
    }
    a->departure = dep;
    ++a->departed_observed;
    memset(&a->tok, 0, sizeof a->tok);
    a->hold_open = 0;
#ifdef EIF_W032_HELD_RULE
    a->hook.last_bound_valid = false;   /* the admission ended with the hold */
#endif
    eif_tmpad_unbind(a, NULL);
    return 1;
}
static void eif_tmpad_handoff(EifTmpAdapter* a, uint32_t owner_key, uint32_t member_key)
{
    if (!a || !a->bound || !a->cfg.valid || !a->begun || !a->state_taken || a->bad) return;
    sw_bind_handoff_keys(&a->hook, owner_key, member_key);
}

/* Hook entry points for the stock call sites. 0 consumed, 1 declined (stock no-request
 * path), EIF_TMPAD_PASS when nothing is configured (stock proceeds untouched).
 * The registered selector is admitted on the fresh path only inside the admitted
 * invocation, so a direct request for it cannot reach the module. */
static int eif_tmpad_route(EifTmpAdapter* a, uint8_t* record, SwPath path)
{
    uint32_t sel;
    int r;
    if (!a || !record || !a->bound || !a->cfg.valid) return EIF_TMPAD_PASS;
    sel = sw_u32(record, path == SW_PATH_FRESH ? SW_REC_REQUESTED : SW_REC_CURRENT);
    /* EIF-SAMPLES-026: BOTH creation windows need the invocation's admission (opened by the wheel gate for a synchronous creation, or by
     * pair_tmp_creation_begin for the delayed one). */
    if (sel == a->cfg.sample_selector && !(a->tok.active || a->hold_open) &&   /* with a hold the hook's duplicate check answers (consumed, nothing created) */
        !(a->begun && a->state_taken && !a->bad && a->record == record))
        return sw_decline(&a->hook, SW_WHY_MODULE_REFUSED);
    r = path == SW_PATH_FRESH ? sw_hook_fresh(&a->hook, record) : sw_hook_existing(&a->hook, record);
    if (sel != a->cfg.sample_selector) eif_tmpad_after_swap(a);
    return r;
}
static int eif_tmpad_fresh(EifTmpAdapter* a, uint8_t* record) { return eif_tmpad_route(a, record, SW_PATH_FRESH); }
static int eif_tmpad_existing(EifTmpAdapter* a, uint8_t* record) { return eif_tmpad_route(a, record, SW_PATH_EXISTING); }
#endif
