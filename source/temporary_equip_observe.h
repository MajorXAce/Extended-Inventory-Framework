#ifndef EIF_TEMPORARY_EQUIP_OBSERVE_H
#define EIF_TEMPORARY_EQUIP_OBSERVE_H
/* Passive observers for the selector-5 creation frame (EIF_TMP_OBSERVE builds only; observation, never a decision).
 *
 * Two natural-call observations are joined for ONE invocation of the frame:
 *   LOOKUP  window A94B14 (the call to 508E90): the shim runs the original call once, then reports the resource it was
 *           given (rdi) and the unchanged result (rax). Nothing is written, nothing is replaced.
 *   SPAWN   window A94C57 (before FDC140): the shim reports the creation-data pointer (r9). The list that 12E5590 filled
 *           is at [creation+0x50] and its count is that list's first dword (capacity 10; code interpretation, pinned only as
 *           instruction facts by verify009.py).
 * Results are kept apart: a valid MISS (NULL), a bucket whose first dword is a valid ZERO, a bucket with a non-zero VALUE,
 * and UNREADABLE are different outcomes; a missing observation is the absence of a record, never a zero. A joined record
 * exists only when both halves came from the same thread, the same frame resource, the same owner key and the same class
 * (SUBJECT = inside the admitted private equip, CONTROL = a stock invocation using the stock selector-5 id). Anything else
 * is counted and dropped. Bounded: fixed ring of EIF_OBS_RING joined records, no allocation, no blocking (a busy collision
 * is counted and skipped), reads are length- and alignment-bounded through one reader callback. */
#include <stdint.h>
#include <string.h>
#include <windows.h>

#define EIF_OBS_RING 8u
#define EIF_OBS_LIST_CAP 10u          /* 12E5590 appends at most ten entries */
#define EIF_OBS_FRAME_SPAN 0x800u     /* the list and the creation data live in the same stack frame */

typedef enum { EIF_OBS_LK_NONE = 0, EIF_OBS_LK_MISS, EIF_OBS_LK_ZERO, EIF_OBS_LK_VALUE, EIF_OBS_LK_UNREADABLE } EifObsLookup;
typedef enum { EIF_OBS_LS_NONE = 0, EIF_OBS_LS_COUNT, EIF_OBS_LS_UNREADABLE, EIF_OBS_LS_INVALID } EifObsList;
typedef enum { EIF_OBS_CLASS_NONE = 0, EIF_OBS_CLASS_SUBJECT, EIF_OBS_CLASS_CONTROL } EifObsClass;

typedef struct {
    uint32_t seq, thread, owner_key, first_dword, count;
    uint64_t resource;
    EifObsClass cls;
    EifObsLookup lookup;
    EifObsList list;
} EifObsRecord;

/* What the provider knows at the moment of the call (all read-only facts). */
typedef struct {
    int admitted;                 /* inside the admitted private equip (adapter begun, state taken, not bad) */
    uint64_t registered_resource; /* the Samples resource while admitted */
    uint64_t stock_resource;      /* 16F397CA5F51F271 */
    uint32_t admitted_owner_key;  /* adapter owner key while admitted */
    uint32_t thread;
} EifObsContext;

typedef int (*EifObsRead)(const void *at, void *out, size_t n);   /* 1 only when exactly n bytes were read */

typedef struct {
    volatile long busy;
    struct { int valid; uint32_t thread, owner_key, first_dword; uint64_t resource; EifObsClass cls; EifObsLookup lookup; } pending;
    EifObsRecord ring[EIF_OBS_RING];
    uint32_t next_seq, written;
    uint32_t n_lookup, n_spawn, n_joined, n_unrelated, n_ambiguous, n_orphan_spawn, n_orphan_lookup, n_contended, n_overflow;
} EifObs;

static EifObsClass eif_obs_class(const EifObsContext *x, uint64_t resource)
{
    if (x->admitted) return resource == x->registered_resource && x->registered_resource != x->stock_resource ? EIF_OBS_CLASS_SUBJECT : EIF_OBS_CLASS_NONE;
    return resource == x->stock_resource ? EIF_OBS_CLASS_CONTROL : EIF_OBS_CLASS_NONE;
}

static int eif_obs_enter(EifObs *o) { return InterlockedCompareExchange(&o->busy, 1, 0) == 0; }
static void eif_obs_leave(EifObs *o) { InterlockedExchange(&o->busy, 0); }

/* Default reader: a bounded SEH copy. Host tests substitute a fake to model unreadable memory. */
static int eif_obs_read_seh(const void *at, void *out, size_t n)
{
    if (!at || !out || !n) return 0;
    __try { memcpy(out, at, n); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

/* LOOKUP window: `resource` = rdi (the frame's resource, also the lookup operand), `result` = rax from the ORIGINAL 508E90
 * call (already executed, value unchanged), `owner_src` = r13 (owner key at +8, the field the stock handoff reads). */
static void eif_obs_lookup(EifObs *o, const EifObsContext *x, EifObsRead rd, uint64_t resource, uint64_t result, uint64_t owner_src)
{
    EifObsClass cls;
    uint32_t owner = 0, first = 0;
    EifObsLookup kind;
    if (!o || !x || !rd) return;
    cls = eif_obs_class(x, resource);
    if (cls == EIF_OBS_CLASS_NONE) { if (eif_obs_enter(o)) { ++o->n_unrelated; eif_obs_leave(o); } return; }
    if (!owner_src || (owner_src & 3u) || !rd((const void *)(uintptr_t)(owner_src + 8u), &owner, 4u)) owner = 0;
    if (result == 0u) kind = EIF_OBS_LK_MISS;
    else if ((result & 3u) || !rd((const void *)(uintptr_t)result, &first, 4u)) kind = EIF_OBS_LK_UNREADABLE;
    else kind = first == 0u ? EIF_OBS_LK_ZERO : EIF_OBS_LK_VALUE;
    if (!eif_obs_enter(o)) { InterlockedIncrement((volatile long *)&o->n_contended); return; }
    ++o->n_lookup;
    if (o->pending.valid) ++o->n_orphan_lookup;   /* a lookup that never reached its spawn: replaced, not joined */
    o->pending.valid = 1; o->pending.thread = x->thread; o->pending.owner_key = owner; o->pending.first_dword = first;
    o->pending.resource = resource; o->pending.cls = cls; o->pending.lookup = kind;
    eif_obs_leave(o);
}

/* SPAWN window: `creation` = r9 (creation data), `resource` = rdi, `owner_src` = r13. */
static void eif_obs_spawn(EifObs *o, const EifObsContext *x, EifObsRead rd, uint64_t creation, uint64_t resource, uint64_t owner_src)
{
    EifObsClass cls;
    uint32_t owner = 0, count = 0;
    uint64_t list = 0;
    EifObsList lk = EIF_OBS_LS_UNREADABLE;
    if (!o || !x || !rd) return;
    cls = eif_obs_class(x, resource);
    if (cls == EIF_OBS_CLASS_NONE) { if (eif_obs_enter(o)) { ++o->n_unrelated; eif_obs_leave(o); } return; }
    if (!owner_src || (owner_src & 3u) || !rd((const void *)(uintptr_t)(owner_src + 8u), &owner, 4u)) owner = 0;
    if (creation && !(creation & 7u) && rd((const void *)(uintptr_t)(creation + 0x50u), &list, 8u)) {
        if (list == 0u) lk = EIF_OBS_LS_NONE;                                      /* a valid null: no list was supplied */
        else if ((list & 7u)) lk = EIF_OBS_LS_INVALID;
        else {
            uint64_t d = list > creation ? list - creation : creation - list;
            if (d > EIF_OBS_FRAME_SPAN) lk = EIF_OBS_LS_INVALID;                   /* not the same frame: refuse to trust it */
            else if (!rd((const void *)(uintptr_t)list, &count, 4u)) lk = EIF_OBS_LS_UNREADABLE;
            else lk = count > EIF_OBS_LIST_CAP ? EIF_OBS_LS_INVALID : EIF_OBS_LS_COUNT;
        }
    }
    if (!eif_obs_enter(o)) { InterlockedIncrement((volatile long *)&o->n_contended); return; }
    ++o->n_spawn;
    if (!o->pending.valid) { ++o->n_orphan_spawn; eif_obs_leave(o); return; }
    if (o->pending.thread != x->thread || o->pending.resource != resource || o->pending.cls != cls ||
        o->pending.owner_key != owner || (cls == EIF_OBS_CLASS_SUBJECT && (!owner || owner != x->admitted_owner_key))) {
        ++o->n_ambiguous; o->pending.valid = 0; eif_obs_leave(o); return;
    }
    {
        EifObsRecord *r = &o->ring[o->written % EIF_OBS_RING];
        if (o->written >= EIF_OBS_RING) ++o->n_overflow;                       /* the oldest unread record is overwritten */
        r->seq = ++o->next_seq; r->thread = x->thread; r->owner_key = owner; r->first_dword = o->pending.first_dword;
        r->count = lk == EIF_OBS_LS_COUNT ? count : 0u; r->resource = resource; r->cls = cls;
        r->lookup = o->pending.lookup; r->list = lk;
        ++o->written; ++o->n_joined; o->pending.valid = 0;
    }
    eif_obs_leave(o);
}
#endif
