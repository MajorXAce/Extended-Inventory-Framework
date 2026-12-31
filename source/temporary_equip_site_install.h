#ifndef EIF_TEMPORARY_EQUIP_SITE_INSTALL_H
#define EIF_TEMPORARY_EQUIP_SITE_INSTALL_H
/* All-or-none installer for the seven create-on-equip windows (temporary_equip_sites.h). Nothing here is reachable
 * from the default provider path: the owner lane calls eif_tmpsite_install once, only after every other readiness
 * operation is present. Memory access goes through the ops table so the same code runs against a retained-image
 * buffer offline and against the game under the provider's own protect/flush helpers.
 *
 * EIF-SAMPLES-022: only the RAW windows are in this plan (EIF_TMPSITE_MANAGED_MASK sites are owned by the managed provider hooks and are never pinned,
 * relayed, written, re-read or rolled back here). The plan runs ONCE from the provider startup (pair_tmp_startup_plan), not from F6.
 *
 * Order: (1) refuse unless every window still holds its pinned bytes and is unpatched, the loaded stock unwind chain at it is the pinned one, the game image is large
 * enough and every relay lands within rel32 reach; (2) reserve one 16-byte relay per site; (3) pause; (4) write
 * the relays, then the 5-byte jmp patches; (5) on any failed write put every changed window back, newest first.
 * A rollback that itself fails is reported UNCERTAIN and never retried; then NOTHING is released (relays, registered table, handler
 * thunk, image base, callbacks). Installation happens at most once. */
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include "temporary_equip_sites.h"
#include "temporary_equip_unwind_pins.h"
#include "temporary_equip_gs_delegate.h"
#include "temporary_equip_relay_unwind.h"

extern uint64_t eif_tmpsite_base;
#ifdef EIF_TMP_OBSERVE
#define EIF_TMPSITE_FN_COUNT 10
#else
#define EIF_TMPSITE_FN_COUNT 8
#endif
extern uint64_t eif_tmpsite_fn[EIF_TMPSITE_FN_COUNT];
void eif_tmpsite_shim_fresh(void);
void eif_tmpsite_shim_existing(void);
void eif_tmpsite_shim_spawn(void);
void eif_tmpsite_shim_handoff(void);
void eif_tmpsite_shim_incoming(void);
void eif_tmpsite_shim_event(void);
void eif_tmpsite_shim_final(void);
void eif_tmpsite_shim_donor(void);
void eif_tmpsite_shim_resource(void);
#ifdef EIF_TMP_OBSERVE
void eif_tmpsite_shim_lookup(void);
#endif
void eif_tmpsite_original_fresh(uint8_t *record);     /* displaced A93949..A93955, runs A94340 once */
void eif_tmpsite_original_existing(uint8_t *record);  /* displaced A954A5..A954AD */

typedef struct {
    void *ctx;
    void *(*alloc_near)(void *ctx, uintptr_t near_address, size_t bytes); /* executable memory within rel32 reach, or NULL */
    int (*write)(void *ctx, uintptr_t at, const void *bytes, size_t n);   /* 1 on success; protection and icache are the op's job */
    int (*pause)(void *ctx);     /* hold every other thread (provider Pause); 0 refuses. Optional offline. */
    void (*resume)(void *ctx);   /* releases the holds; every exit after a successful pause calls it */
    int (*resident)(void *ctx, uintptr_t game); /* 1 when a held thread stands inside any window; optional */
    int (*seal)(void *ctx);      /* relays are final: make them execute-only before any window points at them; optional */
    /* Required (018): without them no window is ever written. */
    int (*pin)(void *ctx);       /* the provider image can never be unloaded from now on (shims, callbacks and handler live in it); 0 refuses */
    int (*register_unwind)(void *ctx, uintptr_t base, void *table, unsigned count);   /* RtlAddFunctionTable over the relay metadata; 1 on success */
    void (*unregister_unwind)(void *ctx, void *table);                                /* RtlDeleteFunctionTable; only after restoration is verified */
} EifTmpInstallOps;

/* The C entries the shims call, in eif_tmpsite_fn order (see temporary_equip_sites.asm). */
typedef struct {
    int (*fresh)(uint8_t *record);                       /* 0 consumed, 1 declined, -1 stock */
    int (*existing)(uint8_t *record);
    uint64_t (*spawn)(uint32_t allocated_key, uint64_t stock_resource);
    void (*handoff)(uint32_t owner_key, uint32_t member_key);
    uint32_t (*consumer_incoming)(uint32_t selector, uint32_t row_member_key);   /* 9AAC33 */
    uint32_t (*consumer_final)(uint32_t selector, uint32_t row_member_key);      /* A94D62 */
    uint64_t (*resource)(uint64_t stock_resource);       /* A94AF6 */
    uint32_t (*admitted)(uint32_t selector);             /* A94784: selector when admitted, else 0 */
#ifdef EIF_TMP_OBSERVE
    void (*observe_lookup)(uint64_t resource, uint64_t result, uint64_t owner_src);   /* A94B14, after the original call */
    void (*observe_spawn)(uint64_t creation, uint64_t resource, uint64_t owner_src);  /* A94C57, before the stock operands */
#endif
} EifTmpSiteEntries;

typedef enum { EIF_TMPSITE_REFUSED = 0, EIF_TMPSITE_APPLIED, EIF_TMPSITE_UNCERTAIN } EifTmpSiteResult;
typedef enum { EIF_TMPSITE_WHY_NONE = 0, EIF_TMPSITE_WHY_ONCE, EIF_TMPSITE_WHY_ARGUMENT, EIF_TMPSITE_WHY_IMAGE,
               EIF_TMPSITE_WHY_BYTES, EIF_TMPSITE_WHY_RELAY, EIF_TMPSITE_WHY_REACH, EIF_TMPSITE_WHY_WRITE,
               EIF_TMPSITE_WHY_ROLLBACK, EIF_TMPSITE_WHY_HOLD, EIF_TMPSITE_WHY_RESIDENT, EIF_TMPSITE_WHY_CHANGED, EIF_TMPSITE_WHY_UNWIND, EIF_TMPSITE_WHY_HANDLER, EIF_TMPSITE_WHY_OWNER, EIF_TMPSITE_WHY_REGISTER } EifTmpSiteWhy;

typedef struct {
    volatile long claimed;
    EifTmpSiteResult result;
    EifTmpSiteWhy why;
    unsigned failed_site, written, rolled_back;
    unsigned planned;        /* raw windows in this plan (EIF_TMPSITE_RAW_COUNT); `written` counts only these */
    unsigned managed_mask;   /* windows deliberately NOT in the plan (EIF_TMPSITE_MANAGED_MASK) */
    uintptr_t relay[EIF_TMPSITE_COUNT];
    uint8_t saved[EIF_TMPSITE_COUNT][16];
    void *unwind_table;      /* registered relay RUNTIME_FUNCTIONs (inside the relay slab) */
    uintptr_t slab_base;     /* base the table is registered against */
    int registered;
    int retained;            /* 1 after UNCERTAIN: a patched window may still reach a relay, so nothing below may be released */
} EifTmpSiteInstall;

static int eif_tmpsite_hex(const char *hex, uint8_t *out, unsigned n)
{
    unsigned i;
    for (i = 0; i < n; ++i) {
        unsigned v = 0, k;
        for (k = 0; k < 2; ++k) {
            char c = hex[2 * i + k];
            v = v * 16u + (unsigned)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99);
        }
        if (v > 255u) return 0;
        out[i] = (uint8_t)v;
    }
    return 1;
}

static int eif_tmpsite_equal(uintptr_t at, const uint8_t *bytes, size_t n)
{
    __try { return memcmp((const void *)at, bytes, n) == 0; } __except (1) { return 0; }
}

static int eif_tmpsite_rd(uintptr_t at, void *dst, size_t n)
{
    __try { memcpy(dst, (const void *)at, n); return 1; } __except (1) { return 0; }
}

/* The shims' unwind records (temporary_equip_sites_unwind.inc) describe the STOCK frame of the function that holds each window.
 * Before anything is patched, walk the loaded image's own exception directory and require that frame description to be exactly the
 * pinned one (eif_tmp_unwind_pins). Bytes alone do not say how the function lays out its stack. Reads only; every access is bounded
 * by game_size. Returns 1 only when the whole chain from the covering RUNTIME_FUNCTION matches. */
static int eif_tmpsite_unwind_ok(uintptr_t game, size_t game_size, uint32_t rva, const char *pin)
{
    uint32_t lfanew = 0, dir[2] = {0, 0}, lo, hi, rf[3] = {0, 0, 0}, sig = 0;
    uint16_t magic = 0;
    uint8_t got[640], want[640];
    size_t used = 0, pin_len = pin ? strlen(pin) : 0;
    unsigned depth;
    if (!pin || pin_len == 0 || (pin_len & 1u) || pin_len / 2u > sizeof want) return 0;
    if (!eif_tmpsite_rd(game + 0x3c, &lfanew, 4) || lfanew < 0x40u || lfanew > 0x400u || (size_t)lfanew + 0x108u > game_size) return 0;
    if (!eif_tmpsite_rd(game + lfanew, &sig, 4) || sig != 0x00004550u) return 0;                       /* "PE\0\0" */
    if (!eif_tmpsite_rd(game + lfanew + 24u, &magic, 2) || magic != 0x20Bu) return 0;                  /* PE32+ */
    if (!eif_tmpsite_rd(game + lfanew + 24u + 0x70u + 3u * 8u, dir, 8) || dir[0] == 0 || dir[1] < 12u || (dir[1] % 12u) ||
        (uint64_t)dir[0] + dir[1] > game_size) return 0;                                                 /* exception directory */
    lo = 0; hi = dir[1] / 12u;
    for (;;) {
        uint32_t mid;
        if (lo >= hi) return 0;
        mid = lo + (hi - lo) / 2u;
        if (!eif_tmpsite_rd(game + dir[0] + 12u * mid, rf, 12)) return 0;
        if (rva < rf[0]) hi = mid; else if (rva >= rf[1]) lo = mid + 1u; else break;
    }
    for (depth = 0; depth < 8u; ++depth) {
        uint8_t hdr[4]; uint32_t nxt, flags, count;
        if (rf[0] >= rf[1] || (uint64_t)rf[2] + 4u > game_size) return 0;
        if (!eif_tmpsite_rd(game + rf[2], hdr, 4) || (hdr[0] & 7u) != 1u) return 0;
        flags = hdr[0] >> 3; count = hdr[2];
        nxt = rf[2] + 4u + 2u * ((count + 1u) & ~1u);
        if ((uint64_t)nxt + 12u > game_size || used + 12u + 2u * count + 4u > sizeof got) return 0;
        memcpy(got + used, &rf[0], 4); memcpy(got + used + 4, &rf[1], 4); memcpy(got + used + 8, hdr, 4); used += 12u;
        if (count && !eif_tmpsite_rd(game + rf[2] + 4u, got + used, 2u * count)) return 0;
        used += 2u * count;
        if (flags & 4u) { if (!eif_tmpsite_rd(game + nxt, rf, 12)) return 0; continue; }       /* CHAININFO: the parent record */
        if (flags & 3u) { if (!eif_tmpsite_rd(game + nxt, got + used, 4)) return 0; used += 4u; }  /* handler RVA */
        return used == pin_len / 2u && eif_tmpsite_hex(pin, want, (unsigned)used) && memcmp(got, want, used) == 0;
    }
    return 0;
}

static const void *eif_tmpsite_shim_of(EifTmpSiteId id)
{
    switch (id) {
    case EIF_TMPSITE_FRESH: return (const void *)&eif_tmpsite_shim_fresh;
    case EIF_TMPSITE_EXISTING: return (const void *)&eif_tmpsite_shim_existing;
    case EIF_TMPSITE_SPAWN: return (const void *)&eif_tmpsite_shim_spawn;
    case EIF_TMPSITE_HANDOFF: return (const void *)&eif_tmpsite_shim_handoff;
    case EIF_TMPSITE_INCOMING: return (const void *)&eif_tmpsite_shim_incoming;
    case EIF_TMPSITE_EVENT: return (const void *)&eif_tmpsite_shim_event;
    case EIF_TMPSITE_RESOURCE: return (const void *)&eif_tmpsite_shim_resource;
    case EIF_TMPSITE_DONOR: return (const void *)&eif_tmpsite_shim_donor;
    case EIF_TMPSITE_FINAL: return (const void *)&eif_tmpsite_shim_final;
#ifdef EIF_TMP_OBSERVE
    case EIF_TMPSITE_LOOKUP: return (const void *)&eif_tmpsite_shim_lookup;
#endif
    default: return NULL;
    }
}

static void eif_tmpsite_unset(void) { eif_tmpsite_base = 0; memset(eif_tmpsite_fn, 0, sizeof eif_tmpsite_fn); }

/* Nothing was ever published (or restoration of every window is verified under the hold): the metadata may go. */
static void eif_tmpsite_release(EifTmpSiteInstall *s, const EifTmpInstallOps *ops)
{
    if (s->registered && ops && ops->unregister_unwind) ops->unregister_unwind(ops->ctx, s->unwind_table);
    s->registered = 0;
    eif_tmpsite_unset();
}

/* Relay: 2E FF 25 00000000, then the 8-byte shim address at +7, then CC. The jump preserves every register and flag. The 2E (cs) prefix has
 * no effect in 64-bit mode; it exists because Windows' unwinder treats the plain FF 25 / F2 / REX.W forms as an epilogue tail jump and
 * would then skip the frame (see host/unwind/test_relay_prefix.c). 3E (notrack) is deliberately NOT used: it would relax indirect-branch tracking. */
static void eif_tmpsite_relay_bytes(uint8_t code[16], uint64_t target)
{
    static const uint8_t head[7] = {0x2E, 0xFF, 0x25, 0, 0, 0, 0};
    memcpy(code, head, 7); memcpy(code + 7, &target, 8); code[15] = 0xCC;
}

static EifTmpSiteResult eif_tmpsite_fail(EifTmpSiteInstall *s, EifTmpSiteWhy why, unsigned site)
{
    s->result = EIF_TMPSITE_REFUSED; s->why = why; s->failed_site = site;
    return s->result;
}

static EifTmpSiteResult eif_tmpsite_install(EifTmpSiteInstall *s, uintptr_t game, size_t game_size,
                                            const EifTmpInstallOps *ops, const EifTmpSiteEntries *entries)
{
    unsigned i, written = 0, touched = 0;   /* touched: bit per raw window whose write was attempted (rollback restores exactly those) */
    int paused = 0;
    uint8_t expected[EIF_TMPSITE_COUNT][16];
    if (!s || InterlockedCompareExchange(&s->claimed, 1, 0) != 0) return EIF_TMPSITE_REFUSED;
    s->result = EIF_TMPSITE_REFUSED; s->why = EIF_TMPSITE_WHY_NONE; s->failed_site = 0; s->written = s->rolled_back = 0;
    s->planned = EIF_TMPSITE_RAW_COUNT; s->managed_mask = EIF_TMPSITE_MANAGED_MASK;
    if (!game || !ops || !ops->alloc_near || !ops->write || !entries || !entries->fresh || !entries->existing ||
        !ops->pin || !ops->register_unwind || !ops->unregister_unwind || !entries->spawn || !entries->handoff || !entries->admitted || !entries->resource
#ifdef EIF_TMP_OBSERVE
        || !entries->observe_lookup || !entries->observe_spawn
#endif
        )
        return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_ARGUMENT, 0);
    /* (1) every window must still be the pinned stock bytes, inside the image, and the shim must exist */
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i) {
        const EifTmpSite *t = &eif_tmp_sites[i];
        if (EIF_TMPSITE_IS_MANAGED(i)) continue;
        if (t->length < 5u || t->length > 16u || (size_t)t->rva + t->length > game_size || !eif_tmpsite_shim_of(t->id))
            return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_IMAGE, i);
        if (!eif_tmpsite_hex(t->expected_hex, expected[i], t->length) || !eif_tmpsite_equal(game + t->rva, expected[i], t->length))
            return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_BYTES, i);
    }
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i)   /* then the stock frame description the shims' unwind records rely on */
        if (!EIF_TMPSITE_IS_MANAGED(i) && !eif_tmpsite_unwind_ok(game, game_size, eif_tmp_sites[i].rva, eif_tmp_unwind_pins[i])) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_UNWIND, i);
    for (i = 0; i < sizeof eif_tmp_gs_code_pins / sizeof eif_tmp_gs_code_pins[0]; ++i) {   /* the stock handler the delegate calls */
        uint8_t want[128];
        const uint32_t n = eif_tmp_gs_code_pins[i].length;
        if (n > sizeof want || (size_t)eif_tmp_gs_code_pins[i].rva + n > game_size || !eif_tmpsite_hex(eif_tmp_gs_code_pins[i].hex, want, n) ||
            !eif_tmpsite_equal(game + eif_tmp_gs_code_pins[i].rva, want, n)) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_HANDLER, i);
    }
    /* The shims, callbacks and handler live in the provider image: pin it before anything can reach them. Refuse when that cannot be guaranteed. */
    if (!ops->pin(ops->ctx)) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_OWNER, 0);
    /* (2) one relay per site within rel32 reach of its window; the relay is the only absolute jump */
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i) {
        const EifTmpSite *t = &eif_tmp_sites[i];
        int64_t d;
        void *r;
        if (EIF_TMPSITE_IS_MANAGED(i)) { s->relay[i] = 0; continue; }
        r = ops->alloc_near(ops->ctx, game + t->rva, 16u);
        if (!r) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_RELAY, i);
        s->relay[i] = (uintptr_t)r;
        d = (int64_t)s->relay[i] - (int64_t)(game + t->rva + 5u);
        if (d > INT32_MAX || d < INT32_MIN) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_REACH, i);
    }
    /* (2b) relay metadata beside the relays: [handler thunk][sorted RUNTIME_FUNCTION table][one UNWIND_INFO per relay]. One registration base. */
    {
        uint8_t meta[3072];
        size_t at = 16u + 12u * EIF_TMPSITE_RAW_COUNT, size;
        uintptr_t lo = 0, hi = 0, mem, base;
        uint32_t order[EIF_TMPSITE_COUNT], xrva[EIF_TMPSITE_COUNT];
        unsigned a, b, n = 0;
        for (i = 0; i < EIF_TMPSITE_COUNT; ++i) {          /* raw plan only; managed windows have no relay */
            if (EIF_TMPSITE_IS_MANAGED(i)) continue;
            if (!n || s->relay[i] < lo) lo = s->relay[i];
            if (!n || s->relay[i] + 16u > hi) hi = s->relay[i] + 16u;
            order[n++] = i;
        }
        if (n != EIF_TMPSITE_RAW_COUNT) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_ARGUMENT, 0);
        at = (at + 7u) & ~(size_t)7u;
        for (a = 0; a < n; ++a) {                          /* sizes first, then one allocation */
            i = order[a];
            at = (at + 3u) & ~(size_t)3u; xrva[i] = (uint32_t)at;
            at += eif_tmp_relay_unwind[i].length + (eif_tmp_relay_unwind[i].has_handler ? 16u : 0u);
        }
        size = at;
        if (size > sizeof meta) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_RELAY, 0);
        mem = (uintptr_t)ops->alloc_near(ops->ctx, game + eif_tmp_sites[order[0]].rva, size);
        if (!mem) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_RELAY, 0);
        base = mem < lo ? mem : lo;
        if (mem + size > hi) hi = mem + size;
        if (hi - base > 0x10000000u) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_REACH, 0);
        memset(meta, 0xCC, sizeof meta);
        { uint64_t target = (uint64_t)(uintptr_t)&eif_tmpsite_gs_delegate; eif_tmpsite_relay_bytes(meta, target); }
        for (a = 1; a < n; ++a) for (b = a; b > 0 && s->relay[order[b]] < s->relay[order[b - 1]]; --b) { uint32_t x = order[b]; order[b] = order[b - 1]; order[b - 1] = x; }
        for (a = 0; a < n; ++a) {
            uint32_t k = order[a], rec[3];
            rec[0] = (uint32_t)(s->relay[k] - base); rec[1] = rec[0] + 16u; rec[2] = (uint32_t)(mem + xrva[k] - base);
            memcpy(meta + 16u + 12u * a, rec, 12);
        }
        for (a = 0; a < n; ++a) {
            const EifTmpRelayUnwind *u;
            i = order[a];
            u = &eif_tmp_relay_unwind[i];
            memcpy(meta + xrva[i], u->bytes, u->length);
            if (u->has_handler) {
                uint32_t h[4]; h[0] = (uint32_t)(mem - base); memcpy(h + 1, u->tuple, 12);
                memcpy(meta + xrva[i] + u->length, h, 16);
            }
        }
        if (!ops->write(ops->ctx, mem, meta, size)) return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_WRITE, 0);
        s->unwind_table = (void *)(mem + 16u); s->slab_base = base;
    }
    /* dormant until patched: set the base and entries first */
    eif_tmpsite_base = (uint64_t)game;
    eif_tmpsite_fn[0] = (uint64_t)(uintptr_t)entries->fresh;
    eif_tmpsite_fn[1] = (uint64_t)(uintptr_t)entries->existing;
    eif_tmpsite_fn[2] = (uint64_t)(uintptr_t)entries->spawn;
    eif_tmpsite_fn[3] = (uint64_t)(uintptr_t)entries->handoff;
    eif_tmpsite_fn[4] = (uint64_t)(uintptr_t)entries->consumer_incoming;   /* EIF-SAMPLES-022: no window reaches these two shims any more; the slots are */
    eif_tmpsite_fn[5] = (uint64_t)(uintptr_t)entries->consumer_final;      /* kept (NULL allowed) so the generated shim table stays index-stable */
    eif_tmpsite_fn[6] = (uint64_t)(uintptr_t)entries->admitted;
    eif_tmpsite_fn[7] = (uint64_t)(uintptr_t)entries->resource;
#ifdef EIF_TMP_OBSERVE
    eif_tmpsite_fn[8] = (uint64_t)(uintptr_t)entries->observe_lookup;
    eif_tmpsite_fn[9] = (uint64_t)(uintptr_t)entries->observe_spawn;
#endif
    /* (3) relays are written before anything is held: nothing jumps to them yet */
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i) {
        uint8_t code[16];
        if (EIF_TMPSITE_IS_MANAGED(i)) continue;
        eif_tmpsite_relay_bytes(code, (uint64_t)(uintptr_t)eif_tmpsite_shim_of(eif_tmp_sites[i].id));
        if (!ops->write(ops->ctx, s->relay[i], code, 16u)) { eif_tmpsite_unset(); return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_WRITE, i); }
    }
    if (ops->seal && !ops->seal(ops->ctx)) { eif_tmpsite_unset(); return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_RELAY, 0); }
    /* The relay records must be registered BEFORE any window can reach a relay; a failed registration refuses the whole transaction. */
    if (!ops->register_unwind(ops->ctx, s->slab_base, s->unwind_table, EIF_TMPSITE_RAW_COUNT)) { eif_tmpsite_unset(); return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_REGISTER, 0); }
    s->registered = 1;
    if (ops->pause && !ops->pause(ops->ctx)) { eif_tmpsite_release(s, ops); return eif_tmpsite_fail(s, EIF_TMPSITE_WHY_HOLD, 0); }
    paused = 1;
    if (ops->resident && ops->resident(ops->ctx, game)) { s->why = EIF_TMPSITE_WHY_RESIDENT; goto abandon; }
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i)   /* re-read under the hold: nothing may have changed since step 1 */
        if (!EIF_TMPSITE_IS_MANAGED(i) && !eif_tmpsite_equal(game + eif_tmp_sites[i].rva, expected[i], eif_tmp_sites[i].length)) { s->why = EIF_TMPSITE_WHY_CHANGED; s->failed_site = i; goto abandon; }
    /* (4) the windows */
    for (i = 0; i < EIF_TMPSITE_COUNT; ++i) {
        const EifTmpSite *t = &eif_tmp_sites[i];
        uint8_t patch[16];
        int32_t rel;
        if (EIF_TMPSITE_IS_MANAGED(i)) continue;
        rel = (int32_t)((int64_t)s->relay[i] - (int64_t)(game + t->rva + 5u));
        memcpy(s->saved[i], expected[i], t->length);
        memset(patch, 0x90, sizeof patch);
        patch[0] = 0xE9;
        memcpy(patch + 1, &rel, 4);
        touched |= 1u << i;   /* a faulting write may leave some bytes: rollback restores this window too */
        if (!ops->write(ops->ctx, game + t->rva, patch, t->length)) { s->why = EIF_TMPSITE_WHY_WRITE; s->failed_site = i; goto rollback; }
        ++written; s->written = written;
    }
    if (paused && ops->resume) ops->resume(ops->ctx);
    s->result = EIF_TMPSITE_APPLIED;
    return s->result;
abandon:
    eif_tmpsite_release(s, ops);   /* no window was written: nothing can reach a relay */
    if (paused && ops->resume) ops->resume(ops->ctx);
    s->result = EIF_TMPSITE_REFUSED;
    return s->result;
rollback:
    {   /* put back everything including the failed window (a fault may leave some of its bytes written), then re-read all */
        int bad = 0;
        unsigned j;
        for (j = 0; j < EIF_TMPSITE_COUNT; ++j) {
            if (!(touched & (1u << j))) continue;
            if (!ops->write(ops->ctx, game + eif_tmp_sites[j].rva, expected[j], eif_tmp_sites[j].length)) bad = 1;
            else ++s->rolled_back;
        }
        for (j = 0; j < EIF_TMPSITE_COUNT; ++j)
            if (!EIF_TMPSITE_IS_MANAGED(j) && !eif_tmpsite_equal(game + eif_tmp_sites[j].rva, expected[j], eif_tmp_sites[j].length)) bad = 1;
        if (bad) s->retained = 1;     /* a patched window may still reach a relay: keep relays, table, handler thunk, base and callbacks (the image is pinned) */
        else eif_tmpsite_release(s, ops);   /* every window re-read equal under the hold: nothing ever ran through a relay */
        if (paused && ops->resume) ops->resume(ops->ctx);
        s->result = bad ? EIF_TMPSITE_UNCERTAIN : EIF_TMPSITE_REFUSED;
        if (bad) s->why = EIF_TMPSITE_WHY_ROLLBACK;
        return s->result;
    }
}
#endif
