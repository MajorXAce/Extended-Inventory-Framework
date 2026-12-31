#ifndef EIF_TEMPORARY_EQUIP_OWNER_H
#define EIF_TEMPORARY_EQUIP_OWNER_H
/* Provider-private same-owner key check for a create-on-equip request. No export, no ABI.
 *
 * Source facts used: entity_instance_capture() validates a u32 key as 22-bit index plus the
 * generation byte in bits 22..29 against the registry generation array; bits 30..31 are not
 * interpreted by it. The retained BoundSnapshot (registry owner) already holds the owner's
 * EntityInstance and its binding.owner key.
 *
 * What this adds: the opaque FULL u32 key (upper bits included) is compared as a whole to
 * binding.owner and carried unchanged; the capture only proves that the key's index/generation
 * is live in the retained registry and is the retained owner's lifetime. It never translates a
 * key into an eif_smp_ident (id, generation): that mapping is NOT supplied here and the switch
 * adapter's key_to_ident stays missing/fail closed. No HOST 16/16 encoding is used.
 *
 * "Remote" is refused only as far as the source proves it: a key that is not the retained
 * owner's full key, or whose capture is not the retained owner's lifetime. A native
 * is-local-owner predicate is not supplied. */
#include <stddef.h>
#include "bound_snapshot.h"

typedef enum {
    EIF_TMPOWN_OK,
    EIF_TMPOWN_ARGUMENTS,     /* null/zero operand, key 0 or UINT32_MAX, no incarnation/record */
    EIF_TMPOWN_RETIRED,       /* registry/actor retired or closed */
    EIF_TMPOWN_REENTRANT,     /* a bind is already live */
    EIF_TMPOWN_NOT_BOUND,     /* confirm without a live bind */
    EIF_TMPOWN_REMOTE,        /* not the retained owner's full key (any bit) */
    EIF_TMPOWN_STALE,         /* capture failed or is not the retained owner's lifetime */
    EIF_TMPOWN_RECORD,        /* different record than the bind */
    EIF_TMPOWN_INCARNATION    /* different owner incarnation than the bind */
} EifTmpOwnerResult;

typedef struct EifTmpOwner {
    unsigned live;
    uint32_t key;               /* full opaque key, never masked */
    uint64_t incarnation;
    const void* record;
    EntityInstance instance;
} EifTmpOwner;

static EifTmpOwnerResult eif_tmpown_check(EifTmpOwner* out, SnapshotRead read, void* user,
    const BoundSnapshot* retained, uint32_t key, uint64_t incarnation, const void* record, int retired)
{
    EntityInstance now = {0};
    if (retired) return EIF_TMPOWN_RETIRED;
    if (!out || !read || !retained || !record || !incarnation || !key || key == UINT32_MAX)
        return EIF_TMPOWN_ARGUMENTS;
    if (key != retained->binding.owner || key != retained->instance.entity) return EIF_TMPOWN_REMOTE;
    if (!entity_instance_capture(read, user, retained->instance.session, retained->instance.registry,
                                 key, &now) ||
        !entity_instance_same_lifetime(&now, &retained->instance)) return EIF_TMPOWN_STALE;
    *out = (EifTmpOwner){0, key, incarnation, record, now};
    return EIF_TMPOWN_OK;
}

/* Wheel gate: opens the one live bind. A second bind while live is a reentrant refusal. */
static EifTmpOwnerResult eif_tmpown_bind(EifTmpOwner* o, SnapshotRead read, void* user,
    const BoundSnapshot* retained, uint32_t key, uint64_t incarnation, const void* record, int retired)
{
    EifTmpOwner fresh;
    EifTmpOwnerResult r;
    if (!o) return EIF_TMPOWN_ARGUMENTS;
    if (o->live) return EIF_TMPOWN_REENTRANT;
    r = eif_tmpown_check(&fresh, read, user, retained, key, incarnation, record, retired);
    if (r != EIF_TMPOWN_OK) return r;
    fresh.live = 1;
    *o = fresh;
    return EIF_TMPOWN_OK;
}

/* State gate: fresh capture must equal the bound one (full key, incarnation, record, lifetime). */
static EifTmpOwnerResult eif_tmpown_confirm(const EifTmpOwner* o, SnapshotRead read, void* user,
    const BoundSnapshot* retained, uint32_t key, uint64_t incarnation, const void* record, int retired)
{
    EifTmpOwner fresh;
    EifTmpOwnerResult r;
    if (!o || !o->live) return EIF_TMPOWN_NOT_BOUND;
    r = eif_tmpown_check(&fresh, read, user, retained, key, incarnation, record, retired);
    if (r != EIF_TMPOWN_OK) return r;
    if (fresh.key != o->key) return EIF_TMPOWN_REMOTE;
    if (fresh.incarnation != o->incarnation) return EIF_TMPOWN_INCARNATION;
    if (fresh.record != o->record) return EIF_TMPOWN_RECORD;
    if (!entity_instance_same_lifetime(&fresh.instance, &o->instance)) return EIF_TMPOWN_STALE;
    return EIF_TMPOWN_OK;
}

static void eif_tmpown_release(EifTmpOwner* o) { if (o) *o = (EifTmpOwner){0}; }
static uint32_t eif_tmpown_key(const EifTmpOwner* o) { return o && o->live ? o->key : 0u; }
#endif
