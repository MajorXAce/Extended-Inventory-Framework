/*
 * EIF Samples offline equip/cancel prototype (temporary-held container model).
 *
 * OFFLINE CONTRACT ONLY. Not native code, not a patch, not runtime proof.
 * Every native effect goes through the declared eif_samples_ops table; the
 * names there are DECLARATIONS of operations whose production operands and
 * effects are still unresolved (see REPORT.md). Nothing here is a call to a
 * guessed function, and no operation writes sample rows.
 *
 * Model:
 *  - The persistent attached child is the SOLE owner of counts. The module
 *    stores no count and never writes a sample row.
 *  - Equip creates a SEPARATE temporary held entity of the stock Sample
 *    Container resource through one declared native op (equip_temporary_held).
 *    Config supplies the resource value; the module never chooses it.
 *  - Cancel and direct swap go through the declared ordinary native exit
 *    (native_exit). Only the temporary entity is retired afterwards, and only
 *    after authenticating owner, resource and identity.
 *  - Visual refresh is requested explicitly on equip and on exit even when
 *    counts are unchanged. Display values come from sample_fill.h policy.
 *  - No throw path. No selector number is chosen here: the caller supplies it.
 */
#ifndef EIF_SAMPLE_EQUIP_CANCEL_C
#define EIF_SAMPLE_EQUIP_CANCEL_C

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__has_include)
#if __has_include("sample_fill.h")
#include "sample_fill.h"
#else
#include "inputs/sample_fill.h"
#endif
#else
#include "sample_fill.h"
#endif

#define EIF_SMP_SENTINEL 0xFFFFFFFFu
#define EIF_SMP_STOCK_SELECTOR_MAX 6u /* 1..6 are consumed by the stock row table */
/* Operands observed on the stock selector-5 tail (r9b=0, ctx=1). Meaning of the
 * ctx operand inside 9AB950 is unproved; flag 0 skips the counter/notify block
 * (9ABB40 test r13b). Named constants only. */
#define EIF_SMP_HANDOFF_FLAG 0u
#define EIF_SMP_HANDOFF_CTX 1u

typedef eif_sample_fill_identity eif_smp_ident;

static inline bool eif_smp_eq(eif_smp_ident a, eif_smp_ident b)
{
    return eif_sample_fill_same(a, b);
}
static inline bool eif_smp_usable(eif_smp_ident a)
{
    return eif_sample_fill_valid(a);
}

typedef struct {
    bool row_valid;     /* a valid zero is distinct from unavailable */
    eif_smp_ident child; /* current child identity from the owner's row */
    uint32_t total;
} eif_smp_child_row;

typedef struct {
    bool row_valid;
    bool empty;          /* native says no member is held */
    uint32_t selected;   /* current held selection */
    eif_smp_ident member; /* current held member when not empty */
} eif_smp_held_row;

typedef struct {
    bool resolved;
    bool alive;
    bool removal_pending;
    bool attached;
    eif_smp_ident self;
    eif_smp_ident owner;
    uint64_t resource;
} eif_smp_entity;

typedef enum { EIF_SMP_NATIVE_OK = 0, EIF_SMP_NATIVE_REFUSED = 1 } eif_smp_native_status;
typedef enum { EIF_SMP_EXIT_CANCEL = 1, EIF_SMP_EXIT_SWAP = 2 } eif_smp_exit_kind;

typedef struct {
    void *ctx;
    /* reads */
    bool (*read_owner)(void *ctx, uint32_t owner_id, eif_smp_ident *current);
    bool (*read_child_row)(void *ctx, eif_smp_ident owner, eif_smp_child_row *out);
    bool (*read_held_row)(void *ctx, eif_smp_ident owner, eif_smp_held_row *out);
    bool (*resolve_entity)(void *ctx, uint32_t id, eif_smp_entity *out);
    /* Declared native temporary-held operation: create a separate entity of
     * `container_resource` and place it in the held row of `owner`. On failure
     * it may still report a created entity in *temp_out (partial failure). */
    eif_smp_native_status (*equip_temporary_held)(void *ctx, eif_smp_ident owner,
                                                  uint64_t container_resource, uint32_t flag,
                                                  uint32_t ctx_flag, eif_smp_ident *temp_out);
    /* Declared ordinary native cancel / direct swap. Native owns history,
     * previous selection, animation and cleanup. to_selector is 0 for cancel. */
    eif_smp_native_status (*native_exit)(void *ctx, eif_smp_ident owner, eif_smp_exit_kind kind,
                                         uint32_t to_selector);
    /* Declared retirement of exactly one temporary entity. */
    eif_smp_native_status (*retire_temporary)(void *ctx, eif_smp_ident owner, eif_smp_ident temp);
    /* Explicit visual refresh request for one unit; no value is passed. The
     * stock fill setter obtains its scalar from eif_sample_fill_scalar. */
    bool (*request_refresh)(void *ctx, eif_smp_ident owner, eif_smp_ident target);
    /* Generic temporary equip: no attached child is required, read, compared or counted. The child stays
     * untouched by construction (this module never writes it); a Samples-only count check lives elsewhere.
     * Default false keeps the frozen behaviour. */
    bool child_optional;
    /* Optional. A non-empty actual hand is admitted at equip only if this says the owner's CURRENT hand is a supported
     * member (for EIF: a current registered member whose selector is row->selected and whose entity is row->member).
     * NULL keeps the frozen rule: only an empty hand (a stock weapon selected) may begin. Never a fixed selector list. */
    bool (*held_supported)(void *ctx, eif_smp_ident owner, const eif_smp_held_row *row);
} eif_samples_ops;

typedef struct {
    uint32_t sample_selector;
    uint32_t utility_selector[2];
    uint64_t container_resource; /* supplied stock resource value, opaque */
    bool valid;
    /* EIF-SAMPLES-028: when set, a failed or unverified FIRST equip never makes a native call to recover: no cancel exit and no retire of the temporary. Native already
     * performed its effects; ending the token and reporting the temporary as left in place is the only non-destructive answer (028 live: the default recovery retired the
     * entity native had just created and the next owner tick lost the session). Default false keeps the frozen module behaviour for its fixtures. */
    bool leave_partial;
} eif_samples_config;

typedef enum {
    EIF_SMP_CFG_OK = 0,
    EIF_SMP_CFG_BAD_SELECTOR,
    EIF_SMP_CFG_STOCK_RANGE,
    EIF_SMP_CFG_UTILITY_COLLISION,
    EIF_SMP_CFG_BAD_UTILITY,
    EIF_SMP_CFG_BAD_RESOURCE
} eif_samples_cfg_status;

eif_samples_cfg_status eif_samples_config_init(eif_samples_config *cfg, uint32_t sample_selector,
                                               uint32_t utility_a, uint32_t utility_b,
                                               uint64_t container_resource)
{
    memset(cfg, 0, sizeof *cfg);
    if (sample_selector == 0u || sample_selector == EIF_SMP_SENTINEL) return EIF_SMP_CFG_BAD_SELECTOR;
    if (sample_selector <= EIF_SMP_STOCK_SELECTOR_MAX) return EIF_SMP_CFG_STOCK_RANGE;
    if (utility_a == 0u || utility_a == EIF_SMP_SENTINEL || utility_b == 0u ||
        utility_b == EIF_SMP_SENTINEL || utility_a == utility_b)
        return EIF_SMP_CFG_BAD_UTILITY;
    if (sample_selector == utility_a || sample_selector == utility_b) return EIF_SMP_CFG_UTILITY_COLLISION;
    if (container_resource == 0u) return EIF_SMP_CFG_BAD_RESOURCE;
    cfg->sample_selector = sample_selector;
    cfg->utility_selector[0] = utility_a;
    cfg->utility_selector[1] = utility_b;
    cfg->container_resource = container_resource;
    cfg->valid = true;
    return EIF_SMP_CFG_OK;
}

typedef enum { EIF_SMP_PHASE_NONE = 0, EIF_SMP_PHASE_HELD, EIF_SMP_PHASE_RETIRE_PENDING,
       EIF_SMP_PHASE_PARTIAL_RECOVERY } eif_smp_phase;

/* One-shot identity token. No counts, no inventory. */
typedef struct {
    bool active;
    eif_smp_phase phase;
    eif_smp_ident owner;
    eif_smp_ident child;
    eif_smp_ident temp;
} eif_samples_token;

typedef enum { EIF_SMP_ACT_EQUIP = 1, EIF_SMP_ACT_EXIT = 2, EIF_SMP_ACT_OTHER = 3 } eif_smp_action;

typedef struct {
    eif_smp_action action;
    uint32_t selector;    /* EQUIP: requested selector. EXIT: selector being left. */
    uint32_t to_selector; /* EXIT: 0 = ordinary cancel, else direct-swap target */
    eif_smp_ident owner;
    bool has_expected_child;
    eif_smp_ident expected_child;
    uint64_t stock_args[2]; /* opaque pass-through for forwarding */
} eif_samples_request;

typedef enum {
    EIF_SMP_S_FORWARDED = 0,
    EIF_SMP_S_EQUIPPED,
    EIF_SMP_S_ALREADY_HELD,
    EIF_SMP_S_EXITED,
    EIF_SMP_S_REFUSE_OPS,
    EIF_SMP_S_REFUSE_OWNER_INVALID,
    EIF_SMP_S_REFUSE_OWNER_STALE,
    EIF_SMP_S_REFUSE_TOKEN_BUSY,
    EIF_SMP_S_REFUSE_CHILD_ROW,
    EIF_SMP_S_REFUSE_CHILD_INVALID,
    EIF_SMP_S_REFUSE_CHILD_STALE,
    EIF_SMP_S_REFUSE_HELD_ROW,       /* held row invalid, non-empty, or selection unusable */
    EIF_SMP_S_REFUSE_TARGET,         /* bad swap target */
    EIF_SMP_S_EQUIP_REFUSED,         /* native refused; partial result handled */
    EIF_SMP_S_EQUIP_VERIFY_FAILED,   /* native ok but held/temp did not verify */
    EIF_SMP_S_EQUIPPED_REFRESH_FAILED,
    EIF_SMP_S_EXIT_REFUSED,          /* ordinary native exit refused; still held */
    EIF_SMP_S_EXIT_INCOMPLETE,       /* native ok but held/selection not returned */
    EIF_SMP_S_RETIRE_UNAUTHENTICATED,
    EIF_SMP_S_RETIRE_FAILED,
    EIF_SMP_S_CHILD_LOST,
    EIF_SMP_S_EXITED_REFRESH_FAILED,
    EIF_SMP_S_OWNER_TURNOVER,        /* token dropped, no native action */
    EIF_SMP_S_NOT_ACTIVE,
    EIF_SMP_S_HELD_MISMATCH,
    EIF_SMP_S_REFRESHED,
    EIF_SMP_S_REFRESH_FAILED,
    EIF_SMP_S_STALE_REQUEST_DROPPED,
    EIF_SMP_S_PARTIAL_RECOVERED,     /* retry: detachment proven, temporary retired or gone */
    EIF_SMP_S_PARTIAL_PENDING        /* retry: detachment not yet proven, token kept */
} eif_samples_status;

typedef struct {
    eif_samples_status status;
    bool forwarded;
    eif_samples_request forward; /* identical copy when forwarded */
    bool equip_issued;
    bool exit_issued;
    bool retire_issued;
    bool retire_skipped_already_pending; /* native exit already removed temp */
    bool partial_retired;                /* authenticated retirement after partial equip failure */
    bool partial_unretired;              /* partial temp seen but not authenticated: left, reported */
    bool recovery_pending;               /* token kept: partial temp not yet proven detached */
    bool temp_orphaned;                  /* token dropped with temp unretired */
    unsigned refresh_requests;
    eif_smp_ident temp;
    /* EIF-SAMPLES-028 receipt: the individual results of the post-creation verification (every one evaluated, none changes a decision). */
    struct {
        bool valid;
        unsigned owner_status, auth, child_status;   /* eif_samples_status / eif_smp_auth_temp result (0 = authenticated) */
        bool read_ok, row_valid, empty;
        uint32_t selected, member_id, member_generation, temp_id, temp_generation;
        /* EIF-SAMPLES-030: the operands eif_smp_auth_temp judged (read again, receipt only): resolved/alive, parent-attached, the resolved owner and resource */
        bool ent_resolved, ent_alive, ent_attached;
        uint32_t ent_owner_id, ent_owner_generation;
        uint64_t ent_resource;
    } vf;
} eif_samples_result;

static void eif_smp_forward(eif_samples_result *r, const eif_samples_request *q)
{
    r->status = EIF_SMP_S_FORWARDED;
    r->forwarded = true;
    r->forward = *q;
}

static bool eif_smp_ops_complete(const eif_samples_ops *o)
{
    return o->read_owner && (o->read_child_row || o->child_optional) && o->read_held_row && o->resolve_entity &&
           o->equip_temporary_held && o->native_exit && o->retire_temporary && o->request_refresh;
}

static eif_samples_status eif_smp_check_owner(const eif_samples_ops *ops, eif_smp_ident owner)
{
    eif_smp_ident cur = {0, 0};
    if (!eif_smp_usable(owner)) return EIF_SMP_S_REFUSE_OWNER_INVALID;
    if (!ops->read_owner(ops->ctx, owner.id, &cur)) return EIF_SMP_S_REFUSE_OWNER_INVALID;
    if (!eif_smp_eq(cur, owner)) return EIF_SMP_S_REFUSE_OWNER_STALE;
    return EIF_SMP_S_EQUIPPED; /* ok marker */
}

/* Exact owner/child binding of the persistent child. `row_out` optional. */
static eif_samples_status eif_smp_check_child(const eif_samples_ops *ops, eif_smp_ident owner,
                                              bool has_expect, eif_smp_ident expect,
                                              eif_smp_child_row *row_out, eif_smp_ident *child_out)
{
    eif_smp_child_row row;
    eif_smp_entity e;
    memset(&row, 0, sizeof row);
    memset(&e, 0, sizeof e);
    if (ops->child_optional) {
        /* no child identity exists in this mode: every later comparison sees the same empty child */
        if (row_out) { memset(row_out, 0, sizeof *row_out); row_out->row_valid = true; }
        memset(child_out, 0, sizeof *child_out);
        return EIF_SMP_S_EQUIPPED;
    }
    if (!ops->read_child_row(ops->ctx, owner, &row) || !row.row_valid) return EIF_SMP_S_REFUSE_CHILD_ROW;
    if (!eif_smp_usable(row.child) || row.child.id == owner.id) return EIF_SMP_S_REFUSE_CHILD_INVALID;
    if (!ops->resolve_entity(ops->ctx, row.child.id, &e) || !e.resolved) return EIF_SMP_S_REFUSE_CHILD_INVALID;
    if (!eif_smp_eq(e.self, row.child)) return EIF_SMP_S_REFUSE_CHILD_STALE;
    if (!e.attached || !eif_smp_eq(e.owner, owner)) return EIF_SMP_S_REFUSE_CHILD_INVALID;
    if (!e.alive || e.removal_pending) return EIF_SMP_S_REFUSE_CHILD_STALE;
    if (has_expect && !eif_smp_eq(row.child, expect)) return EIF_SMP_S_REFUSE_CHILD_STALE;
    if (row_out) *row_out = row;
    *child_out = row.child;
    return EIF_SMP_S_EQUIPPED;
}

/* Authenticate a temporary entity before any retirement: exact identity,
 * exact owner, the configured stock container resource, alive, not the child
 * and not the owner. Returns 0 ok, 1 gone/replaced (nothing to retire),
 * 2 already removal-pending, 3 not authenticated. */
static int eif_smp_auth_temp(const eif_samples_config *cfg, const eif_samples_ops *ops,
                             eif_smp_ident owner, eif_smp_ident child, eif_smp_ident temp)
{
    eif_smp_entity e;
    memset(&e, 0, sizeof e);
    if (!eif_smp_usable(temp)) return 3;
    if (!ops->resolve_entity(ops->ctx, temp.id, &e) || !e.resolved || !e.alive) return 1;
    if (!eif_smp_eq(e.self, temp)) return 1; /* id reused by another incarnation: never touch */
    if (e.removal_pending) return 2;
    if (temp.id == child.id || temp.id == owner.id) return 3;
    if (!eif_smp_eq(e.owner, owner) || e.resource != cfg->container_resource) return 3;
    return 0;
}

/* Partial-equip recovery. The token (owner, child, temp) is preserved in
 * PARTIAL_RECOVERY until a valid current held-row read shows the exact
 * temporary is no longer the held member. Only then is an authenticated
 * temporary retired. A missing/invalid held view, a refused native exit or an
 * unproven detachment keeps the token for retry. Never writes counts. An
 * occupant that is not the exact temporary is never exited or retired.
 * `fail_status` is reported when recovery is not (or only just) complete on the
 * initiating call; retries report PARTIAL_RECOVERED / PARTIAL_PENDING. */
static void eif_smp_recover_partial(const eif_samples_config *cfg, eif_samples_token *tok,
                                    const eif_samples_ops *ops, eif_smp_ident owner,
                                    eif_smp_ident child, eif_smp_ident temp, bool initial,
                                    eif_samples_status fail_status, eif_samples_result *r)
{
    eif_smp_held_row h;
    int a;
    memset(&h, 0, sizeof h);
    if (cfg->leave_partial && initial) {   /* EIF-SAMPLES-028: no native call at all (see eif_samples_config.leave_partial) */
        memset(tok, 0, sizeof *tok);
        r->temp = temp;
        r->status = fail_status;
        r->partial_unretired = true;
        return;
    }
    tok->active = true;
    tok->phase = EIF_SMP_PHASE_PARTIAL_RECOVERY;
    tok->owner = owner;
    tok->child = child;
    tok->temp = temp;
    r->temp = temp;
    r->status = initial ? fail_status : EIF_SMP_S_PARTIAL_PENDING;

    if (eif_smp_check_owner(ops, owner) != EIF_SMP_S_EQUIPPED) {
        r->temp_orphaned = true; /* turnover: native cleanup owns it */
        memset(tok, 0, sizeof *tok);
        if (!initial) r->status = EIF_SMP_S_OWNER_TURNOVER;
        return;
    }
    if (!ops->read_held_row(ops->ctx, owner, &h) || !h.row_valid) { r->recovery_pending = true; return; }
    if (!h.empty && eif_smp_eq(h.member, temp)) {
        /* Still held: ordinary native exit, then re-observe. */
        r->exit_issued = true;
        if (ops->native_exit(ops->ctx, owner, EIF_SMP_EXIT_CANCEL, 0u) != EIF_SMP_NATIVE_OK) {
            r->recovery_pending = true;
            return;
        }
        if (eif_smp_check_owner(ops, owner) != EIF_SMP_S_EQUIPPED) {
            r->temp_orphaned = true;
            memset(tok, 0, sizeof *tok);
            if (!initial) r->status = EIF_SMP_S_OWNER_TURNOVER;
            return;
        }
        memset(&h, 0, sizeof h);
        if (!ops->read_held_row(ops->ctx, owner, &h) || !h.row_valid ||
            (!h.empty && eif_smp_eq(h.member, temp))) {
            r->recovery_pending = true;
            return;
        }
    }
    /* Detachment proven by a valid current held-row read. */
    a = eif_smp_auth_temp(cfg, ops, owner, child, temp);
    memset(tok, 0, sizeof *tok);
    if (a == 0) {
        r->retire_issued = true;
        if (ops->retire_temporary(ops->ctx, owner, temp) == EIF_SMP_NATIVE_OK) {
            r->partial_retired = true;
            if (!initial) r->status = EIF_SMP_S_PARTIAL_RECOVERED;
        } else {
            r->partial_unretired = true;
            if (!initial) r->status = EIF_SMP_S_RETIRE_FAILED;
        }
    } else if (a == 3) {
        r->partial_unretired = true;
        if (!initial) r->status = EIF_SMP_S_RETIRE_UNAUTHENTICATED;
    } else {
        if (a == 2) r->retire_skipped_already_pending = true;
        if (!initial) r->status = EIF_SMP_S_PARTIAL_RECOVERED;
    }
}

static void eif_smp_do_equip(const eif_samples_config *cfg, eif_samples_token *tok,
                             const eif_samples_ops *ops, const eif_samples_request *q,
                             eif_samples_result *r)
{
    eif_samples_status s;
    eif_smp_ident child = {0, 0}, child2 = {0, 0}, temp = {0, 0};
    eif_smp_child_row row;
    eif_smp_held_row h1, h2, h3;
    eif_smp_native_status ns;
    uint32_t sel;

    memset(&row, 0, sizeof row);
    memset(&h1, 0, sizeof h1);
    memset(&h2, 0, sizeof h2);
    memset(&h3, 0, sizeof h3);

    s = eif_smp_check_owner(ops, q->owner);
    if (s != EIF_SMP_S_EQUIPPED) { r->status = s; return; }

    if (tok->active) {
        if (eif_smp_eq(tok->owner, q->owner)) {
            /* Repeated equip: bind to the existing temporary; never a second spawn. */
            eif_smp_held_row h;
            memset(&h, 0, sizeof h);
            if (tok->phase == EIF_SMP_PHASE_PARTIAL_RECOVERY) {
                /* Retry of a partial equip: recover only, never a second spawn. */
                eif_smp_recover_partial(cfg, tok, ops, tok->owner, tok->child, tok->temp, false,
                                        EIF_SMP_S_EQUIP_REFUSED, r);
                return;
            }
            if (tok->phase == EIF_SMP_PHASE_HELD && ops->read_held_row(ops->ctx, q->owner, &h) &&
                h.row_valid && !h.empty && h.selected == cfg->sample_selector &&
                eif_smp_eq(h.member, tok->temp) &&
                eif_smp_check_child(ops, q->owner, true, tok->child, NULL, &child) == EIF_SMP_S_EQUIPPED) {
                r->temp = tok->temp;
                r->status = EIF_SMP_S_ALREADY_HELD;
                return;
            }
            r->status = EIF_SMP_S_HELD_MISMATCH; /* token disagrees with live state: no effect */
            return;
        }
        if (eif_smp_check_owner(ops, tok->owner) == EIF_SMP_S_EQUIPPED) {
            r->status = EIF_SMP_S_REFUSE_TOKEN_BUSY;
            return;
        }
        tok->active = false; /* old owner gone: native cleanup owns it */
        memset(tok, 0, sizeof *tok);
    }

    s = eif_smp_check_child(ops, q->owner, q->has_expected_child, q->expected_child, &row, &child);
    if (s != EIF_SMP_S_EQUIPPED) { r->status = s; return; }

    if (!ops->read_held_row(ops->ctx, q->owner, &h1) || !h1.row_valid ||
        (!h1.empty && !(ops->held_supported && ops->held_supported(ops->ctx, q->owner, &h1))) ||
        (h1.selected == 0u && !h1.empty) || h1.selected == EIF_SMP_SENTINEL || h1.selected == cfg->sample_selector) {
        r->status = EIF_SMP_S_REFUSE_HELD_ROW;
        return;
    }
    sel = h1.selected;

    /* Recheck immediately before the native op: owner, child, held row, selection. */
    s = eif_smp_check_owner(ops, q->owner);
    if (s != EIF_SMP_S_EQUIPPED) { r->status = s; return; }
    s = eif_smp_check_child(ops, q->owner, true, child, NULL, &child2);
    if (s != EIF_SMP_S_EQUIPPED) { r->status = s; return; }
    if (!ops->read_held_row(ops->ctx, q->owner, &h2) || !h2.row_valid || h2.empty != h1.empty || h2.selected != sel ||
        (!h2.empty && (!eif_smp_eq(h2.member, h1.member) ||
                       !(ops->held_supported && ops->held_supported(ops->ctx, q->owner, &h2))))) {
        r->status = EIF_SMP_S_REFUSE_HELD_ROW;
        return;
    }

    r->equip_issued = true;
    ns = ops->equip_temporary_held(ops->ctx, q->owner, cfg->container_resource, EIF_SMP_HANDOFF_FLAG,
                                   EIF_SMP_HANDOFF_CTX, &temp);
    r->temp = temp;
    if (ns != EIF_SMP_NATIVE_OK) {
        /* Partial failure: recover only an authenticated temporary, and only
         * retire after the held row is proven detached. */
        if (eif_smp_usable(temp)) {
            if (eif_smp_auth_temp(cfg, ops, q->owner, child, temp) == 3)
                r->partial_unretired = true; /* seen but not authenticated: left alone */
            else
                eif_smp_recover_partial(cfg, tok, ops, q->owner, child, temp, true,
                                        EIF_SMP_S_EQUIP_REFUSED, r);
        }
        r->status = EIF_SMP_S_EQUIP_REFUSED;
        return;
    }

    /* Verify the effect rather than trusting the return code. */
    {
        bool ok = false;
        r->vf.owner_status = (unsigned)eif_smp_check_owner(ops, q->owner);
        r->vf.auth = (unsigned)eif_smp_auth_temp(cfg, ops, q->owner, child, temp);
        memset(&h3, 0, sizeof h3);
        r->vf.read_ok = ops->read_held_row(ops->ctx, q->owner, &h3);
        r->vf.row_valid = h3.row_valid; r->vf.empty = h3.empty; r->vf.selected = h3.selected;
        r->vf.member_id = h3.member.id; r->vf.member_generation = h3.member.generation;
        r->vf.temp_id = temp.id; r->vf.temp_generation = temp.generation;
        {
            eif_smp_entity e;
            memset(&e, 0, sizeof e);
            if (eif_smp_usable(temp) && ops->resolve_entity(ops->ctx, temp.id, &e)) {
                r->vf.ent_resolved = e.resolved; r->vf.ent_alive = e.alive; r->vf.ent_attached = e.attached;
                r->vf.ent_owner_id = e.owner.id; r->vf.ent_owner_generation = e.owner.generation; r->vf.ent_resource = e.resource;
            }
        }
        r->vf.child_status = (unsigned)eif_smp_check_child(ops, q->owner, true, child, NULL, &child2);
        r->vf.valid = true;
        if (r->vf.owner_status == EIF_SMP_S_EQUIPPED && r->vf.auth == 0 &&
            r->vf.read_ok && h3.row_valid && !h3.empty &&
            h3.selected == cfg->sample_selector && eif_smp_eq(h3.member, temp) &&
            r->vf.child_status == EIF_SMP_S_EQUIPPED)
            ok = true;
        if (!ok) {
            if (eif_smp_usable(temp)) {
                if (eif_smp_auth_temp(cfg, ops, q->owner, child, temp) == 3)
                    r->partial_unretired = true;
                else
                    eif_smp_recover_partial(cfg, tok, ops, q->owner, child, temp, true,
                                            EIF_SMP_S_EQUIP_VERIFY_FAILED, r);
            }
            r->status = EIF_SMP_S_EQUIP_VERIFY_FAILED;
            return;
        }
    }

    tok->active = true;
    tok->phase = EIF_SMP_PHASE_HELD;
    tok->owner = q->owner;
    tok->child = child;
    tok->temp = temp;

    /* Explicit refresh on equip, even with unchanged counts: held then child. */
    r->refresh_requests++;
    if (!ops->request_refresh(ops->ctx, q->owner, temp)) { r->status = EIF_SMP_S_EQUIPPED_REFRESH_FAILED; return; }
    r->refresh_requests++;
    if (!ops->request_refresh(ops->ctx, q->owner, child)) { r->status = EIF_SMP_S_EQUIPPED_REFRESH_FAILED; return; }
    r->status = EIF_SMP_S_EQUIPPED;
}

/* Retire only the temporary entity, then verify the child and refresh it. */
static void eif_smp_finish_exit(const eif_samples_config *cfg, eif_samples_token *tok,
                                const eif_samples_ops *ops, eif_samples_result *r)
{
    eif_smp_ident child2 = {0, 0};
    int a = eif_smp_auth_temp(cfg, ops, tok->owner, tok->child, tok->temp);

    tok->phase = EIF_SMP_PHASE_RETIRE_PENDING;
    if (a == 3) { r->status = EIF_SMP_S_RETIRE_UNAUTHENTICATED; return; }
    if (a == 0) {
        r->retire_issued = true;
        if (ops->retire_temporary(ops->ctx, tok->owner, tok->temp) != EIF_SMP_NATIVE_OK) {
            r->status = EIF_SMP_S_RETIRE_FAILED;
            return;
        }
    } else if (a == 2) {
        r->retire_skipped_already_pending = true; /* native exit already requested removal */
    } /* a == 1: gone already */

    {
        eif_smp_ident owner = tok->owner, child = tok->child;
        memset(tok, 0, sizeof *tok);
        if (eif_smp_check_owner(ops, owner) != EIF_SMP_S_EQUIPPED ||
            eif_smp_check_child(ops, owner, true, child, NULL, &child2) != EIF_SMP_S_EQUIPPED) {
            r->status = EIF_SMP_S_CHILD_LOST; /* never replayed or recreated */
            return;
        }
        /* Explicit refresh of the persistent child, even if the total is unchanged. */
        r->refresh_requests++;
        if (!ops->request_refresh(ops->ctx, owner, child)) { r->status = EIF_SMP_S_EXITED_REFRESH_FAILED; return; }
        r->status = EIF_SMP_S_EXITED;
    }
}

static void eif_smp_do_exit(const eif_samples_config *cfg, eif_samples_token *tok,
                            const eif_samples_ops *ops, const eif_samples_request *q,
                            eif_samples_result *r)
{
    eif_samples_status s;
    eif_smp_held_row h, h2;
    eif_smp_exit_kind kind = q->to_selector == 0u ? EIF_SMP_EXIT_CANCEL : EIF_SMP_EXIT_SWAP;

    memset(&h, 0, sizeof h);
    memset(&h2, 0, sizeof h2);
    if (kind == EIF_SMP_EXIT_SWAP &&
        (q->to_selector == EIF_SMP_SENTINEL || q->to_selector == cfg->sample_selector)) {
        r->status = EIF_SMP_S_REFUSE_TARGET;
        return;
    }

    /* Owner bound by full identity before any native read. */
    if (!eif_smp_eq(q->owner, tok->owner)) {
        r->status = EIF_SMP_S_REFUSE_OWNER_STALE; /* same id, other generation */
        return;
    }
    if (q->has_expected_child && !eif_smp_eq(q->expected_child, tok->child)) {
        r->status = EIF_SMP_S_REFUSE_CHILD_STALE;
        return;
    }
    s = eif_smp_check_owner(ops, tok->owner);
    if (s != EIF_SMP_S_EQUIPPED) {
        /* Turnover: native cleanup owns it. Drop the token, act on nothing. */
        r->temp_orphaned = true;
        r->temp = tok->temp;
        memset(tok, 0, sizeof *tok);
        r->status = EIF_SMP_S_OWNER_TURNOVER;
        return;
    }

    if (tok->phase == EIF_SMP_PHASE_PARTIAL_RECOVERY) {
        eif_smp_recover_partial(cfg, tok, ops, tok->owner, tok->child, tok->temp, false,
                                EIF_SMP_S_EQUIP_REFUSED, r);
        return;
    }

    if (tok->phase == EIF_SMP_PHASE_RETIRE_PENDING) {
        /* Resume after native exit completed but retirement did not. */
        if (!ops->read_held_row(ops->ctx, tok->owner, &h) || !h.row_valid ||
            (!h.empty && eif_smp_eq(h.member, tok->temp)) || h.selected == cfg->sample_selector) {
            r->status = EIF_SMP_S_HELD_MISMATCH;
            return;
        }
        eif_smp_finish_exit(cfg, tok, ops, r);
        return;
    }

    if (!ops->read_held_row(ops->ctx, tok->owner, &h) || !h.row_valid || h.empty ||
        h.selected != cfg->sample_selector || !eif_smp_eq(h.member, tok->temp)) {
        r->status = EIF_SMP_S_HELD_MISMATCH; /* token kept, no native effect */
        return;
    }

    r->exit_issued = true;
    if (ops->native_exit(ops->ctx, tok->owner, kind, q->to_selector) != EIF_SMP_NATIVE_OK) {
        r->status = EIF_SMP_S_EXIT_REFUSED; /* still held, token kept, no retire */
        return;
    }
    if (eif_smp_check_owner(ops, tok->owner) != EIF_SMP_S_EQUIPPED) {
        r->temp_orphaned = true;
        r->temp = tok->temp;
        memset(tok, 0, sizeof *tok);
        r->status = EIF_SMP_S_OWNER_TURNOVER;
        return;
    }
    /* Verify the return: temp left the held row, selection left Samples (and
     * reached the swap target). Native chooses the previous selection. */
    if (!ops->read_held_row(ops->ctx, tok->owner, &h2) || !h2.row_valid ||
        (!h2.empty && eif_smp_eq(h2.member, tok->temp)) || h2.selected == cfg->sample_selector ||
        h2.selected == 0u || h2.selected == EIF_SMP_SENTINEL ||
        (kind == EIF_SMP_EXIT_SWAP && h2.selected != q->to_selector)) {
        r->status = EIF_SMP_S_EXIT_INCOMPLETE; /* token kept in HELD; no retire */
        return;
    }
    eif_smp_finish_exit(cfg, tok, ops, r);
}

/* Count changed while held (nonzero->nonzero or valid zero). Requests a held
 * refresh with the current total; the child display stays zero. */
void eif_samples_count_changed(const eif_samples_config *cfg, eif_samples_token *tok,
                               const eif_samples_ops *ops, eif_smp_ident owner, eif_samples_result *r)
{
    eif_smp_held_row h;
    eif_smp_child_row row;
    eif_smp_ident child = {0, 0};
    memset(r, 0, sizeof *r);
    memset(&h, 0, sizeof h);
    memset(&row, 0, sizeof row);
    if (!cfg || !cfg->valid || !tok || !ops || !eif_smp_ops_complete(ops)) { r->status = EIF_SMP_S_REFUSE_OPS; return; }
    if (!tok->active || tok->phase != EIF_SMP_PHASE_HELD) { r->status = EIF_SMP_S_NOT_ACTIVE; return; }
    if (!eif_smp_eq(owner, tok->owner) || eif_smp_check_owner(ops, owner) != EIF_SMP_S_EQUIPPED) {
        r->status = EIF_SMP_S_STALE_REQUEST_DROPPED; /* no stale write */
        return;
    }
    if (eif_smp_check_child(ops, owner, true, tok->child, &row, &child) != EIF_SMP_S_EQUIPPED) {
        r->status = EIF_SMP_S_STALE_REQUEST_DROPPED;
        return;
    }
    if (!ops->read_held_row(ops->ctx, owner, &h) || !h.row_valid || h.empty ||
        h.selected != cfg->sample_selector || !eif_smp_eq(h.member, tok->temp)) {
        r->status = EIF_SMP_S_HELD_MISMATCH;
        return;
    }
    r->refresh_requests++;
    r->status = ops->request_refresh(ops->ctx, owner, tok->temp) ? EIF_SMP_S_REFRESHED : EIF_SMP_S_REFRESH_FAILED;
}

/* Build the sample_fill.h view for one native invocation from live reads.
 * Returns false (no view) unless every binding holds; the stock setter then
 * keeps stock_value via eif_sample_fill_scalar(NULL,...). */
bool eif_samples_fill_view(const eif_samples_config *cfg, const eif_samples_token *tok,
                           const eif_samples_ops *ops, eif_smp_ident owner, eif_sample_fill_view *view)
{
    eif_smp_child_row row;
    eif_smp_held_row h;
    eif_smp_ident child = {0, 0};
    memset(&row, 0, sizeof row);
    memset(&h, 0, sizeof h);
    memset(view, 0, sizeof *view);
    if (!cfg || !cfg->valid || !tok || !ops || !eif_smp_ops_complete(ops)) return false;
    if (!tok->active || tok->phase == EIF_SMP_PHASE_PARTIAL_RECOVERY || !eif_smp_eq(owner, tok->owner) ||
        eif_smp_check_owner(ops, owner) != EIF_SMP_S_EQUIPPED)
        return false;
    if (eif_smp_check_child(ops, owner, true, tok->child, &row, &child) != EIF_SMP_S_EQUIPPED) return false;
    if (!ops->read_held_row(ops->ctx, owner, &h) || !h.row_valid) return false;
    view->owner = owner;
    view->child = child;
    view->held = tok->temp;
    view->child_total = row.total;
    view->child_row_current = row.row_valid;
    view->samples_selected = !h.empty && h.selected == cfg->sample_selector && eif_smp_eq(h.member, tok->temp);
    return true;
}

void eif_samples_dispatch(const eif_samples_config *cfg, eif_samples_token *tok,
                          const eif_samples_ops *ops, const eif_samples_request *q,
                          eif_samples_result *r)
{
    memset(r, 0, sizeof *r);
    if (!q) { r->status = EIF_SMP_S_FORWARDED; r->forwarded = true; return; }
    if (!cfg || !cfg->valid || !tok || !ops) { eif_smp_forward(r, q); return; }
    switch (q->action) {
    case EIF_SMP_ACT_EQUIP:
        if (q->selector != cfg->sample_selector) { eif_smp_forward(r, q); return; }
        if (!eif_smp_ops_complete(ops)) { r->status = EIF_SMP_S_REFUSE_OPS; return; }
        eif_smp_do_equip(cfg, tok, ops, q, r);
        return;
    case EIF_SMP_ACT_EXIT:
        /* Not ours unless Samples is the selector being left and a token exists. */
        if (q->selector != cfg->sample_selector || !tok->active) { eif_smp_forward(r, q); return; }
        if (q->owner.id != tok->owner.id && eif_smp_usable(q->owner)) { eif_smp_forward(r, q); return; }
        if (!eif_smp_ops_complete(ops)) { r->status = EIF_SMP_S_REFUSE_OPS; return; }
        eif_smp_do_exit(cfg, tok, ops, q, r);
        return;
    case EIF_SMP_ACT_OTHER:
    default:
        eif_smp_forward(r, q);
        return;
    }
}

#endif /* EIF_SAMPLE_EQUIP_CANCEL_C */
