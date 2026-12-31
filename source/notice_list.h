/* The one list every EIF problem goes to (EIF-NOTICE-SCREEN-080, step 1).
 *
 * Plain data and text: no game, no HellForge, no allocation. The caller serialises access.
 * Specification: "One notice screen" in the EIF API plan. Wording marked DRAFT has not been approved. */
#ifndef EIF_NOTICE_LIST_H
#define EIF_NOTICE_LIST_H
#include <stdio.h>
#include <string.h>

enum { NL_REPORTS = 48, NL_NAME = 64, NL_TEXT = 200, NL_WEAPONS = 3, NL_PER_MOD = 4, NL_LINE = 640 };

/* In screen order: the first three turn EIF off, the last is a choice. */
typedef enum NlType {
    NL_CODE_CHANGED, NL_UNSUPPORTED_GAME, NL_START_FAILED,                     /* EIF is off */
    NL_ADDED_SLOTS_STOPPED,
    NL_NEEDS_NEWER_EIF, NL_SLOT_FILE_MISTAKE, NL_TOO_MANY_SLOTS,               /* some mods aren't working */
    NL_FEATURE_FAILED, NL_MOD_REPORT,
    NL_WEAPON_CONFLICT,                                                        /* you need to choose */
    NL_TYPES
} NlType;
enum { NL_HEAD_OFF, NL_HEAD_NOT_WORKING, NL_HEAD_CHOOSE, NL_HEADS };

typedef struct NlReport {
    NlType type;
    char mod[NL_NAME], other[NL_NAME];   /* who it involves; other = the second mod of a conflict */
    char key[NL_NAME];                   /* what makes it the same problem, besides type and mods */
    char what[NL_TEXT];                  /* what happened, or the feature or group concerned */
    char works[NL_TEXT], todo[NL_TEXT];  /* a mod's own report only */
    char affects[NL_TEXT];               /* mods that rely on a failed feature, "" = unknown */
    char weapons[NL_WEAPONS][NL_NAME];
    unsigned more;                       /* weapons past the ones kept */
    unsigned seen, host_only;
} NlReport;

typedef struct NlList {
    NlReport reports[NL_REPORTS];
    unsigned count, refused;
} NlList;

static unsigned nl_head(NlType type)
{
    return type <= NL_ADDED_SLOTS_STOPPED ? NL_HEAD_OFF : type == NL_WEAPON_CONFLICT ? NL_HEAD_CHOOSE : NL_HEAD_NOT_WORKING;
}

/* Copies text from a mod or a file: bounded, cut between UTF-8 characters, control characters as spaces. */
static void nl_copy(char* out, size_t size, const char* in)
{
    size_t n = 0;
    if (in)
        while (in[n] && n + 1 < size) ++n;
    if (in && in[n])                                       /* cut: do not leave half a character */
        while (n && ((unsigned char)in[n] & 0xc0) == 0x80) --n;
    for (size_t i = 0; i < n; ++i) out[i] = (unsigned char)in[i] < 32 ? ' ' : in[i];
    out[n] = 0;
}

/* The entry for this problem, made if new. NULL = the list or this mod's share is full (the caller logs it).
 * A repeat updates the text and stays seen. */
static NlReport* nl_add(NlList* list, NlType type, const char* who, const char* other, const char* key)
{
    NlReport want = {0};
    unsigned of_mod = 0;
    want.type = type;
    nl_copy(want.mod, sizeof want.mod, who);
    nl_copy(want.other, sizeof want.other, other);
    nl_copy(want.key, sizeof want.key, key);
    if (want.other[0] && strcmp(want.mod, want.other) > 0) {       /* a pair is the same pair either way round */
        char swap[NL_NAME];
        memcpy(swap, want.mod, sizeof swap);
        memcpy(want.mod, want.other, sizeof swap);
        memcpy(want.other, swap, sizeof swap);
    }
    for (unsigned i = 0; i < list->count; ++i) {
        NlReport* r = &list->reports[i];
        if (r->type == type && !strcmp(r->mod, want.mod) && !strcmp(r->other, want.other) && !strcmp(r->key, want.key))
            return r;
        if (type == NL_MOD_REPORT && r->type == type && !strcmp(r->mod, want.mod)) ++of_mod;
    }
    if (list->count == NL_REPORTS || of_mod >= NL_PER_MOD) { ++list->refused; return NULL; }
    list->reports[list->count] = want;
    return &list->reports[list->count++];
}

#ifdef EIF_NOTICE_LEGACY_FIXTURE
/* One weapon of a conflict: the first few are named, the rest counted. */
static void nl_weapon(NlReport* report, const char* weapon)
{
    char name[NL_NAME];
    nl_copy(name, sizeof name, weapon);
    for (unsigned i = 0; i < NL_WEAPONS; ++i) {
        if (!report->weapons[i][0]) { memcpy(report->weapons[i], name, sizeof name); return; }
        if (!strcmp(report->weapons[i], name)) return;
    }
    ++report->more;
}

#endif

/* Entries the screen would show now: with EIF off, only those; a joined player sees no host-only choices. */
static unsigned nl_visible(const NlList* list, int joined, const NlReport** out)
{
    for (unsigned i = 0; i < list->count; ++i)
        if (list->reports[i].type == NL_ADDED_SLOTS_STOPPED) {
            out[0] = &list->reports[i];
            return 1;
        }
    unsigned n = 0;
    int off = 0;
    for (unsigned i = 0; i < list->count; ++i) off |= nl_head(list->reports[i].type) == NL_HEAD_OFF;
    for (unsigned head = 0; head < NL_HEADS; ++head)
        for (unsigned i = 0; i < list->count; ++i) {
            const NlReport* r = &list->reports[i];
            if (nl_head(r->type) != head || (off && head != NL_HEAD_OFF) || (joined && r->host_only)) continue;
            out[n++] = r;
        }
    return n;
}

static void nl_mark_seen(NlList* list, const unsigned char* shown)
{
    for (unsigned i = 0; i < list->count; ++i)
        if (shown[i]) list->reports[i].seen = 1;
}

/* "a, b and c and 4 more" for a conflict's weapons. */
static void nl_weapons_text(const NlReport* r, char* out, size_t size)
{
    size_t at = 0;
    unsigned named = 0;
    out[0] = 0;
    while (named < NL_WEAPONS && r->weapons[named][0]) ++named;
    for (unsigned i = 0; i < named && at < size; ++i) {
        const char* joiner = !i ? "" : i + 1 == named && !r->more ? " and " : ", ";
        const int wrote = snprintf(out + at, size - at, "%s%s", joiner, r->weapons[i]);
        if (wrote < 0) return;
        at += (size_t)wrote;
    }
    if (r->more && at < size) snprintf(out + at, size - at, " and %u more", r->more);
}

/* The paragraph for one entry. has_menu = a mod menu provider is installed. */
static void nl_line(const NlReport* r, int has_menu, char* out, size_t size)
{
    char weapons[4 * NL_NAME];
    switch (r->type) {
    case NL_CODE_CHANGED:
        snprintf(out, size, "Another mod changed game code that EIF needs, so EIF's extra slots won't work.%s%s%s "
                 "Try turning off mods you added or updated recently.",
                 r->mod[0] ? " This may be caused by " : "", r->mod, r->mod[0] ? "." : "");
        break;
    case NL_UNSUPPORTED_GAME:                                       /* DRAFT */
        snprintf(out, size, "This version of the game isn't supported yet, so EIF's extra slots won't work. "
                 "Check for an EIF update.");
        break;
    case NL_START_FAILED:                                           /* DRAFT */
        snprintf(out, size, "EIF couldn't start, so EIF's extra slots won't work.");
        break;
    case NL_ADDED_SLOTS_STOPPED:
        snprintf(out, size, "EIF's added slots have stopped working.");
        break;
    case NL_NEEDS_NEWER_EIF:
        snprintf(out, size, "%s needs a newer version of EIF. Update EIF to use it.", r->mod);
        break;
    case NL_SLOT_FILE_MISTAKE:                                      /* DRAFT */
        snprintf(out, size, "%s has a mistake in its slot file, so its slots aren't used. Update or reinstall it.",
                 r->mod);
        break;
    case NL_TOO_MANY_SLOTS:                                         /* DRAFT */
        snprintf(out, size, "%s asks for more slots than are free, so its slots aren't used. Turn off a mod that "
                 "adds slots.", r->mod);
        break;
    case NL_FEATURE_FAILED:
        snprintf(out, size, "Part of EIF isn't working: %s. Everything else still works.", r->what);
        break;
    case NL_MOD_REPORT:                                             /* DRAFT frame around the mod's own words */
        snprintf(out, size, "%s: %s%s%s%s%s", r->mod, r->what, r->works[0] ? " " : "", r->works,
                 r->todo[0] ? " " : "", r->todo);
        break;
    default:
        nl_weapons_text(r, weapons, sizeof weapons);
        snprintf(out, size, "%s and %s both use %s. Neither will handle them until you choose one in Options > "
                 "Mods > EIF.", r->mod, r->other, weapons[0] ? weapons : r->what);
        if (!has_menu)
            snprintf(out, size, "%s and %s both use %s. Turn off one of the mods, or install a supported mod menu.",
                     r->mod, r->other, weapons[0] ? weapons : r->what);
        break;
    }
}
#endif
