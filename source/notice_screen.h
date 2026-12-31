/* Private stock-loader notice lifecycle. Native menus own replacement. */
#ifndef EIF_NOTICE_SCREEN_H
#define EIF_NOTICE_SCREEN_H
#include <stdint.h>
#include "notice_list.h"

enum { NS_SETTLE_MS = 3000, NS_RETRY_MS = 5000, NS_ATTEMPTS = 4 };
typedef enum NsPlace { NS_UNKNOWN, NS_SHIP, NS_AWAY } NsPlace;
typedef enum NsPhase { NS_IDLE, NS_WAITING, NS_RETIRED } NsPhase;
typedef struct NsInput {
    uint64_t now;
    NsPlace place;
    int joined, has_menu, menus_known, menu_empty, compatible_top;
} NsInput;
typedef struct NsHost {
    void* context;
    int (*open)(void*, const NlReport**, unsigned, int, const NlList*);
    void (*close)(void*, int);
    void (*log)(void*, const char*);
} NsHost;
typedef struct NsScreen {
    NsPhase phase;
    int id;
    unsigned attempts, clicked, closed, close_sent, terminal_requested;
    uint64_t ship_since, retry_at;
    unsigned char shown[NL_REPORTS];
} NsScreen;

static void ns_clicked(NsScreen* s, int id)
{ if (s->phase == NS_WAITING && id == s->id) s->clicked = 1; }
static void ns_closed(NsScreen* s, int id)
{ if (s->phase == NS_WAITING && id == s->id) s->closed = 1; }

/* Private game-thread intake. The producer must already have proved terminal loss
 * and logged the reason. Call under the same list lock as the presenter. */
static inline int ns_report_terminal(NsScreen* s, NlList* list)
{
    for (unsigned i = 0; i < list->count; ++i)
        if (list->reports[i].type == NL_ADDED_SLOTS_STOPPED) return 0;
    unsigned index = list->count;
    if (index == NL_REPORTS) --index;
    else ++list->count;
    list->reports[index] = (NlReport){.type = NL_ADDED_SLOTS_STOPPED};
    s->shown[index] = 0;
    return 1;
}

static void ns_tick(NsScreen* s, NlList* list, const NsInput* in, const NsHost* host)
{
    if (in->place != NS_SHIP) s->ship_since = 0;
    else if (!s->ship_since) s->ship_since = in->now;
    if (s->phase == NS_RETIRED) {
        if (s->terminal_requested || in->place != NS_SHIP) return;
        unsigned terminal = 0;
        for (unsigned i = 0; i < list->count; ++i)
            terminal |= list->reports[i].type == NL_ADDED_SLOTS_STOPPED && !list->reports[i].seen;
        if (!terminal) return;
        s->phase = NS_IDLE;
        s->attempts = s->clicked = s->closed = s->close_sent = 0;
        s->retry_at = 0;
        memset(s->shown, 0, sizeof s->shown);
    }
    if (s->phase == NS_WAITING) {
        if (s->closed) {
            if (s->close_sent) nl_mark_seen(list, s->shown);
            s->phase = NS_RETIRED;
            s->id = 0;
            host->log(host->context, "native close callback; request retired");
        } else if (s->clicked) {
            s->clicked = 0;
            if (!s->close_sent && in->place == NS_SHIP && in->compatible_top) {
                s->close_sent = 1;
                host->close(host->context, s->id);
            }
        }
        return;
    }
    if (in->place != NS_SHIP) return;
    if (in->now - s->ship_since < NS_SETTLE_MS || in->now < s->retry_at ||
        !in->menus_known || !in->menu_empty) return;
    if (s->attempts == NS_ATTEMPTS) {
        s->phase = NS_RETIRED;
        host->log(host->context, "open refused; reports remain in the log");
        return;
    }
    const NlReport* visible[NL_REPORTS];
    unsigned count = nl_visible(list, in->joined, visible);
    unsigned fresh = 0;
    for (unsigned i = 0; i < count; ++i) fresh += !visible[i]->seen;
    if (!fresh) return;
    ++s->attempts;
    s->id = host->open(host->context, visible, count, in->has_menu, list);
    if (!s->id) { s->retry_at = in->now + NS_RETRY_MS; return; }
    for (unsigned i = 0; i < count; ++i) {
        s->shown[visible[i] - list->reports] = 1;
        if (visible[i]->type == NL_ADDED_SLOTS_STOPPED) s->terminal_requested = 1;
    }
    s->phase = NS_WAITING;
}
#endif
