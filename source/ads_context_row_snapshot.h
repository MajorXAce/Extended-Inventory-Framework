/* Read-only diagnostic context-row snapshot. Caller proves and closes current
 * owner/session/thread/code context. Stable bytes are not atomic or main-view proof.
 * The count/index check is diagnostic only; no allocation/generation inferred. */

#ifndef EIF_ADS_CONTEXT_ROW_H
#define EIF_ADS_CONTEXT_ROW_H
#include <stdint.h>
#include <string.h>
enum { ACR_READS_PER_PASS = 8, ACR_MAX_READS = 16, ACR_BYTES_PER_PASS = 112, ACR_MAX_BYTES = 224 };
enum { ACR_ARGUMENT, ACR_READ_FAILED, ACR_LAYOUT, ACR_INDEX, ACR_CHANGED, ACR_OK };
typedef struct AcrIo { void* user; int (*read)(void*, uint64_t, void*, unsigned); } AcrIo;
typedef struct AcrBudget { unsigned calls, bytes, reason; } AcrBudget;
typedef struct AcrPass {
    uint64_t context, structure, rows, manager, stamp; int32_t index; uint32_t count; unsigned char row[64];
} AcrPass;
typedef struct AdsContextRow {
    uint64_t controller, context, structure, rows, manager, stamp_bits; /* raw values, no interpretation of the stamp */
    int32_t row_index; uint32_t row_count; unsigned char row[64];
    uint32_t row_nonfinite_lanes; /* diagnostic flag only: the row is kept raw */
    uint32_t valid;
} AdsContextRow;
static inline int acr_address(uint64_t p, uint64_t n) { return n && p >= 65536 && p <= UINT64_C(0x7fffffffffff) - n; }
static inline int acr_read(const AcrIo* io, AcrBudget* b, uint64_t at, void* out, unsigned n)
{
    if (!acr_address(at, n) || n > 64 || b->calls >= ACR_MAX_READS || b->bytes > ACR_MAX_BYTES || n > ACR_MAX_BYTES - b->bytes) { b->reason = ACR_LAYOUT; return 0; }
    ++b->calls; b->bytes += n; /* a failed or partial provider read costs its whole request */
    if (!io->read(io->user, at, out, n)) { b->reason = ACR_READ_FAILED; return 0; }
    return 1;
}
static inline int acr_pass(const AcrIo* io, AcrBudget* b, uint64_t exe, uint64_t controller, AcrPass* p)
{
    uint64_t row_at;
    if (!acr_read(io, b, controller, &p->context, 8)) return 0;
    if (p->context & 7 || !acr_address(p->context, 0x28)) { b->reason = ACR_LAYOUT; return 0; }
    if (!acr_read(io, b, p->context + 0x18, &p->structure, 8) || !acr_read(io, b, p->context + 0x20, &p->index, 4)) return 0;
    if (p->structure & 7 || !acr_address(p->structure, 0x30)) { b->reason = ACR_LAYOUT; return 0; }
    if (!acr_read(io, b, p->structure + 0x10, &p->count, 4) || !acr_read(io, b, p->structure + 0x28, &p->rows, 8)) return 0;
    if (!p->count || p->index < 0 || (uint32_t)p->index >= p->count) { b->reason = ACR_INDEX; return 0; }
    row_at = p->rows + (uint64_t)(uint32_t)p->index * 64u;
    if (!acr_address(p->rows, (uint64_t)(uint32_t)p->index * 64u + 64u)) { b->reason = ACR_LAYOUT; return 0; }
    if (!acr_read(io, b, row_at, p->row, 64)) return 0;
    if (!acr_read(io, b, exe + 0x1a10208, &p->manager, 8)) return 0;
    if (p->manager & 7 || !acr_address(p->manager, 0x558)) { b->reason = ACR_LAYOUT; return 0; }
    return acr_read(io, b, p->manager + 0x550, &p->stamp, 8);
}
static inline int ads_context_row_snapshot(const AcrIo* io, unsigned authorized, uint64_t exe, uint64_t controller, AdsContextRow* out, AcrBudget* b)
{
    AcrPass a, c; unsigned i;
    memset(&a, 0, sizeof a); memset(&c, 0, sizeof c);
    if (out) memset(out, 0, sizeof *out);
    if (!b) return 0;
    *b = (AcrBudget){0};
    if (!out || authorized != 1 || !io || !io->read || !acr_address(exe, 0x1a10210) || (controller & 7) || !acr_address(controller, 8)) return 0;
    if (!acr_pass(io, b, exe, controller, &a) || !acr_pass(io, b, exe, controller, &c)) return 0;
    b->reason = ACR_CHANGED;
    if (a.context != c.context || a.structure != c.structure || a.index != c.index || a.count != c.count || a.rows != c.rows ||
        a.manager != c.manager || a.stamp != c.stamp || memcmp(a.row, c.row, 64)) return 0;
    out->controller = controller; out->context = a.context; out->structure = a.structure; out->rows = a.rows; out->manager = a.manager; out->stamp_bits = a.stamp;
    out->row_index = a.index; out->row_count = a.count; memcpy(out->row, a.row, 64);
    for (i = 0; i < 16; ++i) { uint32_t bits; memcpy(&bits, a.row + i * 4, 4); if ((bits & 0x7f800000u) == 0x7f800000u) ++out->row_nonfinite_lanes; }
    out->valid = 1; b->reason = ACR_OK;
    return 1;
}
#endif
