/* Private origin-only experiment: create the stock Sample Container at the hand. Solo host.
 *
 * Normal input (no F10): each genuine stock aimed throw (A99540) of the exact held Samples hand is one action
 * and is admitted once; the throw then goes through these steps:
 *   1. before the stock code clears the hand: read the held item's pose and check the player has samples;
 *   2. stock A99540 reaches the aimed-clear boundary, retains the exact old hand and computes the collision-limited start position (6C5BC0);
 *   3. at the physics launch (6C65F0) for that item: keep the position and do not forward, so the held prop is not
 *      launched and records no thrower, arming or throw events;
 *   4. run the stock Drop Samples routine (11AB970) once, and at its own spawn call (11ABACD -> FDC140) replace only the
 *      new container's creation pose with the hand orientation and that position. Stock moves the sample counts.
 * A99540 and 6C65F0 are SDK entry hooks. The spawn step retargets that one call inside the drop routine, so the mod does
 * not join the shared chain on the global spawn function.
 * The loader keeps the address given for each hook's original and rewrites it when a later hook joins the chain: it must
 * be a variable that lives as long as the hook, and every forwarded call must read it.
 * One deferred motion attempt on the credited loose container. Anything not matching is forwarded unchanged. */
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../source/hellforge_mod.h"
#include "../../source/linked_motion_private.h"
#include "sample_site_provider.h"
#include "hand_origin_pins.h" /* generated from the pinned image by build.py */
#include <intrin.h>
#include "order_observe.h"

#ifndef STOCK_AT
#define STOCK_AT(rva) (g_game + (rva))
#endif
#define RVA_CLEAR_SITE 0xA99AEFu
#define RVA_CLEAR 0x9AB950u
#define RVA_RETIRE 0x9AB740u
#define RVA_CLEAR_NONE 0x3483C5Cu
#define RVA_THROW 0xA99540u
#define RVA_LAUNCH 0x6C65F0u
#define RVA_SPAWN 0xFDC140u
#define RVA_SPAWN_SITE 0x11ABACDu /* the drop routine's only spawn call */
#define RVA_DROP 0x11AB970u
#define RVA_DESCRIPTOR 0xFD9D40u
#define RVA_SAMPLE_SUM 0x9D48E0u
#define RVA_UNIT_API 0x3326308u
#define RVA_HAND_ROOT 0x3326738u /* A99A89 -> 9AB950 */
#define RVA_WITHDRAW_ROOT 0x3326420u /* 785D31 */
#define HELD_ITEM 0xC142182EEBA6FC08ull /* majorxace/uss/samples_held_item */
#define CONTAINER 0xA9936CBE561E8180ull
#define ACTION_POLL_SECONDS 0.25f /* how often a closed hand is noticed; reads one descriptor */
#define MAX_REACH 1.0f /* stock places the start at most 0.75 m from the held root */
#define LINES 80
#define RVA_REQUEST 0xA93E90u     /* weapon-switch request processor: the primary-return request (observed, never altered) */
#define RVA_ALT_RELEASE 0xA99180u /* second release body, called from the throw admission (observed, never altered) */

typedef uint64_t (*ThrowFn)(uint64_t player, uint64_t item, uint64_t b3, uint64_t b4);
typedef uint64_t (*LaunchFn)(uint64_t manager, uint64_t item, const float *position, const float *velocity, uint64_t a5);
typedef uint64_t (*SpawnFn)(void *manager, uint32_t entity, uint64_t resource, const uint8_t *info, uint64_t s5, uint64_t s6);
typedef void (*ClearFn)(uintptr_t manager, uint32_t player, uint32_t next, uint8_t attach, uint32_t publish);
typedef void (*RetireFn)(uintptr_t manager, uint32_t player, uint8_t publish);
typedef uint64_t (*DropFn)(const uint8_t *descriptor);
typedef const uint8_t *(*DescriptorFn)(uint32_t key);
typedef const float *(*UnitPoseFn)(uint32_t unit, int32_t node);

typedef struct {
    const uint8_t *descriptor;
    uint64_t resource;
    uint32_t unit;
    int described, resolved, posed, descriptor_bit;
    float pose[16];
} Sample;
static const HfApi *g_api;
static uintptr_t g_game;
static size_t g_game_size;
#ifdef MOTION_JOINED_SAMPLES_TRIAL
#include "joined_count_layout.h"
#endif
#include "sample_count_owner.h"

typedef struct {
    uint32_t hand;
    int hand_read, withdrawal_read, matches;
} WithdrawalObservation;

typedef struct {
    uint32_t player, item, container, repeats;
    int released, bad_position, spawned;
    enum { CLEAR_UNSEEN, CLEAR_PENDING, CLEAR_FINISHED } clear_state;
    uintptr_t clear_manager;
    uint32_t clear_none;
    float position[3], motion_linear[3];
    Sample held, actor;
    CountOwner owner;
    CountRow row;
    WithdrawalObservation entry, after_throw;
} Request;

/* ---- passive ordering observation (CLEANUP-010). Every call is forwarded unchanged; nothing here changes a result. ---- */
typedef uint64_t (*RequestFn)(uint64_t record, uint64_t selection, uint64_t flag, uint64_t r9);
typedef uint64_t (*AltReleaseFn)(uint64_t record, uint64_t b2, uint64_t b3, uint64_t b4);
static RequestFn g_request;
static AltReleaseFn g_alt_release;
static OoWindow g_oo;
static int g_oo_started, g_oo_ended, g_oo_hooks;
static const struct { uint32_t rva; const char *pattern; } OBS_PINS[2] = {
    {RVA_REQUEST, "4C 8B DC 55 57 48 8B EC 48 83 EC 78"},
    {RVA_ALT_RELEASE, "4C 8B DC 41 55 48 81 EC 80 00 00 00"},
};
static int64_t real_clock_ms(void)
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (int64_t)(c.QuadPart / (f.QuadPart / 1000));
}
static int64_t (*g_clock)(void) = real_clock_ms;

static HfMod *g_mod;
static volatile LONG g_active;
static float g_prop_time, g_action_poll;
static int g_prop_checks;
static uint32_t g_prop;
static Sample g_prop_identity;
static ThrowFn g_throw;
static LaunchFn g_launch;
static SpawnFn g_spawn; /* the call site's original target, published by the installer before its first write */
static const SampleSiteSpec g_site_spec = {RVA_SPAWN_SITE, RVA_SPAWN, RVA_SPAWN_SITE + 5, SITE_PINS, 1};
static SampleSiteProvider g_site;
static StartupSetup g_site_setup;
static ClearFn g_clear;
static const uint8_t CLEAR_BYTES[] = {0xe8, 0x5c, 0x1e, 0xf1, 0xff, 0x8b, 0x05, 0x26, 0xa1, 0x9e, 0x02};
static const uint8_t CLEAR_ENTRY[] = {0x40, 0x56, 0x57, 0x41, 0x55, 0x48, 0x83, 0xec, 0x40};
static const uint8_t RETIRE_ACTIVE[] = {0x48, 0x85, 0xc0, 0x74, 0x44, 0xf6, 0x40, 0x14, 0x01, 0x74, 0x3e};
static const uint8_t LAUNCH_EDGE[] = {0xe8, 0xdc, 0x04, 0x00, 0x00};
static const StartupPin CLEAR_PINS[] = {
    {RVA_CLEAR_SITE, sizeof CLEAR_BYTES, CLEAR_BYTES, 0},
    {RVA_CLEAR, sizeof CLEAR_ENTRY, CLEAR_ENTRY, 0},
    {0x9AB7D8u, sizeof RETIRE_ACTIVE, RETIRE_ACTIVE, 0},
    {0x6C610Fu, sizeof LAUNCH_EDGE, LAUNCH_EDGE, 0},
};
static const SampleSiteSpec g_clear_spec = {RVA_CLEAR_SITE, RVA_CLEAR, RVA_CLEAR_SITE + 5, CLEAR_PINS, sizeof CLEAR_PINS / sizeof CLEAR_PINS[0]};
static SampleSiteProvider g_clear_site;
static StartupSetup g_clear_setup;
static __declspec(thread) Request *t_cleanup; /* synchronous invocation through Drop */
static __declspec(thread) Request *t_release; /* set while the bound stock throw runs on this thread */
static __declspec(thread) Request *t_drop;    /* set while our one stock drop runs on this thread */
/* One admitted action: the player, the held hand key and its full identity at the moment the stock throw was entered.
 * While it is open every further entry for the same hand forwards to stock; it closes once that hand no longer resolves
 * to the same identity (stock cleared it, or it was retired). Nothing here is armed, timed or retried. */
typedef struct { uint32_t player, item; Sample held; int open; } Action;
static Action g_action;
static LONG g_action_count;

/* Hooks only format; the game-thread tick writes. */
static char g_lines[LINES][360];
static volatile LONG g_line_count;
static LONG g_line_written;

static void note(const char *format, ...)
{
    const LONG slot = InterlockedIncrement(&g_line_count) - 1;
    va_list a;
    if (slot >= LINES) return;
    va_start(a, format);
    vsnprintf(g_lines[slot], sizeof g_lines[slot], format, a);
    va_end(a);
}

static void flush_lines(void)
{
    while (g_line_written < g_line_count && g_line_written < LINES) g_api->log(g_mod, "%s", g_lines[g_line_written++]);
}

static long long obs_ms(void) { return g_oo_started ? (long long)(g_clock() - g_oo.t0_ms) : -1; }
static void obs_end_if_closed(void)
{
    if (g_oo_started && !g_oo_ended && !g_oo.open) {
        g_oo_ended = 1;
        note("hand-origin: OBS END reason=%s t=%lldms requests=%u alt_releases=%u dropped=%u result_ms=%lld throw_return_ms=%lld",
             oo_why_name(g_oo.why), (long long)(g_clock() - g_oo.t0_ms), g_oo.requests, g_oo.releases, g_oo.dropped,
             g_oo.result_seen ? (long long)(g_oo.result_ms - g_oo.t0_ms) : -1LL,
             g_oo.throw_returned ? (long long)(g_oo.throw_return_ms - g_oo.t0_ms) : -1LL);
    }
}
static void obs_terminal(void) { oo_close(&g_oo, OO_WHY_TERMINAL); obs_end_if_closed(); }
static void obs_mark(const char *what)
{
    if (g_oo.open) note("hand-origin: OBS MARK %s t=%lldms", what, obs_ms());
}

static void sample_entity(uint32_t key, Sample *out)
{
    memset(out, 0, sizeof *out);
    __try {
        const uint8_t *d = ((DescriptorFn)STOCK_AT(RVA_DESCRIPTOR))(key);
        uintptr_t api, table;
        UnitPoseFn get;
        const float *pose;
        uint32_t associated;
        if (!d) { out->described = 1; return; }
        out->resolved = 1;
        memcpy(&associated, d + 8, sizeof associated);
        if (associated != key) { out->described = 1; return; }
        memcpy(&out->resource, d, sizeof out->resource);
        memcpy(&out->unit, d + 0xc, sizeof out->unit);
        out->descriptor = d;
        out->described = 1;
        out->descriptor_bit = d[0x14] & 1;
        if (!out->descriptor_bit) return;
        api = *(const uintptr_t *)(g_game + RVA_UNIT_API);
        table = api ? *(const uintptr_t *)(api + 0x18) : 0;
        get = table ? *(const UnitPoseFn *)(table + 0x90) : 0;
        if (!get || !(pose = get(out->unit, 0))) return;
        memcpy(out->pose, pose, sizeof out->pose);
        out->posed = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out->posed = 0;
    }
}

static int same_entity(const Sample *a, const Sample *b)
{
    return a->descriptor && a->descriptor == b->descriptor && a->resource == b->resource && a->unit == b->unit;
}

/* Read the native caller's two distinct rows. This only reports observed
 * membership and cannot authorize withdrawal or prove entity retirement. */
static int owner_index(uint32_t rva, size_t map_offset, uint32_t owner, uintptr_t *root, uint32_t *index)
{
    KeyMap map;
    KeyBucket bucket;
    size_t offset;
    if (!count_read(g_game, rva, root, sizeof *root) ||
        !count_read(*root, map_offset, &map, offsetof(KeyMap, multiplier) + sizeof map.multiplier) ||
        !key_bucket(&map, owner, &offset, &bucket) || bucket.key != owner || bucket.index == UINT32_MAX)
        return 0;
    *index = bucket.index;
    return 1;
}

static int read_hand(uint32_t player, uintptr_t *manager, uint32_t *key)
{
    uintptr_t rows;
    uint32_t index;
    return owner_index(RVA_HAND_ROOT, 0x28, player, manager, &index) &&
           count_read(*manager, 0x50, &rows, sizeof rows) &&
           count_read(rows, (size_t)index * 0x30 + 0x10, key, sizeof *key);
}

/* Resolve the slot target without calling the pose getter. */
static int exact_old_hand(const Request *q, uintptr_t manager, int require_active)
{
    uintptr_t current;
    uint32_t key, associated, unit;
    uint64_t resource;
    uint8_t flags;
    const uint8_t *d;
    __try {
        d = ((DescriptorFn)STOCK_AT(RVA_DESCRIPTOR))(q->item);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return d && d == q->held.descriptor &&
           count_read((uintptr_t)d, 8, &associated, sizeof associated) && associated == q->item &&
           count_read((uintptr_t)d, 0, &resource, sizeof resource) && resource == q->held.resource &&
           count_read((uintptr_t)d, 0xc, &unit, sizeof unit) && unit == q->held.unit &&
           (!require_active || (count_read((uintptr_t)d, 0x14, &flags, sizeof flags) && (flags & 1))) &&
           read_hand(q->player, &current, &key) && current == manager && key == q->item;
}

/* The relay is installed only at A99AEF. Other callers keep their original edge. */
static void on_aimed_clear(uintptr_t manager, uint32_t player, uint32_t next, uint8_t attach, uint32_t publish)
{
    Request *q = t_release;
    uint32_t none;
    if (q && q == t_cleanup && q->player == player && !attach && publish == 1) {
        if (q->clear_state != CLEAR_UNSEEN && manager == q->clear_manager && next == q->clear_none)
            return;
        if (q->clear_state == CLEAR_UNSEEN &&
            count_read(g_game, RVA_CLEAR_NONE, &none, sizeof none) && next == none &&
            exact_old_hand(q, manager, 1)) {
            q->clear_manager = manager;
            q->clear_none = next;
            q->clear_state = CLEAR_PENDING;
            note("hand-origin: CLEANUP deferred old=%08x active=1", q->item);
            return;
        }
    }
    g_clear(manager, player, next, attach, publish);
}

static int finish_clear(Request *q, int confirmed)
{
    if (!q || q != t_cleanup || q->clear_state != CLEAR_PENDING) return 0;
    q->clear_state = CLEAR_FINISHED;
    if ((q->spawned && q->container == q->item) ||
        !exact_old_hand(q, q->clear_manager, confirmed)) {
        note("hand-origin: CLEANUP skipped old=%08x confirmed=%d", q->item, confirmed);
        return 0;
    }
    if (confirmed)
        eif_linked_motion_retire((RetireFn)STOCK_AT(RVA_RETIRE), q->clear_manager, q->player, q->item);
    else
        g_clear(q->clear_manager, q->player, q->clear_none, 0, 1);
    note("hand-origin: CLEANUP %s old=%08x exact_hand=1 t=%lldms",
         confirmed ? "retire_returned" : "clear_returned", q->item, obs_ms());
    return 1;
}

static WithdrawalObservation observe_withdrawal(const Request *q)
{
    WithdrawalObservation seen = {0};
    uintptr_t root, rows, descriptors, descriptor;
    uint32_t index, owner, member;
    int matches = 0;
    seen.hand_read = read_hand(q->player, &root, &seen.hand);
    if (!owner_index(RVA_WITHDRAW_ROOT, 0x30, q->player, &root, &index) ||
        !count_read(root, 0x48, &descriptors, sizeof descriptors) ||
        !count_read(descriptors, (size_t)index * 8, &descriptor, sizeof descriptor) ||
        !count_read(descriptor, 8, &owner, sizeof owner) || owner != q->player ||
        !count_read(root, 0x60, &rows, sizeof rows))
        return seen;
    for (size_t i = 0; i < 5; ++i) {
        if (!count_read(rows, (size_t)index * 0x1d0 + i * 0x50, &member, sizeof member))
            return seen;
        matches += member == q->item;
    }
    seen.withdrawal_read = 1;
    seen.matches = matches;
    return seen;
}

static void report_withdrawal(const Request *q)
{
    Sample prop, container;
    const WithdrawalObservation end = observe_withdrawal(q);
    sample_entity(q->item, &prop);
    sample_entity(q->container, &container);
    note("hand-origin: WITHDRAW owner=%08x old=%08x new=%08x hand_read=%d/%d/%d hand=%08x/%08x/%08x row_read=%d/%d/%d matches=%d/%d/%d prop_read=%d prop_same=%d distinct_container=%d",
         q->player, q->item, q->container, q->entry.hand_read, q->after_throw.hand_read, end.hand_read,
         q->entry.hand, q->after_throw.hand, end.hand, q->entry.withdrawal_read, q->after_throw.withdrawal_read,
         end.withdrawal_read, q->entry.matches, q->after_throw.matches, end.matches,
         prop.described, same_entity(&q->held, &prop),
         q->item != q->container && container.descriptor && container.resource == CONTAINER);
}

/* Three finite rotation rows of unit length and a finite position: anything else would scale or displace the container. */
static int rigid_pose(const float *m)
{
    int r;
    for (r = 0; r < 3; ++r) {
        const float *v = m + 4 * r;
        const float n = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        if (!isfinite(n) || n < 0.96f || n > 1.04f) return 0;
    }
    return isfinite(m[12]) && isfinite(m[13]) && isfinite(m[14]);
}

static float distance(const float *a, const float *b)
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

#include "motion-045.h"

#ifdef MOTION_JOINED_SAMPLES_TRIAL
static int joined_drop_owner_current(const Request *q)
{
    CountOwner owner;
    CountRow row;
    Sample player;
    uint64_t amount, resource;
    if (g_api->size < offsetof(HfApi, entity_of_network) + sizeof g_api->entity_of_network ||
        !g_api->entity_of_network || !g_api->is_authority ||
        g_api->is_authority(g_mod, q->player) != 1 ||
        g_api->is_authority(g_mod, q->owner.key) != 1)
        return 0;
    sample_entity(q->player, &player);
    return same_entity(&q->actor, &player) && player.posed &&
           resolve_count_owner(q->player, &owner) && same_owner(&q->owner, &owner) &&
           g_api->entity_of_network(g_mod, owner.link) == owner.key &&
           count_row(owner.key, &row, &amount) == COUNT_POSITIVE && same_row(&q->row, &row) &&
           count_read(row.descriptor, 0, &resource, sizeof resource) && resource == CONTAINER;
}
#endif

/* One stock drop for the bound release. Stock creates the container before it looks at the source, so check first. */
static int run_stock_drop(Request *q)
{
    Sample player;
    CountOwner owner;
    CountRow row;
    CountState state, owner_after, container_after = COUNT_UNAVAILABLE;
    uint64_t before, after, delivered = 0, resource = 0;
    sample_entity(q->player, &player);
    if (!player.posed || !same_entity(&q->actor, &player) ||
        !resolve_count_owner(q->player, &owner) || !same_owner(&q->owner, &owner)) {
        note("hand-origin: REFUSED after_release reason=owner_changed; no container made");
        obs_terminal();
        return 0;
    }
    state = count_row(owner.key, &row, &before);
    if (state != COUNT_POSITIVE || !same_row(&q->row, &row)) {
        note("hand-origin: REFUSED after_release reason=%s; no container made",
             state == COUNT_POSITIVE ? "count_row_changed" : count_state_name(state));
        obs_terminal();
        return 0;
    }
    q->after_throw = observe_withdrawal(q);
    if (!exact_old_hand(q, q->clear_manager, 1)) {
        note("hand-origin: REFUSED after_release reason=held_identity; no container made");
        obs_terminal();
        return 0;
    }
#ifdef MOTION_JOINED_SAMPLES_TRIAL
    if (!joined_drop_owner_current(q)) {
        note("hand-origin: REFUSED after_release reason=joined_count_owner; no container made");
        obs_terminal();
        return 0;
    }
#endif
    note("hand-origin: CLEANUP before_drop old=%08x active=1", q->item);
    t_drop = q;
    __try {
        ((DropFn)STOCK_AT(RVA_DROP))(player.descriptor);
    } __finally {
        t_drop = 0;
    }
    owner_after = count_row(owner.key, &row, &after);
    const int owner_emptied = owner_after == COUNT_ZERO && same_row(&q->row, &row);
    if (q->spawned && q->container && q->container != q->item)
        container_after = count_row(q->container, &row, &delivered);
    const int confirmed = owner_emptied && container_after == COUNT_POSITIVE && delivered == before &&
                          count_read(row.descriptor, 0, &resource, sizeof resource) && resource == CONTAINER;
    note("hand-origin: RESULT spawned=%d container=%08x owner=%08x samples_before=%llu owner_after=%llu owner_row=%s container_after=%llu container_row=%s confirmed=%d",
         q->spawned, q->container, owner.key, (unsigned long long)before, (unsigned long long)after,
         count_state_name(owner_after), (unsigned long long)delivered, count_state_name(container_after),
         confirmed);
    oo_note_result(&g_oo, g_clock());
    obs_mark("result");
    if (confirmed) {
        __try { motion_publish(q, row.descriptor, resource); }
        __except (EXCEPTION_EXECUTE_HANDLER) { note("motion045: credit identity unavailable"); }
    }
    return confirmed;
}

/* Passive entry notes. They read, they note, and the original is called exactly as before with every argument. */
static __declspec(noinline) void observe_entry(const char *what, unsigned n, uint64_t a1, uint64_t a2, uint64_t a3, int cls, uint64_t ret)
{
    Request probe;
    WithdrawalObservation seen;
    Sample prop;
    uint32_t head[2] = {0, 0};
    int head_ok = 0;
    const int inside_throw = t_release != 0, inside_drop = t_drop != 0;
    memset(&probe, 0, sizeof probe);
    probe.player = g_oo.player;
    probe.item = g_oo.item;
    seen = observe_withdrawal(&probe);
    sample_entity(g_oo.item, &prop);
    if (a1) head_ok = g_api->read((uintptr_t)a1, head, sizeof head) == 0;
    note("hand-origin: OBS %s n=%u t=%lldms phase=%s ret=%s ret_rva=%llx a2=%llx a3=%llx rec_dw0=%08x rec_dw1=%08x head_read=%d hand=%08x hand_read=%d row_read=%d matches=%d prop_same=%d prop_described=%d thread=%lu",
         what, n, obs_ms(), oo_phase_name(oo_phase(&g_oo, inside_throw, inside_drop)), oo_ret_name(cls),
         (ret >= g_game && ret - g_game < g_game_size) ? (unsigned long long)(ret - g_game) : 0ull,
         (unsigned long long)a2, (unsigned long long)a3, head[0], head[1], head_ok, seen.hand, seen.hand_read,
         seen.withdrawal_read, seen.matches, same_entity(&g_prop_identity, &prop), prop.described, (unsigned long)GetCurrentThreadId());
}

static uint64_t on_request(uint64_t record, uint64_t selection, uint64_t flag, uint64_t r9)
{
    const uint64_t ret = (uint64_t)(uintptr_t)_ReturnAddress();
    if (g_oo.open && oo_take_request(&g_oo, g_clock()))
        observe_entry("REQUEST", g_oo.requests, record, selection, flag, oo_classify_request_return(ret, g_game, g_game_size), ret);
    obs_end_if_closed();
    return g_request ? g_request(record, selection, flag, r9) : 0;
}

static uint64_t on_alt_release(uint64_t record, uint64_t b2, uint64_t b3, uint64_t b4)
{
    const uint64_t ret = (uint64_t)(uintptr_t)_ReturnAddress();
    if (g_oo.open && oo_take_release(&g_oo, g_clock()))
        observe_entry("ALT_RELEASE", g_oo.releases, record, b2, b3, oo_classify_release_return(ret, g_game, g_game_size), ret);
    obs_end_if_closed();
    return g_alt_release ? g_alt_release(record, b2, b3, b4) : 0;
}

static void install_observers(HfMod *mod)
{
    static const uint32_t at[2] = {RVA_REQUEST, RVA_ALT_RELEASE};
    void *const detours[2] = {(void *)on_request, (void *)on_alt_release};
    void **const originals[2] = {(void **)&g_request, (void **)&g_alt_release};
    unsigned i;
    /* Optional: a missing pin or refused hook leaves the observer out and changes nothing else. */
    for (i = 0; i < 2; ++i) {
        if (!g_api->code_matches(g_game + OBS_PINS[i].rva, OBS_PINS[i].pattern)) {
            g_api->log(mod, "hand-origin: OBS_UNAVAILABLE rva=%06x reason=code_pin; the transfer path is unaffected", at[i]);
            continue;
        }
        if (g_api->hook(mod, g_game + at[i], detours[i], originals[i]) || !*originals[i]) {
            g_api->unhook(mod, g_game + at[i]);
            *originals[i] = 0;
            g_api->log(mod, "hand-origin: OBS_UNAVAILABLE rva=%06x reason=hook; the transfer path is unaffected", at[i]);
            continue;
        }
        g_oo_hooks |= 1 << i;
    }
    g_api->log(mod, "hand-origin: OBSERVERS request_hook=%d alt_release_hook=%d (log only; every call forwarded unchanged)", g_oo_hooks & 1, (g_oo_hooks >> 1) & 1);
}

static uint64_t on_throw(uint64_t player, uint64_t item, uint64_t b3, uint64_t b4)
{
    Request q;
    uint64_t result = 0;
    const char *why = 0;
    uint64_t count = 0;
    CountState state;
    if (!g_active || t_cleanup || t_drop) return g_throw(player, item, b3, b4);
    memset(&q, 0, sizeof q);
    q.player = (uint32_t)player;
    q.item = (uint32_t)item;
    sample_entity(q.item, &q.held); /* before the stock code clears the hand */
    if (!q.held.descriptor || q.held.resource != HELD_ITEM) return g_throw(player, item, b3, b4); /* Smoke, ball, any other throw */
    if (!eif_linked_motion_ready() || !eif_linked_motion_exact_hold(q.player, q.item) ||
        motion_binding(&g_motion, 0, NULL))
        return g_throw(player, item, b3, b4);
    if (g_action.open && g_action.player == q.player && g_action.item == q.item && same_entity(&g_action.held, &q.held)) {
        note("hand-origin: ACTION duplicate_entry item=%08x; forwarded to stock", q.item);
        return g_throw(player, item, b3, b4);
    }
    g_action.player = q.player; g_action.item = q.item; g_action.held = q.held; g_action.open = 1;
    g_action_poll = 0.0f;
    ++g_action_count;
    note("hand-origin: ACTION n=%ld player=%08x item=%08x admitted_once", (long)g_action_count, q.player, q.item);
    sample_entity(q.player, &q.actor);
    if (!q.actor.posed) why = "player_unavailable";
    else if (!q.held.posed || !rigid_pose(q.held.pose) || distance(q.held.pose + 12, q.actor.pose + 12) > 5.0f) why = "held_pose";
    else if (!resolve_count_owner(q.player, &q.owner)) why = "owner_unavailable";
    else if ((state = count_row(q.owner.key, &q.row, &count)) != COUNT_POSITIVE) why = count_state_name(state);
    if (why) {
        note("hand-origin: REFUSED reason=%s; the stock throw runs unchanged", why);
        return g_throw(player, item, b3, b4);
    }
    note("hand-origin: BOUND player=%08x item=%08x link=%08x owner=%08x samples=%llu held=%.4f,%.4f,%.4f",
         q.player, q.item, q.owner.link, q.owner.key, (unsigned long long)count,
         q.held.pose[12], q.held.pose[13], q.held.pose[14]);
    q.entry = observe_withdrawal(&q);
    if (g_oo_hooks) {
        oo_open(&g_oo, g_clock(), q.player, q.item);
        g_oo_started = 1; g_oo_ended = 0;
        note("hand-origin: OBS BEGIN hooks=%d limit_ms=%d caps=%d/%d player=%08x item=%08x", g_oo_hooks, OO_MAX_MS, OO_MAX_REQUESTS, OO_MAX_RELEASES, q.player, q.item);
    } else note("hand-origin: OBS UNAVAILABLE no observer hook is installed");
    t_cleanup = &q;
    __try {
        int confirmed = 0;
        t_release = &q;
        __try {
            result = g_throw(player, item, b3, b4);
        } __finally {
            t_release = 0;
        }
        oo_note_throw_return(&g_oo, g_clock());
        obs_mark("throw_returned");
        if (q.released) {
            g_prop = q.item;
            g_prop_identity = q.held;
            g_prop_time = 0.0f;
            g_prop_checks = 0;
            confirmed = run_stock_drop(&q);
        } else {
            note("hand-origin: NO_DROP reason=%s; samples stay on the player", q.bad_position ? "launch_refused" : (q.clear_state == CLEAR_UNSEEN ? "clear_not_captured" : "no_launch_call"));
            obs_terminal();
        }
        finish_clear(&q, confirmed);
        if (confirmed) report_withdrawal(&q);
    } __finally {
        t_cleanup = 0;
    }
    return result;
}

static uint64_t on_launch(uint64_t manager, uint64_t item, const float *position, const float *velocity, uint64_t a5)
{
    Request *q = t_release;
    if (q && (uint32_t)item == q->item && q->clear_state != CLEAR_UNSEEN) {
        if (q->released || q->clear_state == CLEAR_FINISHED) {
            ++q->repeats;
            return 0;
        }
        if (!exact_old_hand(q, q->clear_manager, 1)) {
            q->bad_position = 1;
            finish_clear(q, 0);
            note("hand-origin: CLEANUP launch_refused reason=held_identity old=%08x", q->item);
            return 0;
        }
        __try {
            float p[3];
            memcpy(p, position, sizeof p);
            if (isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]) && distance(p, q->held.pose + 12) <= MAX_REACH) {
                memcpy(q->position, p, sizeof p);
                q->released = 1;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            q->released = 0;
        }
        if (q->released) {
            __try {
                float offered[3];
                if (g_motion_state && count_read((uintptr_t)velocity, 0, offered, sizeof offered) &&
                    motion_linear(offered))
                    memcpy(q->motion_linear, offered, sizeof offered);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                memset(q->motion_linear, 0, sizeof q->motion_linear);
            }
            note("hand-origin: CLEANUP launch_admitted old=%08x exact_hand=1 active=1", q->item);
            obs_mark("release_seen");
            note("hand-origin: RELEASE position=%.4f,%.4f,%.4f from_hand=%.4f; prop launch not forwarded", q->position[0],
                 q->position[1], q->position[2], distance(q->position, q->held.pose + 12));
            return 0;
        }
        q->bad_position = 1;
        /* Forward the original launch once only after the deferred stock clear is restored. */
        if (!finish_clear(q, 0)) return 0;
    }
    return g_launch(manager, item, position, velocity, a5);
}

static uint64_t on_spawn(void *manager, uint32_t entity, uint64_t resource, const uint8_t *info, uint64_t s5, uint64_t s6)
{
    Request *q = t_drop;
    float stock[16], ours[16];
    uint64_t result = 0;
    int row;
    if (!q || q->spawned || resource != CONTAINER || !info) return g_spawn(manager, entity, resource, info, s5, s6);
    /* info +8 is stock's 4x4 creation matrix, on its own stack. Rotation rows and position only; restored after. */
    memcpy(stock, info + 8, sizeof stock);
    memcpy(ours, stock, sizeof ours);
    for (row = 0; row < 3; ++row) memcpy(ours + 4 * row, q->held.pose + 4 * row, 3 * sizeof(float));
    memcpy(ours + 12, q->position, sizeof q->position);
    memcpy((uint8_t *)info + 8, ours, sizeof ours);
    q->spawned = 1;
    q->container = entity;
    obs_mark("spawn");
    note("hand-origin: SPAWN container=%08x stock_position=%.4f,%.4f,%.4f used_position=%.4f,%.4f,%.4f", entity,
         stock[12], stock[13], stock[14], ours[12], ours[13], ours[14]);
    __try {
        result = g_spawn(manager, entity, resource, info, s5, s6);
    } __finally {
        memcpy((uint8_t *)info + 8, stock, sizeof stock);
    }
    return result;
}

static void on_tick(HfMod *mod, float dt, void *user)
{
    (void)user;
    /* Standalone resolves PENDING after its first throw. The combined offer
       requires BOUND, so resolve the already validated table once on the
       owner tick after entities publication, before offering any throw. */
    static int checked_pending;
    if (g_active && g_motion_state==MOTION_PENDING && eif_linked_motion_entities_seen() && !checked_pending) {
        checked_pending=1;
        MotionStock stock=g_motion;
        int pending=0;
        const char* reason=motion_load_table(&stock,&pending);
        if (!reason) {
            g_motion=stock;
            InterlockedExchange(&g_motion_state,MOTION_BOUND);
            motion_log_binding(stock,"entities-ready");
        } else {
            InterlockedExchange(&g_motion_state,MOTION_OFF);
            note("motion045: linked binding unavailable reason=%s", reason);
        }
    }
    motion_tick();
    if (g_oo.open) (void)oo_live(&g_oo, g_clock());
    obs_end_if_closed();
    if (g_active && g_action.open && (g_action_poll += dt) >= ACTION_POLL_SECONDS && !t_cleanup && !t_drop) {
        Sample now;
        g_action_poll = 0.0f;
        sample_entity(g_action.item, &now);
        if (!same_entity(&g_action.held, &now)) {
            g_action.open = 0;
            note("hand-origin: ACTION closed item=%08x hand_gone_or_changed=1", g_action.item);
        }
    }
    if (g_prop_identity.descriptor && g_prop_checks < 2) {
        g_prop_time += dt;
        if (g_prop_time >= (g_prop_checks ? 5.0f : 1.0f)) {
            Sample prop;
            sample_entity(g_prop, &prop);
            const int exists = same_entity(&g_prop_identity, &prop);
            note("hand-origin: PROP after=%ds identity_match=%d descriptor_bit=%d posed=%d pos=%.4f,%.4f,%.4f item=%08x descriptor_read=%d exact_absent=%d", g_prop_checks ? 5 : 1,
                 exists, exists && prop.descriptor_bit, exists && prop.posed,
                 prop.pose[12], prop.pose[13], prop.pose[14], g_prop, prop.described, prop.described && !prop.resolved);
            ++g_prop_checks;
        }
    }
    (void)mod;
    flush_lines();
}

static void on_game_loaded(HfMod *mod, HfEvent event, void *user)
{
    static const uint32_t at[2] = {RVA_THROW, RVA_LAUNCH};
    void *const detours[2] = {(void *)on_throw, (void *)on_launch};
    void **const originals[2] = {(void **)&g_throw, (void **)&g_launch};
    size_t size = 0;
    unsigned i;
    static LONG entered;
    (void)user;
    if (event != HF_EVENT_GAME_LOADED || mod != g_mod || InterlockedExchange(&entered,1)) return;
    g_game = g_api->module_base("game.dll", &size);
    g_game_size = size;
    if (!g_game) { g_api->log(mod, "hand-origin: REFUSED no_game_module"); return; }
    for (i = 0; i < sizeof PINS / sizeof PINS[0]; ++i)
        if (!g_api->code_matches(g_game + PINS[i].rva, PINS[i].pattern)) {
            g_api->log(mod, "hand-origin: REFUSED code_pin rva=%07x", PINS[i].rva);
            return;
        }
    { /* the retargeted call and the hooks lead into this DLL for the rest of the process */
        HMODULE self;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                (LPCSTR)&g_active, &self)) { g_api->log(mod, "hand-origin: REFUSED module_pin"); return; }
    }
    /* The call site first: once applied it only forwards until a bound drop is running. */
    sample_site_init(&g_site, g_api, mod, g_game, size, &g_site_spec, (uintptr_t)on_spawn);
    g_site.forward_slot = (uintptr_t *)&g_spawn;
    if (sample_site_setup(&g_site, &g_site_setup) != STARTUP_APPLIED_DORMANT) {
        g_api->log(mod, "hand-origin: REFUSED spawn_site phase=%d why=%s patch_may_exist=%u", (int)g_site_setup.phase,
                   g_site.failure ? g_site.failure : "none", g_site_setup.patch_may_exist);
        return;
    }
    sample_site_init(&g_clear_site, g_api, mod, g_game, size, &g_clear_spec, (uintptr_t)on_aimed_clear);
    sample_site_share_registry(&g_clear_site, g_site.registry);
    g_clear_site.forward_slot = (uintptr_t *)&g_clear;
    if (sample_site_setup(&g_clear_site, &g_clear_setup) != STARTUP_APPLIED_DORMANT) {
        g_api->log(mod, "hand-origin: REFUSED aimed_clear_site phase=%d why=%s patch_may_exist=%u", (int)g_clear_setup.phase,
                   g_clear_site.failure ? g_clear_site.failure : "none", g_clear_setup.patch_may_exist);
        return;
    }
    for (i = 0; i < 2; ++i) {
        /* The global itself, never a copy: the loader rewrites it when a later hook joins. */
        if (g_api->hook(mod, g_game + at[i], detours[i], originals[i]) || !*originals[i]) {
            g_api->log(mod, "hand-origin: REFUSED hook rva=%06x", at[i]);
            while (i--) g_api->unhook(mod, g_game + at[i]);
            return; /* a detour left behind, and the applied call site, only forward */
        }
    }
    __try {
        motion_start();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_motion_state, MOTION_OFF);
        note("motion045: startup binding exception; stock Drop retained");
    }
    InterlockedExchange(&g_active, 1);
    g_api->log(mod, "hand-origin: ACTIVE; spawn_site=%07x applied, clear_site=%06x applied, hooks %06x %06x; each genuine Samples aimed throw is one action",
               RVA_SPAWN_SITE, RVA_CLEAR_SITE, RVA_THROW, RVA_LAUNCH);
    /* Leave the optional standalone ordering witness out of the combined image. */
}

int eif_linked_motion_start(const HfApi *api, HfMod *mod)
{
    const char *build;
    if (!api || !mod || api->version != 20 || api->size < offsetof(HfApi, unhook) + sizeof api->unhook || !api->log ||
        !api->on || !api->on_game_thread || !api->build_id || !api->module_base || !api->hook || !api->unhook ||
        !api->code_matches || !api->read || !api->read_code || !api->game_state)
        return 1;
    build = api->build_id();
    if (!build || strcmp(build, "25480438")) return 1;
    g_api = api;
    g_mod = mod;
    if (!api->on_game_thread(mod, on_tick, 0)) return 1;
    if (api->on(mod, HF_EVENT_GAME_LOADED, on_game_loaded, 0)) return 1;
    api->log(mod, "hand-origin: READY normal-input experiment (no F10); solo host");
    return 0;
}

int eif_linked_motion_ready(void)
{
    return InterlockedCompareExchange(&g_active,0,0) &&
           InterlockedCompareExchange(&g_motion_state,0,0)==MOTION_BOUND &&
           g_motion.target && g_throw && g_launch && g_spawn && g_clear &&
           g_site_setup.phase==STARTUP_APPLIED_DORMANT &&
           g_clear_setup.phase==STARTUP_APPLIED_DORMANT;
}
