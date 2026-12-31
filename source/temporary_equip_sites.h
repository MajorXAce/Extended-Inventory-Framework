#ifndef EIF_TEMPORARY_EQUIP_SITES_H
#define EIF_TEMPORARY_EQUIP_SITES_H
/* Pinned patch windows for the create-on-equip path (game RVA, image SHA-256 e38be504...). Data only: nothing here
 * writes memory or calls native code. Every window starts and ends on an instruction boundary of the retained image
 * (checked by verify_sites.py with Capstone). `resume` is where the displaced instructions end. A site is only
 * installed together with all the others (all-or-none) and only after every window matches byte for byte. */
#include <stdint.h>

typedef enum {
    EIF_TMPSITE_FRESH,       /* A93949: before the request-selector store at A9394C; decline -> A93957, consume -> A93955 */
    EIF_TMPSITE_EXISTING,    /* A954A5: before the existing-record A94340 call; decline -> A954AF, consume -> A954AD    */
    EIF_TMPSITE_SPAWN,       /* A94C57: EAX = allocated full key, RDI = stock resource; shim picks R8 and records both   */
    EIF_TMPSITE_HANDOFF,     /* A94C69: after FDC140 returned; EBX = member key, [R13+8] = owner key; shim binds        */
    EIF_TMPSITE_INCOMING,    /* 9AAC33: incoming apply, EBP = selector, RDX = row, row+0x10 = held slot                 */
    EIF_TMPSITE_EVENT,       /* 9AACBC: stock event emission; a selector above 6 must skip it (9AAE35 resume), 1..6 unchanged */
    EIF_TMPSITE_RESOURCE,    /* A94AF6: movabs rdi,<stock selector-5 resource id>; the shim chooses RDI for every later use in the frame */
    EIF_TMPSITE_DONOR,       /* A94784: cmp eax,5 / jne A94C8B; an admitted private selector enters the selector-5 creation frame at A9478D */
    EIF_TMPSITE_FINAL,       /* A94D62: final selected-member resolution, EAX = selector-1 class, request+0x14 selector  */
#ifdef EIF_TMP_OBSERVE
    EIF_TMPSITE_LOOKUP,      /* A94B14: PASSIVE. call 508E90 runs once through the shim; the unchanged result is reported (observer builds only) */
#endif
    EIF_TMPSITE_COUNT
} EifTmpSiteId;

typedef struct {
    EifTmpSiteId id;
    uint32_t rva, length, resume;
    const char *expected_hex;      /* the exact retained bytes of the window */
    int rip_relative_displaced;    /* 1 when a displaced instruction needs its displacement re-based */
} EifTmpSite;

static const EifTmpSite eif_tmp_sites[EIF_TMPSITE_COUNT] = {
    {EIF_TMPSITE_FRESH,    0xA93949u, 12u, 0xA93955u, "498bcf45894714e8eb090000", 1},  /* displaced call A94340 is rel32 */
    {EIF_TMPSITE_EXISTING, 0xA954A5u,  8u, 0xA954ADu, "498bcfe893eeffff",           1},
    {EIF_TMPSITE_SPAWN,    0xA94C57u,  5u, 0xA94C5Cu, "4c8bc78bd0",                 0},
    {EIF_TMPSITE_HANDOFF,  0xA94C69u,  7u, 0xA94C70u, "418b5508448bc3",             0},
    {EIF_TMPSITE_INCOMING, 0x9AAC33u,  9u, 0x9AAC3Cu, "83f8050f872c030000",         1},  /* ja rel32 to VACANT 9AAF68 */
    {EIF_TMPSITE_EVENT,    0x9AACBCu,  9u, 0x9AACC5u, "8bcd488d053b5365ff",         1},  /* displaced lea rax,[rip+disp32] must be re-based */
    {EIF_TMPSITE_RESOURCE, 0xA94AF6u, 10u, 0xA94B00u, "48bf71f2515fca97f316",         0},
    {EIF_TMPSITE_DONOR,    0xA94784u,  9u, 0xA9478Du, "83f8050f85fe040000",         1},  /* jne rel32 to A94C8B */
    {EIF_TMPSITE_FINAL,    0xA94D62u,  5u, 0xA94D67u, "83f805772c",                 1}   /* ja rel8 to A94D93 */
#ifdef EIF_TMP_OBSERVE
  , {EIF_TMPSITE_LOOKUP,   0xA94B14u,  5u, 0xA94B19u, "e87743a7ff",                 1}   /* call rel32 to 508E90 */
#endif
};
/* EIF-SAMPLES-022: ownership split. INCOMING (9AAC33), EVENT (9AACBC) and FINAL (A94D62) overlap the pin spans of the existing managed provider hooks
 * XR_IN (9AAC2D, shares 9AAC33..9AAC3B), XR_LABEL (9AACBC, the same entry, shares 9AACBC..9AACC4) and XR_PENDING (A94D5B, shares A94D62..A94D66). Those
 * three transitions are routed by those bridges (pair_bridge_temporary), so these three windows are RETIRED from the raw write plan: never read for a
 * pin, never given a relay, never written, never rolled back. Their rows, shims and generated unwind records stay in the tables untouched (the tables are
 * generated and indexed by id; removing rows needs tools/gen_unwind.py, which is not in this packet). The other windows (and LOOKUP in observer builds)
 * have no entry or span collision with any of the 13 managed pins in extra_experiment_pins.h. */
#define EIF_TMPSITE_MANAGED_MASK ((1u << EIF_TMPSITE_INCOMING) | (1u << EIF_TMPSITE_EVENT) | (1u << EIF_TMPSITE_FINAL))
#define EIF_TMPSITE_IS_MANAGED(i) (((EIF_TMPSITE_MANAGED_MASK) >> (i)) & 1u)
#define EIF_TMPSITE_RAW_COUNT (EIF_TMPSITE_COUNT - 3)
#endif
