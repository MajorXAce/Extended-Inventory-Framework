#ifndef USS_COMBINED_DECLARATION_PRIVATE_H
#define USS_COMBINED_DECLARATION_PRIVATE_H

#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"

#define USS_COMBINED_ID "majorxace.utility-support-slot"
#define USS_DECLARATION_VERSION 1u
#define USS_DECLARATION_ORIGIN_EXPORT "uss_private_combined_origin_v1"
#define USS_DECLARATION_COPY_EXPORT "uss_private_combined_copy_v1"
#define USS_SAMPLES_HELD UINT64_C(0xC142182EEBA6FC08)

typedef struct UssInitOrigin {
    HMODULE image;
    HfMod* mod;
    const HfApi* api;
    GUID boot;
} UssInitOrigin;

typedef struct UssCarriedRow {
    char name[32];
    char label[32];
    uint64_t accepts[16];
} UssCarriedRow;

enum { USS_TEMPORARY_SAMPLES = 1 };
typedef struct UssTemporaryRow {
    uint32_t kind;
    char name[32];
    char label[32];
    uint64_t held_resource;
} UssTemporaryRow;

typedef struct UssDeclaration {
    uint32_t size;
    uint32_t version;
    UssInitOrigin origin;
    char mod_id[sizeof USS_COMBINED_ID];
    UssCarriedRow carried[2];
    UssTemporaryRow temporary;
    uint32_t samples_ready; /* No affirmative producer in this checkpoint. */
} UssDeclaration;

typedef int (*UssReadOrigin)(HMODULE image, const HfApi* api, UssInitOrigin* out);
typedef int (*UssCopyDeclaration)(const UssInitOrigin* origin, uint32_t size, UssDeclaration* out);

static inline int uss_origin_equal(const UssInitOrigin* a, const UssInitOrigin* b)
{
    return a->image == b->image && a->mod == b->mod && a->api == b->api &&
           memcmp(&a->boot, &b->boot, sizeof a->boot) == 0;
}

/* Reference delivery control for Core. No selector numbering or effects. */
typedef struct UssCollection {
    unsigned submitted;
    unsigned samples_conflict;
    UssDeclaration first;
} UssCollection;

static inline int uss_collect_declaration(UssCollection* state, const UssInitOrigin* expected,
                                          const UssDeclaration* row)
{
    if (row->size != sizeof *row || row->version != USS_DECLARATION_VERSION ||
        !uss_origin_equal(expected, &row->origin) ||
        memcmp(row->mod_id, USS_COMBINED_ID, sizeof row->mod_id) != 0)
        return 0;
    if (!state->submitted) {
        state->first = *row;
        state->submitted = 1;
        return 1;
    }
    if (memcmp(state->first.carried, row->carried, sizeof row->carried) != 0)
        return 0;
    const UssTemporaryRow* first = &state->first.temporary;
    const UssTemporaryRow* next = &row->temporary;
    if (first->kind != next->kind || first->held_resource != next->held_resource ||
        memcmp(first->name, next->name, sizeof first->name) ||
        memcmp(first->label, next->label, sizeof first->label))
        state->samples_conflict = 1;
    return 1;
}

static inline int uss_has_samples_declaration(const UssCollection* state)
{
    static const char name[32] = "samples";
    static const char label[32] = "Samples";
    const UssTemporaryRow* row = &state->first.temporary;
    return state->submitted && !state->samples_conflict && row->kind == USS_TEMPORARY_SAMPLES &&
           row->held_resource == USS_SAMPLES_HELD &&
           memcmp(row->name, name, sizeof name) == 0 &&
           memcmp(row->label, label, sizeof label) == 0;
}
#endif
