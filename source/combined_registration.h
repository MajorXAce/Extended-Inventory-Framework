#ifndef EIF_COMBINED_REGISTRATION_H
#define EIF_COMBINED_REGISTRATION_H

#include "slot_table.h"
#include "split_owner.h"
#include "requester_private.h"

typedef struct EifCombinedRegistration {
    UssDeclaration declaration;
    UssInitOrigin provider;
    unsigned committed;
} EifCombinedRegistration;

/* The caller holds the existing slot-table lock and has independently
 * established the admitted Utility Belt image and elected provider. */
static inline int eif_combined_commit(EstTable* table, EifCombinedRegistration* registration,
                                      const UssInitOrigin* elected, const UssDeclaration* declaration)
{
    UssCollection collected = {0};
    if (!table || !registration || !elected || !elected->mod || !elected->image ||
        !elected->api || !declaration || !declaration->origin.mod || !declaration->origin.image ||
        declaration->origin.api != elected->api ||
        !uss_collect_declaration(&collected, &declaration->origin, declaration))
        return 0;
    if (registration->committed)
        return uss_origin_equal(&registration->provider, elected) &&
               uss_origin_equal(&registration->declaration.origin, &declaration->origin) &&
               !memcmp(registration->declaration.carried, declaration->carried,
                       sizeof declaration->carried);

    EifSlot rows[2] = {0};
    for (unsigned i = 0; i < 2; ++i) {
        rows[i].name = declaration->carried[i].name;
        rows[i].label = declaration->carried[i].label;
        /* The slot table canonicalizes gaps, so refuse noncanonical arrays
         * before commit instead of staging a definition we cannot verify. */
        unsigned listed = 0;
        for (unsigned j = 0; j < EIF_ACCEPTS; ++j) {
            if (!declaration->carried[i].accepts[j]) continue;
            if (j != listed++) return 0;
            rows[i].accepts[j] = declaration->carried[i].accepts[j];
        }
    }
    const EifRegistration request = {
        .size = sizeof request,
        .header_version = EIF_HEADER_VERSION,
        .mod_id = USS_COMBINED_ID,
        .slots = rows,
        .count = 2,
        .slot_size = sizeof rows[0]
    };
    if (!est_register(table, &request, NULL, 0))
        return 0;
    *registration = (EifCombinedRegistration){*declaration, *elected, 1};
    return 1;
}

static inline int eif_combined_has_rows(const EstTable* table,
                                        const EifCombinedRegistration* registration)
{
    if (!table || !table->closed || !registration || !registration->committed)
        return 0;
    unsigned verified = 0;
    for (unsigned i = 0; i < table->count; ++i) {
        const EstSlot* row = &table->slots[i];
        if (!row->carried || strcmp(row->mod_id, USS_COMBINED_ID)) continue;
        if (row->declared >= 2 || !row->number || (verified & (1u << row->declared))) return 0;
        const UssCarriedRow* expected = &registration->declaration.carried[row->declared];
        if (strcmp(row->name, expected->name) || strcmp(row->label, expected->label) ||
            memcmp(row->accepts, expected->accepts, sizeof row->accepts))
            return 0;
        verified |= 1u << row->declared;
    }
    return verified == 3u;
}

static inline int eif_combined_verify(const EstTable* table,
    const EifCombinedRegistration* registration, const UssInitOrigin* elected,
    PickupFrameContexts* frames, EifSplitOwner* owner, EifSplitTicket ticket,
    const UssInitOrigin* requester, HfMod* provider, HMODULE provider_image,
    const HfApi* runtime_api, DWORD owner_thread)
{
    if (!requester || !elected || !registration || !registration->committed ||
        provider != elected->mod || provider_image != elected->image ||
        !uss_origin_equal(&registration->provider, elected) ||
        !uss_origin_equal(&registration->declaration.origin, requester) ||
        owner_thread != GetCurrentThreadId() || !eif_split_current(frames, owner, ticket) ||
        !owner->ns.open || frames->claims->api != runtime_api ||
        frames->claims->framework_mod != provider ||
        frames->claims->generation != ticket.owner_generation ||
        !eif_combined_has_rows(table, registration))
        return 0;
    unsigned checked = 0;
    for (unsigned position = 0; position < table->carried; ++position) {
        const EstSlot* row = est_position(table, position);
        if (!row || strcmp(row->mod_id, USS_COMBINED_ID)) continue;
        /* The catalog is indexed by global carried position, while the
         * requester names Utility Belt slots by declared ordinal. */
        if (eif_split_selector(frames, owner, ticket, position + 1u) != row->number)
            return 0;
        ++checked;
    }
    if (checked != 2) return 0;
    return 1;
}
#endif


