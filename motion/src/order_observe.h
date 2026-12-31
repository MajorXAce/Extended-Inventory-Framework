/* Decisions for the passive ordering observation (CLEANUP-010, private). Pure: no game read, no call, no write.
 * One finite window opens when the bound Samples throw starts and closes on the first of: a terminal event (refusal,
 * no drop, expiry), a fixed time limit, or the record caps. While open, the mod notes (never acts on) entries to:
 *   - A93E90, the weapon-switch request processor (primary-return request): up to OO_MAX_REQUESTS
 *   - A99180, the alternate release body:                                       up to OO_MAX_RELEASES
 * Every call is forwarded unchanged. The return address of a note is classified against the known call sites only;
 * when the loader's detour does not preserve the caller it reads as OUTSIDE_GAME or OTHER and says nothing about the route. */
#ifndef ORDER_OBSERVE_H
#define ORDER_OBSERVE_H
#include <stddef.h>
#include <stdint.h>

#define OO_MAX_MS 10000
#define OO_MAX_REQUESTS 6
#define OO_MAX_RELEASES 4

enum { OO_RET_UNAVAILABLE = 0, OO_RET_OUTSIDE_GAME, OO_RET_OTHER, OO_RET_REQ_TIMER_UPDATE, OO_RET_REQ_RELEASE_BODY, OO_RET_REL_ADMISSION, OO_RET_REL_OTHER_CALLER };
enum { OO_CLOSED = 0, OO_OPEN = 1 };
enum { OO_WHY_NONE = 0, OO_WHY_TERMINAL, OO_WHY_TIME, OO_WHY_CAPS };
enum { OO_PH_NONE = 0, OO_PH_IN_THROW, OO_PH_IN_DROP, OO_PH_AFTER_THROW_BEFORE_RESULT, OO_PH_AFTER_RESULT };

typedef struct {
    int open, why;
    int64_t t0_ms;
    uint32_t player, item;
    unsigned requests, releases, dropped;
    int result_seen; int64_t result_ms;
    int throw_returned; int64_t throw_return_ms;
} OoWindow;

static inline void oo_open(OoWindow *w, int64_t now_ms, uint32_t player, uint32_t item)
{
    OoWindow z = {0};
    *w = z;
    w->open = OO_OPEN; w->t0_ms = now_ms; w->player = player; w->item = item;
}

static inline int oo_close(OoWindow *w, int why)
{
    if (!w->open) return 0;
    w->open = OO_CLOSED; w->why = why;
    return 1;
}

/* False when the window is closed or past its limit (and closes it for the time reason). */
static inline int oo_live(OoWindow *w, int64_t now_ms)
{
    if (!w->open) return 0;
    if (now_ms < w->t0_ms || now_ms - w->t0_ms > OO_MAX_MS) { oo_close(w, OO_WHY_TIME); return 0; }
    return 1;
}

/* Whether this entry is recorded. Past a cap the entry is only counted (dropped), and the window closes once both caps are full. */
static inline int oo_take_request(OoWindow *w, int64_t now_ms)
{
    if (!oo_live(w, now_ms)) return 0;
    if (w->requests >= OO_MAX_REQUESTS) { ++w->dropped; return 0; }
    ++w->requests;
    if (w->requests >= OO_MAX_REQUESTS && w->releases >= OO_MAX_RELEASES) oo_close(w, OO_WHY_CAPS);
    return 1;
}
static inline int oo_take_release(OoWindow *w, int64_t now_ms)
{
    if (!oo_live(w, now_ms)) return 0;
    if (w->releases >= OO_MAX_RELEASES) { ++w->dropped; return 0; }
    ++w->releases;
    if (w->requests >= OO_MAX_REQUESTS && w->releases >= OO_MAX_RELEASES) oo_close(w, OO_WHY_CAPS);
    return 1;
}

static inline void oo_note_result(OoWindow *w, int64_t now_ms) { if (w->open && !w->result_seen) { w->result_seen = 1; w->result_ms = now_ms; } }
static inline void oo_note_throw_return(OoWindow *w, int64_t now_ms) { if (w->open && !w->throw_returned) { w->throw_returned = 1; w->throw_return_ms = now_ms; } }

/* Where an entry falls relative to the bound transaction, from flags the caller reads on the entering thread. */
static inline int oo_phase(const OoWindow *w, int inside_throw, int inside_drop)
{
    if (inside_drop) return OO_PH_IN_DROP;
    if (inside_throw) return OO_PH_IN_THROW;
    if (w->result_seen) return OO_PH_AFTER_RESULT;
    return OO_PH_AFTER_THROW_BEFORE_RESULT;
}

/* Return-address classes. Offsets are the call-site address plus five (CLEANUP-009 pins). */
static inline int oo_classify_request_return(uint64_t ret, uintptr_t game, size_t size)
{
    uint64_t rva;
    if (!ret) return OO_RET_UNAVAILABLE;
    if (ret < game || ret - game >= size) return OO_RET_OUTSIDE_GAME;
    rva = ret - game;
    if (rva == 0xA980CEu) return OO_RET_REQ_TIMER_UPDATE;
    if (rva == 0xA994EAu) return OO_RET_REQ_RELEASE_BODY;
    return OO_RET_OTHER;
}
static inline int oo_classify_release_return(uint64_t ret, uintptr_t game, size_t size)
{
    uint64_t rva;
    if (!ret) return OO_RET_UNAVAILABLE;
    if (ret < game || ret - game >= size) return OO_RET_OUTSIDE_GAME;
    rva = ret - game;
    if (rva == 0xA99048u) return OO_RET_REL_ADMISSION;
    if (rva == 0x829D70u || rva == 0x829E58u) return OO_RET_REL_OTHER_CALLER;
    return OO_RET_OTHER;
}

static inline const char *oo_ret_name(int c)
{
    switch (c) {
    case OO_RET_OUTSIDE_GAME: return "outside_game";
    case OO_RET_OTHER: return "other_game_caller";
    case OO_RET_REQ_TIMER_UPDATE: return "A980CE_timer_update";
    case OO_RET_REQ_RELEASE_BODY: return "A994EA_release_body";
    case OO_RET_REL_ADMISSION: return "A99048_admission";
    case OO_RET_REL_OTHER_CALLER: return "829D70_or_829E58";
    default: return "unavailable";
    }
}
static inline const char *oo_phase_name(int p)
{
    switch (p) {
    case OO_PH_IN_THROW: return "inside_stock_throw";
    case OO_PH_IN_DROP: return "inside_stock_drop";
    case OO_PH_AFTER_THROW_BEFORE_RESULT: return "after_throw_before_result";
    case OO_PH_AFTER_RESULT: return "after_result";
    default: return "none";
    }
}
static inline const char *oo_why_name(int w)
{
    switch (w) {
    case OO_WHY_TERMINAL: return "terminal";
    case OO_WHY_TIME: return "time_limit";
    case OO_WHY_CAPS: return "caps";
    default: return "none";
    }
}
#endif
