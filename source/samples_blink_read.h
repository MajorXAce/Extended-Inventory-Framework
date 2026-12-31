#ifndef EIF_SAMPLES_BLINK_READ_H
#define EIF_SAMPLES_BLINK_READ_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define BLINK_BUILD 25480438u
#define BLINK_RESOURCE UINT64_C(0xC142182EEBA6FC08)
#define BLINK_MAX_PROBES 64u
#define BLINK_MAX_ROWS 65536u

typedef enum {
    BL_NO_SCOPE, BL_WRONG_BUILD, BL_WRONG_PROP, BL_DUPLICATE, BL_RETIRED,
    BL_MANAGER_UNAVAILABLE, BL_READ_FAILED, BL_LAYOUT, BL_BUDGET, BL_ABSENT,
    BL_ROW_REUSED, BL_SCOPE_CHANGED, BL_PRESENT
} BlinkStatus;
typedef enum { BL_EQUIP, BL_WITHDRAW } BlinkEdge;

typedef struct {
    uint64_t sequence, session, actor_generation, member_generation, resource;
    uint32_t thread, actor, member;
} BlinkScope;

typedef struct {
    void *context;
    int (*current)(void *, const BlinkScope *, BlinkEdge);
    uint64_t (*manager)(void *); /* stock hf_global_AbilityManager in the joined scope */
    int (*read)(void *, uint64_t, void *, size_t); /* true only for a full read */
    uint32_t build; /* set only after build and saved byte pins pass */
} BlinkReader;

typedef struct {
    BlinkScope equip;
    int closed;
} BlinkEdges;

typedef struct {
    BlinkStatus status;
    uint32_t index, ability;
    unsigned active;
} BlinkSample;

typedef struct {
    uint64_t descriptors, rows, map, descriptor;
    uint32_t capacity, empty, multiplier, count, index, ability;
    unsigned active;
} BlinkRow;

static uint32_t blink_u32(const void *bytes)
{
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static uint64_t blink_u64(const void *bytes)
{
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static int blink_read(const BlinkReader *reader, uint64_t base, uint64_t offset,
                      void *out, size_t size)
{
    const uint64_t limit = UINT64_C(0x800000000000);
    if (base < 0x10000 || base >= limit || offset >= limit - base ||
        size > limit - base - offset)
        return 0;
    return reader->read(reader->context, base + offset, out, size);
}

static BlinkStatus blink_lookup(const BlinkReader *reader, uint64_t manager,
                                uint32_t key, BlinkRow *row)
{
    unsigned char header[0x34], pair[8], data[0x11], pointer[8], owner_key[4];
    uint32_t start;
    if (!blink_read(reader, manager, 0x0c, header, sizeof header))
        return BL_READ_FAILED;
    row->count = blink_u32(header);
    row->map = blink_u64(header + 0x0c);
    row->capacity = blink_u32(header + 0x14);
    row->empty = blink_u32(header + 0x18);
    row->multiplier = blink_u32(header + 0x1c);
    row->descriptors = blink_u64(header + 0x24);
    row->rows = blink_u64(header + 0x2c);
    if (!row->capacity)
        return row->count ? BL_LAYOUT : BL_ABSENT;
    if (row->capacity > BLINK_MAX_ROWS || row->count > row->capacity ||
        (row->capacity & (row->capacity - 1u)))
        return BL_LAYOUT;
    start = key * row->multiplier; /* native 32-bit wrap */
    for (uint32_t probe = 0; probe < row->capacity && probe < BLINK_MAX_PROBES; ++probe) {
        uint32_t slot = (start + probe) & (row->capacity - 1u);
        if (!blink_read(reader, row->map, (uint64_t)slot * 8, pair, sizeof pair))
            return BL_READ_FAILED;
        if (blink_u32(pair) != key) {
            if (blink_u32(pair) == row->empty)
                return BL_ABSENT;
            continue;
        }
        row->index = blink_u32(pair + 4);
        if (row->index >= row->count)
            return BL_ROW_REUSED;
        if (!blink_read(reader, row->descriptors, (uint64_t)row->index * 8,
                        pointer, sizeof pointer))
            return BL_READ_FAILED;
        row->descriptor = blink_u64(pointer);
        if (!blink_read(reader, row->descriptor, 8, owner_key, sizeof owner_key))
            return BL_READ_FAILED;
        if (blink_u32(owner_key) != key)
            return BL_ROW_REUSED;
        if (!blink_read(reader, row->rows, (uint64_t)row->index * 0xe0, data, sizeof data))
            return BL_READ_FAILED;
        row->ability = blink_u32(data);
        row->active = data[0x10];
        return BL_PRESENT;
    }
    return row->capacity <= BLINK_MAX_PROBES ? BL_ABSENT : BL_BUDGET;
}

static int blink_same_scope(BlinkScope a, BlinkScope b)
{
    return a.sequence == b.sequence && a.session == b.session &&
           a.actor_generation == b.actor_generation &&
           a.member_generation == b.member_generation && a.resource == b.resource &&
           a.thread == b.thread && a.actor == b.actor && a.member == b.member;
}

static int blink_same_row(BlinkRow a, BlinkRow b)
{
    return a.descriptors == b.descriptors && a.rows == b.rows && a.map == b.map &&
           a.descriptor == b.descriptor && a.capacity == b.capacity &&
           a.empty == b.empty && a.multiplier == b.multiplier && a.count == b.count &&
           a.index == b.index && a.ability == b.ability && a.active == b.active;
}

/* Call only from the existing owner-thread edge and log one returned status.
 * Withdrawal consumes the original ticket without looking up a retired entity.
 * This helper cannot publish a hold, look up a foreign entity, or start an ability. */
static BlinkSample blink_observe(const BlinkReader *reader, BlinkEdges *edges,
                                 BlinkScope scope, BlinkEdge edge)
{
    BlinkSample result = {BL_NO_SCOPE, UINT32_MAX, 0, 0};
    BlinkRow first = {0}, second = {0};
    BlinkStatus a, b;
    uint64_t manager;

    if (!reader || !edges || !reader->current || !reader->manager || !reader->read ||
        !scope.sequence || !scope.session || !scope.thread || !scope.actor ||
        !scope.member || /* Generation zero is valid when current() proves it. */
        scope.member == UINT32_MAX || scope.member == scope.actor ||
        (edge != BL_EQUIP && edge != BL_WITHDRAW))
        return result;
    if (reader->build != BLINK_BUILD) {
        result.status = BL_WRONG_BUILD;
        return result;
    }
    if (scope.resource != BLINK_RESOURCE) {
        result.status = BL_WRONG_PROP;
        return result;
    }
    if (!reader->current(reader->context, &scope, edge))
        return result;
    if (edge == BL_WITHDRAW) {
        if (!blink_same_scope(edges->equip, scope))
            return result;
        result.status = edges->closed ? BL_DUPLICATE : BL_RETIRED;
        edges->closed = 1;
        return result;
    }
    if (scope.sequence <= edges->equip.sequence) {
        result.status = BL_DUPLICATE;
        return result;
    }
    if (edges->equip.sequence && !edges->closed)
        return result;
    edges->equip = scope;
    edges->closed = 0;
    manager = reader->manager(reader->context);
    if (!manager) {
        result.status = BL_MANAGER_UNAVAILABLE;
        return result;
    }
    a = blink_lookup(reader, manager, scope.member, &first);
    if (a != BL_PRESENT && a != BL_ABSENT) {
        result.status = a;
        return result;
    }
    if (!reader->current(reader->context, &scope, edge) ||
        manager != reader->manager(reader->context)) {
        result.status = BL_SCOPE_CHANGED;
        return result;
    }
    b = blink_lookup(reader, manager, scope.member, &second);
    if (!reader->current(reader->context, &scope, edge) ||
        manager != reader->manager(reader->context)) {
        result.status = BL_SCOPE_CHANGED;
        return result;
    }
    if (b == BL_READ_FAILED || b == BL_BUDGET || b == BL_LAYOUT) {
        result.status = b;
        return result;
    }
    result.status = (a == b && blink_same_row(first, second)) ? a : BL_ROW_REUSED;
    if (result.status == BL_PRESENT) {
        result.index = second.index;
        result.ability = second.ability;
        result.active = second.active;
    }
    return result;
}
#endif
