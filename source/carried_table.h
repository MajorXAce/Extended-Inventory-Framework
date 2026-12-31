/* What each character carries in EIF's extra slots, keyed by (character, slot). EIF-SLOT-TABLE-026, step 1.
 *
 * Pure data: no game reads and no effects. In step 1 nothing takes an answer from it; it is filled beside today's
 * records and compared with them. An entry says what was stored, not that it is still true: whether the item still
 * exists on that character is asked of the game each time (carried_shadow.inc). Owner thread only.
 *
 * No player index and no player limit. A full table stores nothing new and leaves that item to today's records. */
#ifndef EIF_CARRIED_TABLE_H
#define EIF_CARRIED_TABLE_H
#include <stdint.h>
#include <string.h>

#include "slot_capacity.h"

/* Budget for eight rows of 17 cells. Character identity remains the key. */
enum { CT_CAPACITY = 8u * (EIF_CARRIED_SLOT_LIMIT + 1u) };

typedef struct CtEntry {
    uint32_t character, slot;       /* character 0 = free */
    uint32_t item, generation;      /* the item's entity id and lifetime */
    uint64_t registry;              /* the game's entity registry the generation was read from */
    uint64_t resource;              /* input of the existing member reader */
    uint64_t registration, serial;
#ifdef EIF_SLOT_TABLE_A_LOCAL
    uint64_t incarnation, generations;
    uint32_t owner_generation, lifetime_index;
#endif
} CtEntry;

typedef struct CtTable {
    uint64_t session;
    CtEntry entries[CT_CAPACITY];
} CtTable;

/* Entries from another mission or session mean nothing: drop them all. */
static inline void ct_session(CtTable* table, uint64_t session)
{
    if (table->session == session) return;
    memset(table, 0, sizeof *table);
    table->session = session;
}

static inline CtEntry* ct_find(CtTable* table, uint32_t character, uint32_t slot)
{
    for (unsigned i = 0; i < CT_CAPACITY; ++i)
        if (character && table->entries[i].character == character && table->entries[i].slot == slot)
            return &table->entries[i];
    return NULL;
}

/* One item per (character, slot), and one place per item. Returns 0 if there is no room. */
static inline int ct_store(CtTable* table, const CtEntry* entry)
{
    CtEntry* at = ct_find(table, entry->character, entry->slot);
    if (!entry->character || !entry->item) return 0;
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        CtEntry* other = &table->entries[i];
        if (other->character && other != at && other->item == entry->item) {
            memset(other, 0, sizeof *other);
        }
        if (!at && !other->character) at = other;
    }
    if (!at) return 0;
    *at = *entry;
    return 1;
}

static inline int ct_tracks(const CtTable* table, uint32_t id)
{
    for (unsigned i = 0; i < CT_CAPACITY; ++i)
        if (table->entries[i].character &&
            (table->entries[i].character == id || table->entries[i].item == id)) return 1;
    return 0;
}

/* A destroyed item or character: its id can be issued again. Returns how many entries were cleared. */
static inline unsigned ct_forget(CtTable* table, uint32_t id)
{
    unsigned cleared = 0;
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        CtEntry* entry = &table->entries[i];
#ifdef EIF_SLOT_TABLE_A_LOCAL
        if (entry->incarnation) continue; /* owner tick retires the exact local lifetime */
#endif
        if (entry->character && (entry->character == id || entry->item == id)) {
            memset(entry, 0, sizeof *entry);
            ++cleared;
        }
    }
    return cleared;
}

/* One lookup, today's records against the table. MISSING and DIFFERENT block the switch; every REFUSED_HAS_ITEM
 * needs an explanation. */
typedef enum CtKind {
    CT_AGREE = 0, CT_AGREE_NONE, CT_REFUSED_HAS_ITEM, CT_MISSING, CT_DIFFERENT, CT_KINDS
} CtKind;

/* answered: the records named an item. table_item: the item the table counts for this key, 0 if none. */
static inline CtKind ct_classify(int answered, uint32_t record_item, uint32_t table_item)
{
    if (!answered) return table_item ? CT_REFUSED_HAS_ITEM : CT_AGREE_NONE;
    if (!table_item) return CT_MISSING;
    return table_item == record_item ? CT_AGREE : CT_DIFFERENT;
}
#endif
