/* Every mod's slots in one table. Pure data: no game reads, no effects. The caller locks it.
 *
 * Mods hand their slots over in any order. When the table closes, the slots are sorted by mod ID and then slot name and
 * numbered from 9, so every PC with the same mods gets the same numbers. A "position" is a slot's place in that order
 * among the slots that carry a weapon; it is also its index in the provider's member array. */
#ifndef EIF_SLOT_TABLE_H
#define EIF_SLOT_TABLE_H
#include <stdio.h>
#include <stddef.h>
#include "eif.h"
#include "weapon_policy.h"
#include "slot_capacity.h"

#define EST_CARRIED_CAP EIF_CARRIED_SLOT_LIMIT       /* slots from all mods together */
#define EST_FIRST_NUMBER EIF_FIRST_EXTRA_SELECTOR
#define EST_ID_BYTES 64
#define EST_C4_BACKPACK UINT64_C(0x9b75217d8312dd67)

typedef struct EstSlot {
    char mod_id[EST_ID_BYTES], name[EIF_NAME_BYTES], label[EIF_NAME_BYTES];
    uint64_t accepts[EIF_ACCEPTS];
    uint32_t declared;           /* place in its own mod's list, from 0 */
    uint32_t number;             /* the extra-slot number, set at close */
    uint32_t carried;            /* 0 for the slot EIF numbers for itself (Samples) */
} EstSlot;

typedef struct EstTable {
    EstSlot slots[EST_CARRIED_CAP + 1u];
    uint32_t count, carried, closed;
} EstTable;

static inline int est_refuse(char* reason, size_t bytes, const char* format, const char* a, const char* b)
{
    if (reason && bytes)
        (void)_snprintf_s(reason, bytes, _TRUNCATE, format, a, b);
    return 0;
}

/* A name has 1 to 31 characters. */
static inline int est_text_ok(const char* text)
{
    size_t length = 0;
    if (!text)
        return 0;
    while (length < EIF_NAME_BYTES && text[length])
        ++length;
    return length > 0 && length < EIF_NAME_BYTES;
}

/* Copy one mod's list into the table: all of it, or none of it with the reason. */
static inline int est_register(EstTable* table, const EifRegistration* request, char* reason, size_t bytes)
{
    EstSlot added[EST_CARRIED_CAP];
    size_t id_length;
    if (table->closed)
        return est_refuse(reason, bytes, "too late: the slots were already numbered when the first player body appeared%s%s", "", "");
    if (request->header_version != EIF_HEADER_VERSION)
        return est_refuse(reason, bytes, "this mod was built with a newer eif.h; it needs a newer EIF%s%s", "", "");
    if (!request->mod_id || !(id_length = strlen(request->mod_id)) || id_length >= EST_ID_BYTES)
        return est_refuse(reason, bytes, "the mod ID is missing or longer than 63 characters%s%s", "", "");
    for (uint32_t i = 0; i < table->count; ++i)
        if (!strcmp(table->slots[i].mod_id, request->mod_id))
            return est_refuse(reason, bytes, "mod %s already handed over its slots%s", request->mod_id, "");
    if (!request->slots || !request->count)
        return est_refuse(reason, bytes, "mod %s: the slot list is empty%s", request->mod_id, "");
    if (request->slot_size < sizeof(EifSlot) || request->slot_size > 4096u || request->slot_size % 8u)
        return est_refuse(reason, bytes, "mod %s: its slot layout does not match eif.h%s", request->mod_id, "");
    if (request->count > EST_CARRIED_CAP - table->carried)
        return est_refuse(reason, bytes, "mod %s: more than " EIF_CARRIED_SLOT_LIMIT_TEXT " slots in total; remove slots or another slot mod%s",
                          request->mod_id, "");
    for (uint32_t i = 0; i < request->count; ++i) {
        const unsigned char* raw = (const unsigned char*)request->slots + (size_t)i * request->slot_size;
        EstSlot* out = &added[i];
        EifSlot slot;
        uint32_t listed = 0;
        memcpy(&slot, raw, sizeof slot);
        /* Bytes past what this EIF knows are settings from a newer eif.h. Zero means "left out". */
        for (uint32_t at = sizeof slot; at < request->slot_size; ++at)
            if (raw[at])
                return est_refuse(reason, bytes, "mod %s: a slot uses a newer setting; it needs a newer EIF%s",
                                  request->mod_id, "");
        if (!est_text_ok(slot.name))
            return est_refuse(reason, bytes, "mod %s: a slot needs .name, 1 to 31 characters%s", request->mod_id, "");
        if (!est_text_ok(slot.label))
            return est_refuse(reason, bytes, "mod %s, slot %s: needs .label, 1 to 31 characters", request->mod_id, slot.name);
        memset(out, 0, sizeof *out);
        strcpy_s(out->mod_id, sizeof out->mod_id, request->mod_id);
        strcpy_s(out->name, sizeof out->name, slot.name);
        strcpy_s(out->label, sizeof out->label, slot.label);
        out->declared = i;
        out->carried = 1;
        for (uint32_t j = 0; j < i; ++j)
            if (!strcmp(added[j].name, out->name))
                return est_refuse(reason, bytes, "mod %s: two slots are named %s; give each its own name",
                                  request->mod_id, out->name);
        for (uint32_t j = 0; j < EIF_ACCEPTS; ++j) {
            const uint64_t weapon = slot.accepts[j];
            if (!weapon)
                continue;
            if (weapon == EST_C4_BACKPACK)
                return est_refuse(reason, bytes, "mod %s, slot %s: that is the C4 backpack; list EIF_WEAPON_C4 instead",
                                  request->mod_id, out->name);
            for (uint32_t k = 0; k < listed; ++k)
                if (out->accepts[k] == weapon)
                    return est_refuse(reason, bytes, "mod %s, slot %s: .accepts lists a weapon twice",
                                      request->mod_id, out->name);
            out->accepts[listed++] = weapon;
        }
        if (!listed)
            return est_refuse(reason, bytes, "mod %s, slot %s: .accepts is empty, list at least one weapon",
                              request->mod_id, out->name);
    }
    memcpy(&table->slots[table->count], added, request->count * sizeof added[0]);
    table->count += request->count;
    table->carried += request->count;
    return 1;
}

static inline int est_before(const EstSlot* a, const EstSlot* b)
{
    const int mod = strcmp(a->mod_id, b->mod_id);
    return mod < 0 || (!mod && strcmp(a->name, b->name) < 0);
}

/* Sort and number. own_id/own_name add one numbered slot that carries nothing (Samples); pass NULL for none. */
static inline void est_close(EstTable* table, const char* own_id, const char* own_name)
{
    if (table->closed)
        return;
    if (own_id && own_name && table->count < EST_CARRIED_CAP + 1u) {
        EstSlot* own = &table->slots[table->count++];
        memset(own, 0, sizeof *own);
        strcpy_s(own->mod_id, sizeof own->mod_id, own_id);
        strcpy_s(own->name, sizeof own->name, own_name);
        strcpy_s(own->label, sizeof own->label, own_name);
    }
    for (uint32_t i = 1; i < table->count; ++i)
        for (uint32_t j = i; j && est_before(&table->slots[j], &table->slots[j - 1]); --j) {
            const EstSlot swap = table->slots[j];
            table->slots[j] = table->slots[j - 1];
            table->slots[j - 1] = swap;
        }
    for (uint32_t i = 0; i < table->count; ++i)
        table->slots[i].number = EST_FIRST_NUMBER + i;
    table->closed = 1;
}

static inline const EstSlot* est_position(const EstTable* table, uint32_t position)
{
    for (uint32_t i = 0; i < table->count; ++i)
        if (table->slots[i].carried && !position--)
            return &table->slots[i];
    return NULL;
}

/* The number of one mod's slot, by name or (name==NULL) by its place in the mod's list. 0 if there is none. */
static inline uint32_t est_number(const EstTable* table, const char* mod_id, const char* name, uint32_t declared)
{
    if (!table->closed || !mod_id)
        return 0;
    for (uint32_t i = 0; i < table->count; ++i) {
        const EstSlot* slot = &table->slots[i];
        if (!strcmp(slot->mod_id, mod_id) && (name ? !strcmp(slot->name, name) : slot->declared == declared))
            return slot->number;
    }
    return 0;
}

/* 2: the slot lists this weapon. 1: it lists a weapon of the same utility family, so mod-made copies of a Silo or C4
 * still fit. 0: no. */
static inline unsigned est_match(const EstSlot* slot, uint64_t weapon)
{
    unsigned char identity[8];
    unsigned family, match = 0;
    memcpy(identity, &weapon, sizeof identity);
    family = (unsigned)uss_utility_family(identity);
    for (uint32_t i = 0; i < EIF_ACCEPTS && slot->accepts[i]; ++i) {
        if (slot->accepts[i] == weapon)
            return 2;
        if (family && family != (unsigned)USS_UTILITY_FAMILY_AMBIGUOUS &&
            family == (unsigned)uss_known_base_family(slot->accepts[i]))
            match = 1;
    }
    return match;
}

/* The positions that may hold this weapon, as bits; all from one mod. A listed weapon beats a family match. When two
 * mods match equally well nobody gets it (*tie set), so the order of mods never decides. */
static inline uint32_t est_positions(const EstTable* table, uint64_t weapon, unsigned* tie)
{
    const EstSlot* winner = NULL;
    uint32_t mask = 0, position = 0;
    unsigned best = 0, contested = 0;
    if (tie)
        *tie = 0;
    if (!table->closed || !weapon || weapon == EST_C4_BACKPACK)
        return 0;
    for (uint32_t i = 0; i < table->count; ++i) {
        const EstSlot* slot = &table->slots[i];
        unsigned match;
        if (!slot->carried)
            continue;
        match = est_match(slot, weapon);
        if (match > best) {
            best = match;
            winner = slot;
            mask = 1u << position;
            contested = 0;
        } else if (match && match == best) {
            if (strcmp(winner->mod_id, slot->mod_id))
                contested = 1;
            else
                mask |= 1u << position;
        }
        ++position;
    }
    if (contested) {
        if (tie)
            *tie = 1;
        return 0;
    }
    return mask;
}
#endif
