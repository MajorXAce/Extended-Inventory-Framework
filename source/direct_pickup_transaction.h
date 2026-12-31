/* Pure direct-pickup transaction state machine (USS-RESEARCH-DEPUTY-050).
 *
 * WHAT THIS IS: bookkeeping for one routed pickup, from "we decided to route this
 * interaction" to "the extra slot may be bound". The caller (root-owned native
 * adapter) reads the game, builds the evidence structs below and feeds them in.
 *
 * WHAT THIS IS NOT: it reads no game or SDK memory, calls no native function,
 * stores no function pointer, writes nothing, selects nothing, publishes nothing and
 * never calls extra_slot_bind. It reuses the EntityInstance TYPE and its pure
 * same-lifetime comparison from entity_instance.h; it never calls the capture
 * function in that header. Time is a caller-supplied monotonic tick (unit chosen by
 * the caller, e.g. milliseconds); this header never reads a clock.
 *
 * Decisions this module does NOT make (unknown or root-owned, see the report):
 *   - what native code does when a candidate cannot be routed (D1): CONFLICT and
 *     HOLD_TERMINAL only REPORT the situation. Falling back to the native role-3
 *     path can displace the ordinary support; nothing here prevents that.
 *   - native event / auto-select / requested-selector behaviour (stays native).
 *   - the real sidecar bind: dp_poll only says "eligible"; the caller performs
 *     extra_slot_bind and then reports the result with dp_commit_bound.
 *
 * Boundary contracts (USS-RESEARCH-DEPUTY-051):
 *   - Ordinary support coherence is the NARROW first-experiment contract only: policy selector 3 <-> stock field 2
 *     (owner row offset 8, identical in both existing selector/offset tables). Any other selector is rejected as
 *     UNSUPPORTED_POLICY; this header never indexes the stock array by a selector.
 *   - Entry window: entry_window bounds the time from dp_enter to the OBSERVED native return. A poll enforces it when no
 *     return is seen; dp_returned enforces it when a return is seen late. A native call cannot be aborted or retried, so
 *     a late return is recorded as TERMINAL ENTRY_OVERRUN (entered/returned history kept) and never opens a settle window.
 *   - Bind authorization: BIND_ELIGIBLE is not permission to bind. The caller must call dp_authorize_bind IMMEDIATELY
 *     BEFORE the real extra_slot_bind; it refuses past the settle deadline or when the eligible poll is older than
 *     commit_window or was revoked by a later poll. dp_commit_bound / dp_commit_failed REPORT what actually happened and
 *     are never refused for being late: a late or unauthorized report of a bind that really happened is recorded as
 *     TERMINAL COMMIT_LATE with bound=1 and the registration kept. That does NOT undo the sidecar bind; the caller must
 *     invalidate the sidecar itself (extra_slot_invalidate is diagnostic only, not native cleanup).
 *
 * State summary:
 *   NONE -> RESERVED -> ENTERED -> PENDING_SETTLE -> BOUND
 *   RESERVED -> NONE      cancel/expiry/mismatch BEFORE any native effect
 *   ENTERED/PENDING/BOUND -> TERMINAL     after effect entry nothing is cancelled or
 *                                         rolled back; identity and history are kept
 *   TERMINAL -> NONE      only by the explicit dp_reset (NOT a native cleanup)
 */
#ifndef USS_DIRECT_PICKUP_TRANSACTION_H
#define USS_DIRECT_PICKUP_TRANSACTION_H
#include "entity_instance.h"

#define DP_STOCK_FIELDS 6u   /* owner row dwords at row offsets 0,4,8,12,16,24 (extra_slot_evidence_valid) */
#define DP_ORDINARY_SELECTOR 3u    /* the only supported policy selector (first experiment) */
#define DP_ORDINARY_STOCK_INDEX 2u /* stock[2] = owner row offset 8 = the ordinary support field for selector 3 */
#define DP_ROLE_ATTACH_ONLY 0u /* the reviewed attach role passed to native 9AE030 (049 audit) */

typedef enum DpPhase {DP_NONE=0,DP_RESERVED,DP_ENTERED,DP_PENDING_SETTLE,DP_BOUND,DP_TERMINAL} DpPhase;
typedef enum DpDecision {DP_PASS_THROUGH=1,DP_ROUTED,DP_CONFLICT,DP_HOLD_TERMINAL} DpDecision;
typedef enum DpReason {
    DP_OK=0,DP_WAITING,DP_BIND_ELIGIBLE,
    /* pass-through: nothing was reserved, the native call is unchanged */
    DP_NOT_ELIGIBLE,DP_BAD_EVIDENCE,DP_WRONG_THREAD,DP_WRONG_TYPE,DP_ORDINARY_NOT_HELD,
    DP_ALREADY_PARENTED,DP_MEMBER_IN_STOCK,DP_CLOCK,DP_TOKEN_EXHAUSTED,DP_UNSUPPORTED_POLICY,DP_STOCK_INCOHERENT,
    /* conflict (report only) */
    DP_PENDING_SAME_MEMBER,DP_PENDING_OTHER,DP_SLOT_OCCUPIED,
    /* refusals that change nothing, or cancel before any effect */
    DP_STALE_TOKEN,DP_STALE_ELIGIBILITY,DP_WRONG_PHASE,DP_ENTRY_MISMATCH,DP_RESERVATION_EXPIRED,DP_BAD_ARGUMENT,
    /* terminal reasons (after effect entry) */
    DP_ENTERED_NO_RETURN,DP_POST_INCOMPLETE,DP_POST_SESSION,DP_POST_ACTOR,DP_POST_MEMBER,DP_POST_RESOURCE,
    DP_POST_DESCRIPTOR,DP_POST_PARENT,DP_POST_STOCK,DP_POST_ORDINARY,DP_SETTLE_DEADLINE,DP_SETTLE_CLOCK,
    DP_COMMIT_REJECTED,DP_COMMIT_LATE,DP_ENTRY_OVERRUN,DP_CONTEXT_LOST,DP_EPOCH_CHANGED
} DpReason;

/* One coherent set of facts read by the caller. All identity here is evidence, not authority. */
typedef struct DpEvidence {
    EntityInstance actor,member;     /* same session/registry; the session is the epoch */
    uint64_t resource;               /* expected resource of the member */
    unsigned char descriptor[24];    /* member descriptor; +0 resource word, +8 entity */
    uint32_t parent;                 /* member parent: ground/other BEFORE attach, actor AFTER */
    uint32_t stock[DP_STOCK_FIELDS]; /* owner row stock dwords */
    uint32_t ordinary_member,held,active_selector;
    unsigned complete;               /* caller asserts every read in this set succeeded and was re-read */
    unsigned settled;                /* caller's result of the existing settled formula (post-attach only) */
} DpEvidence;

typedef struct DpCandidate {
    DpEvidence evidence;             /* PRE-attach: parent may be anything except the actor */
    unsigned utility_eligible;       /* explicit policy decision by the caller */
    unsigned game_thread;            /* caller is on the game thread inside the handler */
    uint32_t interaction_type;       /* native interaction subrecord type (category), kept apart from roles */
    uint32_t observed_role,observed_flag; /* [rsp+0x50] / [rsp+0x54] at the call; recorded, never edited */
    unsigned owned_pickup_frame;     /* exact owning frame and configured incoming destination */
} DpCandidate;

enum {DP_HELD_ORDINARY=0,DP_HELD_WEAPON=1};
typedef struct DpPolicy {
    unsigned held_policy;             /* zero keeps legacy experiment; WEAPON accepts coherent native weapon slots */
    uint32_t ordinary_selector;      /* selector that must be active and held (first experiment: 3) */
    uint32_t accepted_type;          /* interaction type routed by this policy (first experiment: 3) */
    uint64_t reserve_window;         /* ticks from reserve to effect entry */
    uint64_t entry_window;           /* ticks from dp_enter to the observed native return (poll: none seen; returned: late) */
    uint64_t commit_window;          /* max age of an eligible poll at dp_authorize_bind (0 = same tick only) */
    uint64_t settle_window;          /* ticks from native return to the settle deadline */
    unsigned descriptor_bytes;       /* descriptor prefix compared pre vs post attach; 24 mirrors extra_slot_current,
                                        whether the pre-attach tail is stable is UNKNOWN (use 12 to compare only resource+entity) */
} DpPolicy;

typedef struct DpIdentity {          /* what happened and to whom; survives TERMINAL */
    uint32_t actor_entity,member_entity,parent_seen;
    uint64_t session,token,registration;
    DpPhase phase_at_end;DpReason reason;
    unsigned entered,returned,verified,eligible_seen,authorized_seen,bound,bound_late;
    uint64_t reserve_tick,entry_tick,return_tick,end_tick;
} DpIdentity;

typedef struct DpTransaction {
    DpPolicy policy;
    DpPhase phase;
    DpIdentity current,last_terminal;
    DpCandidate reserved;            /* pre-attach snapshot taken at reserve */
    uint64_t next_token,pending_token;  /* pending_token != 0 only while RESERVED (consumed once by dp_enter) */
    uint64_t reserve_deadline,settle_deadline,last_tick;
    unsigned eligible;               /* last poll said BIND_ELIGIBLE and nothing changed since */
    unsigned authorized;             /* dp_authorize_bind succeeded and no poll has intervened */
    uint64_t eligible_tick,authorized_tick;
    unsigned resets,cancels_before_effect,terminals;
} DpTransaction;

static inline int dp_instance_ok(const EntityInstance* e)
{
    return e && e->session && e->registry && e->entity && e->entity!=UINT32_MAX &&
        e->index==(e->entity&0x3fffffu) && e->index<e->capacity &&
        e->generation==(unsigned char)((e->entity>>22)&0xffu);
}
static inline int dp_in_stock(const uint32_t* stock,uint32_t value)
{
    unsigned i;for(i=0;i<DP_STOCK_FIELDS;++i)if(stock[i]==value)return 1;return 0;
}
static inline unsigned dp_count_in_stock(const uint32_t* stock,uint32_t value)
{
    unsigned i,n=0;for(i=0;i<DP_STOCK_FIELDS;++i)if(stock[i]==value)++n;return n;
}
/* Identity common to pre- and post-attach evidence. Returns DP_OK or the reason. */
static inline DpReason dp_identity_policy(const DpEvidence* e,unsigned any_weapon)
{
    if(!e || !e->complete || !dp_instance_ok(&e->actor) || !dp_instance_ok(&e->member) ||
       e->actor.session!=e->member.session || e->actor.registry!=e->member.registry ||
       e->actor.entity==e->member.entity || !e->resource ||
       binding_u32(e->descriptor+8)!=e->member.entity || binding_u64(e->descriptor)!=e->resource ||
       (!e->ordinary_member&&!any_weapon) || e->ordinary_member==UINT32_MAX || e->ordinary_member==e->member.entity ||
       (e->ordinary_member&&!dp_in_stock(e->stock,e->ordinary_member)))return DP_BAD_EVIDENCE;
    return DP_OK;
}
static inline DpReason dp_identity_ok(const DpEvidence* e){return dp_identity_policy(e,0);}
static inline int dp_native_weapon_held(const DpEvidence* e)
{return e&&e->active_selector>=1&&e->active_selector<=3&&e->held&&e->held!=UINT32_MAX&&e->held==e->stock[e->active_selector-1];}
static inline int dp_add_ok(uint64_t base,uint64_t window,uint64_t* out)
{if(window>UINT64_MAX-base)return 0;*out=base+window;return 1;}
static inline void dp_finish(DpTransaction* t,DpPhase from,DpReason reason,uint64_t now)
{
    t->current.phase_at_end=from;t->current.reason=reason;t->current.end_tick=now;
    t->last_terminal=t->current;t->phase=DP_TERMINAL;t->eligible=0;t->authorized=0;t->pending_token=0;++t->terminals;
}
static inline void dp_init(DpTransaction* t,const DpPolicy* policy)
{
    memset(t,0,sizeof(*t));
    if(policy)t->policy=*policy;
    if(t->policy.descriptor_bytes==0 || t->policy.descriptor_bytes>24)t->policy.descriptor_bytes=24;
    t->next_token=1;t->phase=DP_NONE;
}
/* Does extra lookup/registration exist for consumers? Only after the explicit commit. */
static inline int dp_extra_visible(const DpTransaction* t){return t && t->phase==DP_BOUND;}

/* Step 1: decide. Reserves identity only. NEVER selects a native fallback.
 * PASS_THROUGH: nothing reserved; call native unchanged.
 * ROUTED: reserved (*token set); call dp_enter immediately before the native call.
 * CONFLICT / HOLD_TERMINAL: a transaction already exists; reported only. */
static inline DpDecision dp_reserve(DpTransaction* t,const DpCandidate* c,uint64_t now,DpReason* reason,uint64_t* token)
{
    DpReason why=DP_OK;uint64_t deadline=0;const DpEvidence* e;
    if(reason)*reason=DP_BAD_ARGUMENT;
    if(!t || !c || !token)return DP_PASS_THROUGH;
    *token=0;e=&c->evidence;
    if(t->phase==DP_TERMINAL){if(reason)*reason=t->last_terminal.reason;return DP_HOLD_TERMINAL;}
    if(t->phase==DP_BOUND){if(reason)*reason=DP_SLOT_OCCUPIED;return DP_CONFLICT;}
    if(t->phase!=DP_NONE){
        if(reason)*reason=(e->complete && e->member.entity==t->current.member_entity)?DP_PENDING_SAME_MEMBER:DP_PENDING_OTHER;
        return DP_CONFLICT;
    }
    if(!c->game_thread)why=DP_WRONG_THREAD;
    else if(!c->utility_eligible)why=DP_NOT_ELIGIBLE;
    else if(c->interaction_type!=t->policy.accepted_type)why=DP_WRONG_TYPE;
    else if(now<t->last_tick || !dp_add_ok(now,t->policy.reserve_window,&deadline))why=DP_CLOCK;
    else if(t->policy.held_policy>DP_HELD_WEAPON||t->policy.ordinary_selector!=DP_ORDINARY_SELECTOR)why=DP_UNSUPPORTED_POLICY;
    else if(t->next_token==UINT64_MAX)why=DP_TOKEN_EXHAUSTED;
    else if((why=dp_identity_policy(e,t->policy.held_policy==DP_HELD_WEAPON))!=DP_OK){}
    /* PRE-attach shape: the member must not already belong to the actor, must not sit in a stock field, and the
     * ordinary support is the selected, held weapon (no forced primary in the first experiment). */
    else if(e->parent==e->actor.entity)why=DP_ALREADY_PARENTED;
    else if(dp_in_stock(e->stock,e->member.entity))why=DP_MEMBER_IN_STOCK;
    /* Selector 3 <-> stock field 2: the ordinary member must BE that field, appear in no other stock field, and be held. */
    else if(e->stock[DP_ORDINARY_STOCK_INDEX]!=e->ordinary_member || (e->ordinary_member&&dp_count_in_stock(e->stock,e->ordinary_member)!=1))why=DP_STOCK_INCOHERENT;
    else if(t->policy.held_policy==DP_HELD_WEAPON?(!c->owned_pickup_frame&&!dp_native_weapon_held(e)):(e->active_selector!=DP_ORDINARY_SELECTOR || e->held!=e->stock[DP_ORDINARY_STOCK_INDEX]))why=DP_ORDINARY_NOT_HELD;
    if(why!=DP_OK){if(reason)*reason=why;return DP_PASS_THROUGH;}
    memset(&t->current,0,sizeof(t->current));
    t->reserved=*c;t->current.actor_entity=e->actor.entity;t->current.member_entity=e->member.entity;
    t->current.session=e->actor.session;t->current.parent_seen=e->parent;t->current.reserve_tick=now;
    t->current.token=t->next_token;*token=t->next_token;t->pending_token=t->next_token++;
    t->reserve_deadline=deadline;t->last_tick=now;t->eligible=0;t->phase=DP_RESERVED;
    if(reason)*reason=DP_OK;
    return DP_ROUTED;
}
static inline void dp_cancel_reservation(DpTransaction* t,uint64_t now)
{
    t->phase=DP_NONE;t->pending_token=0;++t->cancels_before_effect;
    memset(&t->current,0,sizeof(t->current));memset(&t->reserved,0,sizeof(t->reserved));
    if(now>t->last_tick)t->last_tick=now;
}
/* Cancel BEFORE effect entry. After entry there is nothing to cancel: WRONG_PHASE. */
static inline DpReason dp_cancel_before_entry(DpTransaction* t,uint64_t token,uint64_t now)
{
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_RESERVED)return DP_WRONG_PHASE;
    if(!token || token!=t->pending_token)return DP_STALE_TOKEN;
    dp_cancel_reservation(t,now);return DP_OK;
}
/* Step 2: call immediately BEFORE the native call. Consumes the reservation exactly once.
 * On DP_OK the caller must call native with role *attach_role (0). On any other reason no effect has
 * been entered; a mismatch/expiry/clock problem also cancels the reservation (RESERVED -> NONE). */
static inline DpReason dp_enter(DpTransaction* t,uint64_t token,uint32_t actor_entity,uint32_t member_entity,
    uint64_t now,uint32_t* attach_role)
{
    if(!t || !attach_role)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_RESERVED)return DP_WRONG_PHASE;
    if(!token || token!=t->pending_token)return DP_STALE_TOKEN;   /* second entry with the same token fails here */
    if(now<t->last_tick){dp_cancel_reservation(t,now);return DP_CLOCK;}
    if(now>t->reserve_deadline){dp_cancel_reservation(t,now);return DP_RESERVATION_EXPIRED;}
    if(actor_entity!=t->current.actor_entity || member_entity!=t->current.member_entity){dp_cancel_reservation(t,now);return DP_ENTRY_MISMATCH;}
    t->pending_token=0;t->phase=DP_ENTERED;t->current.entered=1;t->current.entry_tick=now;t->last_tick=now;
    *attach_role=DP_ROLE_ATTACH_ONLY;return DP_OK;
}
/* Post-attach verification against the reservation snapshot. */
static inline DpReason dp_verify_post_policy(const DpTransaction* t,const DpEvidence* e,unsigned conserve_stock)
{
    const DpEvidence* r=&t->reserved.evidence;unsigned i;
    if(!e || !e->complete)return DP_POST_INCOMPLETE;
    /* Most specific reason first: compare against the reservation before the generic shape check. */
    if(e->actor.session!=r->actor.session || e->member.session!=r->member.session)return DP_POST_SESSION;
    if(!entity_instance_same_lifetime(&e->actor,&r->actor))return DP_POST_ACTOR;
    if(!entity_instance_same_lifetime(&e->member,&r->member))return DP_POST_MEMBER;
    if(e->resource!=r->resource)return DP_POST_RESOURCE;
    if(memcmp(e->descriptor,r->descriptor,t->policy.descriptor_bytes))return DP_POST_DESCRIPTOR;
    if(e->parent!=e->actor.entity)return DP_POST_PARENT;
    if(conserve_stock)for(i=0;i<DP_STOCK_FIELDS;++i)if(e->stock[i]!=r->stock[i])return DP_POST_STOCK;
    if(dp_in_stock(e->stock,e->member.entity))return DP_POST_STOCK;
    if(conserve_stock&&e->ordinary_member!=r->ordinary_member)return DP_POST_ORDINARY;
    /* Generic shape (instance fields, descriptor entity word) last: anything specific above wins. */
    if(dp_identity_policy(e,conserve_stock?t->policy.held_policy==DP_HELD_WEAPON:1)!=DP_OK)return DP_POST_INCOMPLETE;
    return DP_OK;
}
/* Immediate effect conservation stays strict. Ongoing ownership after a proven
 * whole return may coexist with unrelated stock/ordinary-member changes. */
static inline DpReason dp_verify_post(const DpTransaction* t,const DpEvidence* e)
{return dp_verify_post_policy(t,e,1);}
static inline DpReason dp_verify_owned(const DpTransaction* t,const DpEvidence* e)
{return dp_verify_post_policy(t,e,0);}
/* Step 3: the native call returned. Verifies identity/parent/stock/ordinary membership; the settled bit is NOT required yet. */
static inline DpReason dp_returned(DpTransaction* t,uint64_t token,const DpEvidence* post,uint64_t now)
{
    DpReason why;uint64_t limit;
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_ENTERED)return DP_WRONG_PHASE;
    if(token!=t->current.token)return DP_STALE_TOKEN;
    t->current.returned=1;t->current.return_tick=now;
    if(now<t->last_tick){dp_finish(t,DP_ENTERED,DP_SETTLE_CLOCK,t->last_tick);return DP_SETTLE_CLOCK;}
    t->last_tick=now;
    /* Late return: recorded, never promoted into a fresh settle window (the call can neither be aborted nor retried). */
    if(!dp_add_ok(t->current.entry_tick,t->policy.entry_window,&limit) || now>limit){
        if(post && post->complete)t->current.parent_seen=post->parent;
        dp_finish(t,DP_ENTERED,DP_ENTRY_OVERRUN,now);return DP_ENTRY_OVERRUN;
    }
    if((why=dp_verify_post(t,post))!=DP_OK){dp_finish(t,DP_ENTERED,why,now);return why;}
    if(!dp_add_ok(now,t->policy.settle_window,&t->settle_deadline)){dp_finish(t,DP_ENTERED,DP_SETTLE_CLOCK,now);return DP_SETTLE_CLOCK;}
    t->current.verified=1;t->current.parent_seen=post->parent;t->phase=DP_PENDING_SETTLE;t->eligible=0;return DP_OK;
}
/* Step 4: poll. post==NULL means "evidence unavailable this tick": no change except deadline/clock enforcement.
 * ENTERED: only the no-return timeout applies (the thread that entered native is the one that reports a return).
 * PENDING_SETTLE: DP_WAITING, DP_BIND_ELIGIBLE (the caller may now try the real bind), or a terminal reason. */
static inline DpReason dp_poll(DpTransaction* t,const DpEvidence* post,uint64_t now)
{
    DpReason why;uint64_t limit;
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase==DP_ENTERED){
        if(now<t->last_tick){dp_finish(t,DP_ENTERED,DP_SETTLE_CLOCK,t->last_tick);return DP_SETTLE_CLOCK;}
        t->last_tick=now;
        if(!dp_add_ok(t->current.entry_tick,t->policy.entry_window,&limit) || now>limit){dp_finish(t,DP_ENTERED,DP_ENTERED_NO_RETURN,now);return DP_ENTERED_NO_RETURN;}
        return DP_WAITING;
    }
    if(t->phase!=DP_PENDING_SETTLE)return DP_WRONG_PHASE;
    if(now<t->last_tick){dp_finish(t,DP_PENDING_SETTLE,DP_SETTLE_CLOCK,t->last_tick);return DP_SETTLE_CLOCK;}
    t->last_tick=now;
    if(now>t->settle_deadline){dp_finish(t,DP_PENDING_SETTLE,DP_SETTLE_DEADLINE,now);return DP_SETTLE_DEADLINE;}
    t->eligible=0;t->authorized=0;                 /* every poll revokes eligibility and any authorization */
    if(!post)return DP_WAITING;
    if((why=dp_verify_post(t,post))!=DP_OK){dp_finish(t,DP_PENDING_SETTLE,why,now);return why;}
    t->current.parent_seen=post->parent;
    if(!post->settled)return DP_WAITING;
    t->eligible=1;t->eligible_tick=now;t->current.eligible_seen=1;return DP_BIND_ELIGIBLE;
}
/* Step 5a: call IMMEDIATELY BEFORE the real extra_slot_bind. Nothing has been bound yet, so refusing is safe.
 * OK: eligibility is fresh (poll not older than commit_window, no later poll, not past the settle deadline).
 * SETTLE_DEADLINE (terminal) when now is past the deadline; STALE_ELIGIBILITY (not terminal: poll again) otherwise. */
static inline DpReason dp_authorize_bind(DpTransaction* t,uint64_t token,uint64_t now)
{
    uint64_t limit;
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_PENDING_SETTLE)return DP_WRONG_PHASE;
    if(token!=t->current.token)return DP_STALE_TOKEN;
    if(now<t->last_tick || (t->eligible && now<t->eligible_tick)){dp_finish(t,DP_PENDING_SETTLE,DP_SETTLE_CLOCK,t->last_tick);return DP_SETTLE_CLOCK;}
    t->last_tick=now;
    if(now>t->settle_deadline){dp_finish(t,DP_PENDING_SETTLE,DP_SETTLE_DEADLINE,now);return DP_SETTLE_DEADLINE;}
    if(!t->eligible || !dp_add_ok(t->eligible_tick,t->policy.commit_window,&limit) || now>limit){t->eligible=0;t->authorized=0;return DP_STALE_ELIGIBILITY;}
    t->authorized=1;t->authorized_tick=now;t->current.authorized_seen=1;return DP_OK;
}
/* Step 5b: REPORT the outcome of the real bind. Reporting never refuses on timing: a bind that really happened must be
 * recorded. OK -> BOUND only for an authorized, in-time report. A late/unauthorized report of a real bind is TERMINAL
 * COMMIT_LATE with bound=1 and the registration kept; that does not undo the sidecar bind (the caller must invalidate it).
 * registration == 0 means no bind happened: TERMINAL COMMIT_REJECTED. */
static inline DpReason dp_commit_bound(DpTransaction* t,uint64_t token,uint64_t registration,uint64_t now)
{
    uint64_t when;
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_PENDING_SETTLE)return DP_WRONG_PHASE;
    if(token!=t->current.token)return DP_STALE_TOKEN;
    when=now>t->last_tick?now:t->last_tick;
    if(!registration){dp_finish(t,DP_PENDING_SETTLE,DP_COMMIT_REJECTED,when);return DP_COMMIT_REJECTED;}
    t->current.registration=registration;t->current.bound=1;
    if(!t->authorized || now<t->last_tick || now<t->authorized_tick || now>t->settle_deadline){
        t->current.bound_late=1;dp_finish(t,DP_PENDING_SETTLE,DP_COMMIT_LATE,when);return DP_COMMIT_LATE;
    }
    t->last_tick=now;t->phase=DP_BOUND;t->eligible=0;t->authorized=0;return DP_OK;
}
/* The caller's real bind refused (or was never attempted): the native attachment remains; keep identity, stop. */
static inline DpReason dp_commit_failed(DpTransaction* t,uint64_t token,uint64_t now)
{
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_PENDING_SETTLE)return DP_WRONG_PHASE;
    if(token!=t->current.token)return DP_STALE_TOKEN;
    dp_finish(t,DP_PENDING_SETTLE,DP_COMMIT_REJECTED,now>t->last_tick?now:t->last_tick);return DP_OK;
}
/* Context loss, death, mission end or an unrecoverable read failure. Before entry the reservation is cancelled; after
 * entry the transaction becomes TERMINAL and keeps the identity (an attached weapon is not silently forgotten). */
static inline DpReason dp_context_lost(DpTransaction* t,DpReason why,uint64_t now)
{
    if(!t)return DP_BAD_ARGUMENT;
    if(why<DP_ENTERED_NO_RETURN)why=DP_CONTEXT_LOST;
    switch(t->phase){
    case DP_RESERVED:dp_cancel_reservation(t,now);return DP_OK;
    case DP_ENTERED:case DP_PENDING_SETTLE:case DP_BOUND:dp_finish(t,t->phase,why,now>t->last_tick?now:t->last_tick);return DP_OK;
    default:return DP_WRONG_PHASE;
    }
}
static inline DpReason dp_epoch_changed(DpTransaction* t,uint64_t new_session,uint64_t now)
{
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase==DP_NONE || t->phase==DP_TERMINAL || new_session==t->current.session)return DP_OK;
    return dp_context_lost(t,DP_EPOCH_CHANGED,now);
}
/* Explicit reset. TERMINAL only. This forgets software state; it is NOT native cleanup and does not undo an attachment.
 * The terminal record stays in last_terminal. Tokens keep counting up. */
static inline DpReason dp_reset(DpTransaction* t)
{
    if(!t)return DP_BAD_ARGUMENT;
    if(t->phase!=DP_TERMINAL)return DP_WRONG_PHASE;
    memset(&t->current,0,sizeof(t->current));memset(&t->reserved,0,sizeof(t->reserved));
    t->phase=DP_NONE;t->eligible=0;t->pending_token=0;++t->resets;return DP_OK;
}
#endif
