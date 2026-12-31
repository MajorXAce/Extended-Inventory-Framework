#ifndef EIF_TEMPORARY_EQUIP_ENTRY_H
#define EIF_TEMPORARY_EQUIP_ENTRY_H
/* Provider-owned registry and one-shot ingress ticket for create-on-equip entries.
 * Private to the provider translation unit: no export, no public ABI. It reuses the
 * accepted EifEquipEntry/eif_equip_route predicate; it adds no second route rule.
 *
 * Two gates share eif_tmp_qualify():
 *   wheel admission   pair_wheel_draw_temporary()  qualifies, then arms the ticket
 *   state dispatch    pair_temporary_state()       re-qualifies, then consumes the ticket
 * The existing switch adapter is reached only after both. The registry holds no
 * resource except the one the consumer declared at registration; a confirmation
 * carries a registration identity, never a resource. */
#include "temporary_equip.h"

#ifdef _WIN32
#define EIF_TMP_FENCE() MemoryBarrier()
#else
#define EIF_TMP_FENCE() __sync_synchronize()
#endif

enum { EIF_TMP_CAPACITY = 4 };

typedef enum {
    EIF_TMP_REG_OK,
    EIF_TMP_REG_BAD_KIND,       /* unsupported configuration: only create-on-equip lives here */
    EIF_TMP_REG_BAD_FIELDS,     /* selector < 9, UINT32_MAX, no resource, no registration */
    EIF_TMP_REG_DUPLICATE,      /* selector or registration already registered */
    EIF_TMP_REG_COLLIDES,       /* selector currently names a carried member */
    EIF_TMP_REG_FULL
} EifTmpRegResult;

/* Entries are immutable once published. Registration is single-writer (owner lane);
 * readers on other lanes read `count` first, so they see only published entries. */
typedef struct {
    EifEquipEntry entries[EIF_TMP_CAPACITY];
    volatile unsigned count;
} EifTmpRegistry;

static EifTmpRegResult eif_tmp_register(EifTmpRegistry *r, EifEquipEntry entry, int selector_is_carried)
{
    const unsigned n = r->count;
    if (entry.kind != EIF_CREATE_ON_EQUIP)
        return EIF_TMP_REG_BAD_KIND;
    if (entry.selector < 9u || entry.selector == UINT32_MAX || !entry.resource || !entry.registration)
        return EIF_TMP_REG_BAD_FIELDS;
    if (selector_is_carried)
        return EIF_TMP_REG_COLLIDES;
    for (unsigned i = 0; i < n; ++i)
        if (r->entries[i].selector == entry.selector || r->entries[i].registration == entry.registration)
            return EIF_TMP_REG_DUPLICATE;
    if (n >= EIF_TMP_CAPACITY)
        return EIF_TMP_REG_FULL;
    r->entries[n] = entry;
    EIF_TMP_FENCE();
    r->count = n + 1u;
    return EIF_TMP_REG_OK;
}

static const EifEquipEntry *eif_tmp_find(const EifTmpRegistry *r, uint32_t selector)
{
    const unsigned n = r->count;
    EIF_TMP_FENCE();
    for (unsigned i = 0; i < n; ++i)
        if (r->entries[i].selector == selector)
            return &r->entries[i];
    return NULL;
}

/* The one qualification both gates run. A selector that currently names a carried
 * member is ambiguous and is refused here; the carried route never reaches this code. */
static EifEquipRoute eif_tmp_qualify(const EifTmpRegistry *r, EifEquipConfirm confirm,
    uint64_t current_owner_incarnation, int selector_is_carried, EifEquipEntry *selected)
{
    const unsigned n = r->count;
    EifEquipEntry copy[EIF_TMP_CAPACITY];
    EifEquipRoute route;
    EIF_TMP_FENCE();
    *selected = (EifEquipEntry){0};
    if (selector_is_carried || n > EIF_TMP_CAPACITY)
        return EIF_REFUSED;
    for (unsigned i = 0; i < n; ++i)
        copy[i] = r->entries[i];
    route = eif_equip_route(copy, n, confirm, current_owner_incarnation, 0u, selected);
    if (route != EIF_DRAW_TEMPORARY) {
        *selected = (EifEquipEntry){0};
        return EIF_REFUSED;
    }
    return route;
}

/* Provider-owned seam for the downstream adapter. `bind` copies the registered
 * selector and resource into the adapter configuration and returns nonzero when that
 * configuration is supported; `unbind` undoes it when the equip is refused afterwards.
 * No binder installed means unsupported configuration. */
typedef struct {
    int (*bind)(void *ctx, const EifEquipEntry *entry);
    void (*unbind)(void *ctx, const EifEquipEntry *entry);
    void *ctx;
} EifTmpBinder;

/* One-shot ticket, written only by the wheel gate and spent only by the dispatch gate. */
typedef struct {
    unsigned armed;
    EifEquipEntry entry;
    uint64_t owner_incarnation;
    const void *record;
} EifTmpIngress;

static int eif_tmp_arm(EifTmpIngress *t, const EifEquipEntry *entry, uint64_t owner, const void *record)
{
    if (t->armed || !entry || !record || !owner)
        return 0;
    t->entry = *entry;
    t->owner_incarnation = owner;
    t->record = record;
    t->armed = 1;
    return 1;
}

static void eif_tmp_disarm(EifTmpIngress *t) { *t = (EifTmpIngress){0}; }

/* Dispatch gate. Spends the ticket on every call (success or not), then requires the
 * same record and selector, an unchanged owner, and a fresh qualification. */
static int eif_tmp_take(EifTmpIngress *t, const EifTmpRegistry *r, uint32_t requested,
    const void *record, uint64_t current_owner_incarnation, int selector_is_carried,
    EifEquipEntry *selected)
{
    const EifTmpIngress held = *t;
    EifEquipConfirm confirm;
    EifEquipEntry fresh;
    *selected = (EifEquipEntry){0};
    eif_tmp_disarm(t);
    if (!held.armed || held.record != record || held.entry.selector != requested ||
        held.owner_incarnation != current_owner_incarnation)
        return 0;
    confirm = (EifEquipConfirm){ held.entry.selector, held.entry.registration, held.owner_incarnation };
    if (eif_tmp_qualify(r, confirm, current_owner_incarnation, selector_is_carried, &fresh) != EIF_DRAW_TEMPORARY ||
        fresh.selector != held.entry.selector || fresh.resource != held.entry.resource ||
        fresh.registration != held.entry.registration)
        return 0;
    *selected = fresh;
    return 1;
}
#endif
