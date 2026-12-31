#ifndef EIF_TEMPORARY_EQUIP_H
#define EIF_TEMPORARY_EQUIP_H
#include <stddef.h>
#include <stdint.h>

typedef enum { EIF_CARRIED_MEMBER, EIF_CREATE_ON_EQUIP } EifEquipKind;
typedef enum { EIF_REFUSED, EIF_DRAW_CARRIED, EIF_DRAW_TEMPORARY } EifEquipRoute;

typedef struct {
    uint32_t selector;
    uint64_t resource;
    uint64_t registration;
    EifEquipKind kind;
} EifEquipEntry;

static inline int eif_equip_entry_equal(const EifEquipEntry* a,const EifEquipEntry* b)
{
    return a && b && a->selector==b->selector && a->resource==b->resource &&
        a->registration==b->registration && a->kind==b->kind;
}

typedef struct {
    uint32_t selector;
    uint64_t registration;
    uint64_t owner_incarnation;
} EifEquipConfirm;

/* The caller supplies only entries admitted by the provider. A confirmation
 * references a registration, never a caller-supplied spawn resource. */
static inline EifEquipRoute eif_equip_route(
    const EifEquipEntry *entries, size_t count, EifEquipConfirm confirm,
    uint64_t current_owner_incarnation, uint32_t carried_member,
    EifEquipEntry *selected)
{
    const EifEquipEntry *match = NULL;
    *selected = (EifEquipEntry){0};
    if (!current_owner_incarnation || confirm.owner_incarnation != current_owner_incarnation ||
        !confirm.registration || confirm.selector < 9 || confirm.selector == UINT32_MAX)
        return EIF_REFUSED;

    for (size_t i = 0; i < count; ++i) {
        if (entries[i].selector != confirm.selector)
            continue;
        if (match)
            return EIF_REFUSED;
        match = &entries[i];
    }
    if (!match || match->registration != confirm.registration || !match->resource)
        return EIF_REFUSED;

    switch (match->kind) {
    case EIF_CARRIED_MEMBER:
        if (!carried_member || carried_member == UINT32_MAX)
            return EIF_REFUSED;
        *selected = *match;
        return EIF_DRAW_CARRIED;
    case EIF_CREATE_ON_EQUIP:
        *selected = *match;
        return EIF_DRAW_TEMPORARY;
    }
    return EIF_REFUSED;
}
#endif
