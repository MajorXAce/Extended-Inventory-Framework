/*
 * EIF Samples equip + explicit weapon-swap request hook (OFFLINE source).
 *
 * What this file is: the glue between the stock weapon-switch request record
 * and the frozen equip/swap module (sample_equip_cancel.c, byte-identical to the
 * accepted fixture). It decides, BEFORE the first stock mutation, whether a
 * request may reach the original native switch (A94340), and it runs that
 * original call exactly once on the paths it owns.
 *
 * What this file is not: a native patch, runtime proof, or an installed hook.
 * Every native effect (spawn, handoff, withdrawal, refresh) stays an authored
 * operation in the module's declared ops table. See REPORT.md for the limits.
 *
 * The stock request record (retained image, build 25480438):
 *   +0x00 owner key (full ID)       read by A92EBD, A94378
 *   +0x04 requested selector        read at A93935 (fresh path)
 *   +0x10 state; 1 = pending        tested at A951E8 (handler of the second path)
 *   +0x14 current selection         written at A9394C, compared at A9549F
 * It is embedded in the owner's actor component at +0x3D0 (A3E811..A3E858 passes
 * rsi+0x3D0 to A92EB0). Both callers of A94340 pass the same record.
 *
 * Two entry points mirror the two stock callers:
 *   sw_hook_fresh    at A93949, before the selector store at A9394C
 *   sw_hook_existing at A954A5, before the existing-record call at A954A8
 * The original A94340 call returns no status the hook can read, so the adapter
 * reports "ran" and the module's own post-checks decide success (a refused or
 * no-op switch ends as EXIT_INCOMPLETE / EQUIP_VERIFY_FAILED, never as success).
 * Return value: 0 = consumed (the original ran once or was deliberately skipped;
 * continue after the stock call), 1 = declined (take the stock no-request path:
 * A93957 for fresh, A954AF for existing). A decline never writes the record.
 */
#ifndef EIF_SAMPLE_SWAP_HOOK_H
#define EIF_SAMPLE_SWAP_HOOK_H

#include "sample_equip_cancel.c"

#define SW_REC_OWNER 0x00u
#define SW_REC_REQUESTED 0x04u
#define SW_REC_STATE 0x10u
#define SW_REC_CURRENT 0x14u
#define SW_COMPONENT_RECORD_OFFSET 0x3D0u

typedef enum {
    SW_PATH_FRESH = 1,
    SW_PATH_EXISTING = 2
} SwPath;

/* Why the hook did what it did. Logged; never a gameplay input. */
typedef enum {
    SW_WHY_NONE = 0,
    SW_WHY_UNRELATED,          /* not ours: stock request forwarded once, unchanged */
    SW_WHY_EQUIP,              /* private selector admitted and run */
    SW_WHY_SWAP,               /* explicit weapon request while Samples held */
    SW_WHY_NO_CONFIG,          /* declined: config/ops incomplete */
    SW_WHY_NO_ORIGIN,          /* declined: record not proven to be the owner's component record */
    SW_WHY_OWNER_KEY,          /* declined: owner key unusable or not a known incarnation */
    SW_WHY_NOT_LOCAL,          /* declined: owner is not the local avatar */
    SW_WHY_MODULE_REFUSED,     /* declined: the equip module refused before any native effect */
    SW_WHY_ALREADY_HELD,       /* declined: Samples already held for this owner */
    SW_WHY_EXISTING_STALE,     /* declined: creation call while a token exists that is not a valid hold (026: duplicate-only rule) */
    SW_WHY_EXISTING_HELD,      /* consumed without original: valid hold, no second spawn */
    SW_WHY_ORIGINAL_MISSING    /* declined: no original callback */
} SwWhy;

typedef struct {
    void *ctx;
    /* Full owner key from the record -> the identity it names (generation included).
     * False when the key is not a known live-or-stale incarnation. */
    bool (*key_to_ident)(void *ctx, uint32_t key, eif_smp_ident *out);
    /* True only for the local avatar admitted by the local-owner path. */
    bool (*is_local_owner)(void *ctx, eif_smp_ident owner);
    /* True only when `record` is the actor-component record of `owner`
     * (component + SW_COMPONENT_RECORD_OFFSET). Missing = fail closed. */
    bool (*record_origin)(void *ctx, eif_smp_ident owner, const uint8_t *record);
    /* Entity key (member) -> the entity incarnation it names. Needed to bind the
     * handoff member; missing = the handoff is never bound (equip cannot complete). */
    bool (*entity_from_key)(void *ctx, uint32_t key, eif_smp_ident *out);
    /* Inverse of key_to_ident/entity_from_key: the full 32-bit key the stock code holds. */
    uint32_t (*key_from_ident)(void *ctx, eif_smp_ident id);
} SwWorld;

typedef struct {
    const eif_samples_config *cfg;
    eif_samples_token *tok;
    const eif_samples_ops *ops;     /* module reads + authored native ops */
    const SwWorld *world;
    /* Runs the original selector store and A94340 call for this record exactly
     * once (fresh path) or the original A94340 call (existing path). */
    void (*original)(void *ctx, uint8_t *record, SwPath path);
    void *original_ctx;
    /* Observed state (HOST receipts). */
    unsigned original_calls;
    unsigned declined;
    SwWhy last_why;
    eif_samples_status last_status;
    eif_samples_result last_result;   /* EIF-SAMPLES-028: the module result of the last dispatch (verification detail receipt) */
    /* In-flight witness: the fresh member and its owner, bound at the handoff and valid ONLY
     * inside the original invocation that produced them. Cleared on normal exit and on unwind. */
    eif_smp_ident bound_temp, bound_owner;
    bool bound_valid;
    /* Creation provenance for the selector-5 frame, valid ONLY inside the invocation that saw it.
     * A94C50 allocates the key (EAX), A94C57..A94C61 pass that same key (EDX, saved in EBX) and the
     * resource to FDC140, and reaching A94C69 is the only evidence the call returned normally. */
    uint32_t spawn_key;
    uint64_t spawn_resource;
    bool spawn_issued, spawn_conflict;
    /* Receipt of the last completed invocation, read by the equip adapter; never a consumer input. */
    eif_smp_ident last_bound;
    bool last_bound_valid;
    /* EIF-SAMPLES-029 receipt: the spawn witness as it stood when the invocation unwound (before sw_unwind clears it); never a consumer input. */
    unsigned last_spawn_issued, last_spawn_conflict, last_spawn_key, last_spawn_resource_ok, last_spawn_valid;
    unsigned reentry_refused;
    bool spawn_armed;               /* an admitted private equip is running its original call */
    uint8_t *current_record;
} SwHook;

static uint32_t sw_u32(const uint8_t *p, uint32_t at)
{
    uint32_t v;
    memcpy(&v, p + at, sizeof v);
    return v;
}

/* Handoff observation (A94C69, call to 9AB950): the owner key and the member the
 * stock path is about to hold. Only accepted while an admitted private equip is running
 * its original call (current_record set and spawn_armed) for the same owner; anything else is ignored, never remembered. */
static void sw_bind_handoff(SwHook *h, eif_smp_ident owner_full, eif_smp_ident member_full)
{
    eif_smp_ident rec_owner = {0, 0};
    if (!h || !h->current_record || !h->spawn_armed) return; /* only during an admitted private equip */
    /* Creation proof: this exact key was allocated and handed to the spawn call with the admitted
     * Samples resource inside this invocation, and the call returned (we are past it). A resolvable
     * same-owner key, a matching resource or a matching generation alone is not creation. */
    if (!h->spawn_issued || h->spawn_conflict || !h->cfg || !h->cfg->valid || h->cfg->container_resource == 0u ||
        h->spawn_resource != h->cfg->container_resource || !h->world || !h->world->key_from_ident ||
        h->world->key_from_ident(h->world->ctx, member_full) != h->spawn_key)
        return;
    /* The persistent attached child owns the counts and is never the temporary, whatever key a
     * caller announces (the lead's reached counterexample): refuse it before anything is bound. */
    {
        eif_smp_child_row crow;
        memset(&crow, 0, sizeof crow);
        if (h->ops && h->ops->child_optional) {
            if (member_full.id == owner_full.id) return; /* no child to compare; the owner is never the member */
        } else if (!h->ops || !h->ops->read_child_row || !h->ops->read_child_row(h->ops->ctx, owner_full, &crow) ||
            !crow.row_valid || eif_smp_eq(crow.child, member_full) || member_full.id == owner_full.id)
            return;
    }
    if (!h->world->key_to_ident(h->world->ctx, sw_u32(h->current_record, SW_REC_OWNER), &rec_owner)) return;
    if (!eif_smp_eq(rec_owner, owner_full) || !eif_smp_usable(member_full)) return;
    h->bound_temp = member_full;
    h->bound_owner = owner_full;
    h->bound_valid = true;
}

/* Same binding from the raw stock operands at A94C69: the action context's owner
 * key ([r13+8]) and the member key the stock path holds in EBX. */
static void sw_bind_handoff_keys(SwHook *h, uint32_t owner_key, uint32_t member_key)
{
    eif_smp_ident owner = {0, 0}, member = {0, 0};
    /* The armed/owned-original guard lives in sw_bind_handoff, the single place that binds. */
    if (!h || !h->world || !h->world->key_to_ident || !h->world->entity_from_key) return;
    if (!h->world->key_to_ident(h->world->ctx, owner_key, &owner)) return;
    if (!h->world->entity_from_key(h->world->ctx, member_key, &member)) return;
    sw_bind_handoff(h, owner, member);
}

/* Raw spawn operands at A94C61: the allocated full key (EDX, also kept in EBX) and the resource (R8).
 * Admitted private equip only; a second spawn inside one invocation poisons the witness. */
static void sw_note_spawn(SwHook *h, uint32_t key, uint64_t resource)
{
    if (!h || !h->current_record || !h->spawn_armed) return;
    if (h->spawn_issued) {
        h->spawn_conflict = true;
        h->bound_valid = false;
        return;
    }
    h->spawn_key = key;
    h->spawn_resource = resource;
    h->spawn_issued = true;
}

/* Resource for the stock spawn call (A94C57, r8). The stock Samples container only
 * on the admitted private equip; every other path, stock selector 4 and 5 included,
 * gets exactly the resource it asked for. */
static uint64_t sw_spawn_resource(const SwHook *h, uint64_t stock_resource)
{
    if (!h || !h->spawn_armed || !h->current_record || !h->cfg || !h->cfg->valid ||
        h->cfg->container_resource == 0u)
        return stock_resource;
    if (sw_u32(h->current_record, SW_REC_CURRENT) != h->cfg->sample_selector) return stock_resource;
    return h->cfg->container_resource;
}

/* Shim at A94C57: choose the resource and record exactly what the spawn call will receive. */
static uint64_t sw_spawn_issue(SwHook *h, uint32_t allocated_key, uint64_t stock_resource)
{
    uint64_t used = sw_spawn_resource(h, stock_resource);
    sw_note_spawn(h, allocated_key, used); /* guards inside: armed admitted equip only; bind compares the resource */
    return used;
}

/* ---- module ops adapters: the "native effect" is the original call --------- */
typedef struct {
    SwHook *hook;
    const eif_samples_ops *base; /* reads and authored retire/refresh */
    uint8_t *record;
    SwPath path;
} SwAdapter;

/* Drop everything an invocation owns. Called on normal exit and by the platform when the
 * original unwinds (exception, longjmp-style exit). Safe to call at any time. */
static void sw_unwind(SwHook *h)
{
    if (!h) return;
    if (h->spawn_armed) {   /* only a real armed invocation overwrites the receipt */
        h->last_spawn_valid = 1u; h->last_spawn_issued = h->spawn_issued ? 1u : 0u; h->last_spawn_conflict = h->spawn_conflict ? 1u : 0u;
        h->last_spawn_key = h->spawn_key;
        h->last_spawn_resource_ok = (h->cfg && h->cfg->valid && h->spawn_resource == h->cfg->container_resource) ? 1u : 0u;
    }
    h->current_record = NULL;
    h->spawn_armed = false;
    h->bound_valid = false;
    h->spawn_issued = h->spawn_conflict = false;
    h->spawn_key = 0u; h->spawn_resource = 0u;
    memset(&h->bound_temp, 0, sizeof h->bound_temp);
    memset(&h->bound_owner, 0, sizeof h->bound_owner);
}

static eif_smp_native_status sw_run_original(SwAdapter *a)
{
    SwHook *h = a->hook;
    if (!h->original) return EIF_SMP_NATIVE_REFUSED;
    /* An owned original never nests: a second invocation inside the first would share the
     * witness. Refuse it without calling anything. */
    if (h->current_record) { h->reentry_refused++; return EIF_SMP_NATIVE_REFUSED; }
    h->current_record = a->record; /* non-NULL only while an owned original call runs */
    h->original_calls++;           /* the witness is empty here: exit and unwind both clear it */
    h->original(h->original_ctx, a->record, a->path);
    /* Normal exit: keep a receipt for the adapter, then drop the witness. */
    h->last_bound = h->bound_temp;
    h->last_bound_valid = h->bound_valid && h->current_record == a->record;
    sw_unwind(h);
    return EIF_SMP_NATIVE_OK;
}

static eif_smp_native_status sw_op_equip(void *c, eif_smp_ident owner, uint64_t res, uint32_t flag,
                                         uint32_t ctxf, eif_smp_ident *temp_out)
{
    SwAdapter *a = c;
    (void)owner; (void)res; (void)flag; (void)ctxf;
    memset(temp_out, 0, sizeof *temp_out);
    if (a->hook->current_record) { a->hook->reentry_refused++; return EIF_SMP_NATIVE_REFUSED; }
    a->hook->spawn_armed = true;
    if (sw_run_original(a) != EIF_SMP_NATIVE_OK) { sw_unwind(a->hook); return EIF_SMP_NATIVE_REFUSED; }
    /* The temporary is the member the stock handoff actually received. If the
     * handoff was never observed, report none: the module's verification then
     * refuses to treat the equip as complete. */
    if (a->hook->last_bound_valid) *temp_out = a->hook->last_bound;
    return EIF_SMP_NATIVE_OK;
}

static eif_smp_native_status sw_op_exit(void *c, eif_smp_ident owner, eif_smp_exit_kind kind,
                                        uint32_t to_selector)
{
    SwAdapter *a = c;
    (void)owner; (void)to_selector;
    /* EIF-SAMPLES-026: only an explicit swap runs the original (it carries the player's target in the record).
     * A recovery/cancel exit would run A94340 again with the dedicated selector still pending, and the native
     * withdrawal at its start would remove the item that was just created. Departure is observed instead. */
    if (kind == EIF_SMP_EXIT_CANCEL) return EIF_SMP_NATIVE_REFUSED;
    return sw_run_original(a);
}

/* The module passes ops->ctx to every op, so the adapter ops cannot share the
 * world ctx. Wrap: reads/retire/refresh forward to the base ops with base ctx. */
typedef struct {
    SwAdapter *a;
} SwBridge;

static bool br_read_owner(void *c, uint32_t id, eif_smp_ident *cur)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->read_owner(a->base->ctx, id, cur);
}
static bool br_read_child_row(void *c, eif_smp_ident o, eif_smp_child_row *out)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->read_child_row(a->base->ctx, o, out);
}
static bool br_read_held_row(void *c, eif_smp_ident o, eif_smp_held_row *out)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->read_held_row(a->base->ctx, o, out);
}
static bool br_held_supported(void *c, eif_smp_ident o, const eif_smp_held_row *row)
{
    SwAdapter *a = ((SwBridge *)c)->a;   /* the base operation owns its own context, never the bridge's */
    return a->base->held_supported(a->base->ctx, o, row);
}
static bool br_resolve(void *c, uint32_t id, eif_smp_entity *out)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->resolve_entity(a->base->ctx, id, out);
}
static eif_smp_native_status br_equip(void *c, eif_smp_ident o, uint64_t res, uint32_t f, uint32_t cf,
                                      eif_smp_ident *t)
{
    return sw_op_equip(((SwBridge *)c)->a, o, res, f, cf, t);
}
static eif_smp_native_status br_exit(void *c, eif_smp_ident o, eif_smp_exit_kind k, uint32_t to)
{
    return sw_op_exit(((SwBridge *)c)->a, o, k, to);
}
static eif_smp_native_status br_retire(void *c, eif_smp_ident o, eif_smp_ident t)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->retire_temporary(a->base->ctx, o, t);
}
static bool br_refresh(void *c, eif_smp_ident o, eif_smp_ident t)
{
    SwAdapter *a = ((SwBridge *)c)->a;
    return a->base->request_refresh(a->base->ctx, o, t);
}

static eif_samples_ops sw_bridge_ops(SwBridge *b)
{
    eif_samples_ops o;
    memset(&o, 0, sizeof o);
    o.ctx = b;
    o.read_owner = br_read_owner;
    o.read_child_row = br_read_child_row;
    o.read_held_row = br_read_held_row;
    o.resolve_entity = br_resolve;
    o.equip_temporary_held = br_equip;
    o.native_exit = br_exit;
    o.retire_temporary = br_retire;
    o.request_refresh = br_refresh;
    o.child_optional = b->a->base->child_optional;
    o.held_supported = b->a->base->held_supported ? br_held_supported : NULL;
    return o;
}

static bool sw_ready(const SwHook *h)
{
    return h && h->cfg && h->cfg->valid && h->tok && h->ops && h->world && h->world->key_to_ident &&
           h->world->is_local_owner && eif_smp_ops_complete(h->ops);
}

/* Consumer admission values. The accepted predecessor HOSTs authored these by hand
 * (a register at the selector-5 donor branch A94584, a qualified full member at the
 * incoming-member shim 9AAC0F and the withdrawal lookup). In the integration the hook
 * state is their only legitimate source:
 *   donor-branch admission: the dedicated selector, only while an admitted private equip
 *     is running its original call; 0 for everything else (stock 4/5 included);
 *   qualified member: the exact temporary, only while an owned original call runs for
 *     the token's owner and the live held row still names that temporary.
 * Neither value is retained between calls. */
static uint32_t sw_admitted_selector(const SwHook *h)
{
    /* spawn_armed is set only by the private-equip adapter, i.e. only for the admitted request */
    if (!h || !h->spawn_armed || !h->current_record || !h->cfg || !h->cfg->valid) return 0u;
    return h->cfg->sample_selector;
}

static eif_smp_ident sw_qualified_member(const SwHook *h)
{
    eif_smp_ident none = {0, 0}, owner = {0, 0};
    eif_smp_held_row held;
    memset(&held, 0, sizeof held);
    if (!sw_ready(h) || !h->current_record || !h->tok->active || h->tok->phase != EIF_SMP_PHASE_HELD) return none;
    if (!h->world->key_to_ident(h->world->ctx, sw_u32(h->current_record, SW_REC_OWNER), &owner) ||
        !eif_smp_eq(owner, h->tok->owner))
        return none;
    if (!h->ops->read_held_row(h->ops->ctx, owner, &held) || !held.row_valid || held.empty ||
        held.selected != h->cfg->sample_selector || !eif_smp_eq(held.member, h->tok->temp))
        return none;
    return h->tok->temp;
}

/* Member the two incoming consumers may use for the dedicated selector.
 *   9AAC0F  incoming apply          (requested selector in EBP, held-row member at row+0x10)
 *   A94D5B  final selected member   (requested selector at request+0x14, member at row+0x10)
 * First equip: the stock path has bound the fresh member at the handoff but the held row is not
 * committed until the original returns, so the row member is 0/sentinel or the same member.
 * The witness is accepted only inside the invocation that bound it, for the record's owner at its
 * current incarnation, with the member still resolving to the exact generation bound. A different
 * valid row member is another actor's or a stale partial and refuses.
 * Committed hold: the exact held member must equal the row member (unchanged rule).
 * Returns the full member key, or 0 for "use the stock lookup". */
static uint32_t sw_consumer_member(const SwHook *h, uint32_t requested, uint32_t row_member_key)
{
    eif_smp_ident rec_owner = {0, 0}, cur = {0, 0}, live = {0, 0}, q;
    uint32_t key;
    if (!h || !h->cfg || !h->cfg->valid || requested != h->cfg->sample_selector || !h->world ||
        !h->world->key_from_ident || !h->world->key_to_ident)
        return 0u;
    if (h->spawn_armed && h->current_record && h->bound_valid) {
        if (!h->world->entity_from_key || !h->ops) return 0u;
        if (!h->world->key_to_ident(h->world->ctx, sw_u32(h->current_record, SW_REC_OWNER), &rec_owner) ||
            !eif_smp_eq(rec_owner, h->bound_owner))
            return 0u;
        if (!h->ops->read_owner(h->ops->ctx, rec_owner.id, &cur) || !eif_smp_eq(cur, rec_owner)) return 0u;
        if (!eif_smp_usable(h->bound_temp) || h->bound_temp.id == rec_owner.id) return 0u;
        key = h->world->key_from_ident(h->world->ctx, h->bound_temp);
        if (!h->world->entity_from_key(h->world->ctx, key, &live) || !eif_smp_eq(live, h->bound_temp)) return 0u;
        if (row_member_key != 0u && row_member_key != EIF_SMP_SENTINEL && row_member_key != key) return 0u;
        return key;
    }
    q = sw_qualified_member(h);
    if (!eif_smp_usable(q)) return 0u;
    key = h->world->key_from_ident(h->world->ctx, q);
    return key == row_member_key ? key : 0u;
}


/* Forward the stock request once and unchanged. */
static int sw_forward(SwHook *h, uint8_t *record, SwPath path, SwWhy why)
{
    SwAdapter a;
    a.hook = h; a.base = h->ops; a.record = record; a.path = path;
    h->last_why = why;
    if (!h->original) { h->declined++; h->last_why = SW_WHY_ORIGINAL_MISSING; return 1; }
    (void)sw_run_original(&a);
    return 0;
}

static int sw_decline(SwHook *h, SwWhy why)
{
    h->declined++;
    h->last_why = why;
    return 1;
}

/* Shared entry. `selection` is the selector this request would store/apply. */
static int sw_hook(SwHook *h, uint8_t *record, SwPath path, uint32_t selection)
{
    SwAdapter a;
    SwBridge br;
    eif_samples_ops bops;
    eif_samples_request q;
    eif_samples_result r;
    eif_smp_ident owner = {0, 0};
    bool known;

    h->last_status = EIF_SMP_S_FORWARDED;
    if (!h->original) return sw_decline(h, SW_WHY_ORIGINAL_MISSING);
    if (!record || selection == 0u || selection == EIF_SMP_SENTINEL)
        return sw_forward(h, record, path, SW_WHY_UNRELATED);
    if (!sw_ready(h)) {
        /* Not configured: only the private selector must never reach stock. */
        if (h->cfg && selection == h->cfg->sample_selector) return sw_decline(h, SW_WHY_NO_CONFIG);
        return sw_forward(h, record, path, SW_WHY_UNRELATED);
    }

    known = h->world->key_to_ident(h->world->ctx, sw_u32(record, SW_REC_OWNER), &owner);
    a.hook = h; a.base = h->ops; a.record = record; a.path = path;
    br.a = &a;
    bops = sw_bridge_ops(&br);

    if (selection == h->cfg->sample_selector) {
        /* ---- private selector: refusable before any stock write ---------- */
        if (!known || !eif_smp_usable(owner)) return sw_decline(h, SW_WHY_OWNER_KEY);
        if (!h->world->record_origin || !h->world->record_origin(h->world->ctx, owner, record))
            return sw_decline(h, SW_WHY_NO_ORIGIN);
        if (!h->world->is_local_owner(h->world->ctx, owner)) return sw_decline(h, SW_WHY_NOT_LOCAL);

        /* EIF-SAMPLES-026: the EXISTING window (A954A5) is the game's ordinary creation call after the stow
         * delay (A951D0 -> A954A8 -> A94340), NOT a stale leftover. It is only a duplicate when a token for this
         * owner already exists. Without one the request goes to the module like a fresh one. */
        if (h->tok->active && eif_smp_eq(h->tok->owner, owner)) {
            /* A hold for this owner already exists.
             * Re-running the original would walk the selector-5 donor again and
             * spawn a second temporary. Never forward it. */
            eif_smp_held_row held;
            memset(&held, 0, sizeof held);
            if (h->tok->active && h->tok->phase == EIF_SMP_PHASE_HELD && eif_smp_eq(h->tok->owner, owner) &&
                h->ops->read_held_row(h->ops->ctx, owner, &held) && held.row_valid && !held.empty &&
                held.selected == h->cfg->sample_selector && eif_smp_eq(held.member, h->tok->temp)) {
                h->last_why = path == SW_PATH_EXISTING ? SW_WHY_EXISTING_HELD : SW_WHY_ALREADY_HELD;
                if (path == SW_PATH_EXISTING) return 0; /* consumed, no original, no write */
                return sw_decline(h, SW_WHY_ALREADY_HELD);
            }
            return sw_decline(h, path == SW_PATH_EXISTING ? SW_WHY_EXISTING_STALE : SW_WHY_MODULE_REFUSED);
        }

        memset(&q, 0, sizeof q);
        q.action = EIF_SMP_ACT_EQUIP;
        q.selector = h->cfg->sample_selector;
        q.owner = owner;
        eif_samples_dispatch(h->cfg, h->tok, &bops, &q, &r);
        h->last_status = r.status;
        h->last_result = r;
        if (!r.equip_issued) return sw_decline(h, SW_WHY_MODULE_REFUSED); /* nothing reached stock */
        h->last_why = SW_WHY_EQUIP;
        return 0; /* original ran once inside the module's native op */
    }

    /* ---- any other selection ---------------------------------------------- */
    /* Any other selection counts as the player's explicit target, stock 1..6 and
     * the EIF utility positions alike: the original withdrawal is keyed on the
     * selector being LEFT (Samples), not on the target. */
    if (!known || !h->tok->active || !eif_smp_eq(h->tok->owner, owner) ||
        h->tok->phase != EIF_SMP_PHASE_HELD)
        return sw_forward(h, record, path, SW_WHY_UNRELATED); /* not ours, or no hold */

    /* Explicit weapon request while Samples is held. The player's request always
     * reaches stock once; the module verifies the outcome and retires only the
     * exact temporary. A stale hold cannot refuse a legitimate weapon choice, so
     * the module's no-effect results forward the original instead. */
    memset(&q, 0, sizeof q);
    q.action = EIF_SMP_ACT_EXIT;
    q.selector = h->cfg->sample_selector;
    q.to_selector = selection;
    q.owner = owner;
    eif_samples_dispatch(h->cfg, h->tok, &bops, &q, &r);
    h->last_status = r.status;
    if (!r.exit_issued) return sw_forward(h, record, path, SW_WHY_UNRELATED);
    h->last_why = SW_WHY_SWAP;
    return 0;
}

static int sw_hook_fresh(SwHook *h, uint8_t *record)
{
    return sw_hook(h, record, SW_PATH_FRESH, record ? sw_u32(record, SW_REC_REQUESTED) : 0u);
}

static int sw_hook_existing(SwHook *h, uint8_t *record)
{
    return sw_hook(h, record, SW_PATH_EXISTING, record ? sw_u32(record, SW_REC_CURRENT) : 0u);
}

#endif /* EIF_SAMPLE_SWAP_HOOK_H */
