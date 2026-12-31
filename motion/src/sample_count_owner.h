#ifndef SAMPLE_COUNT_OWNER_H
#define SAMPLE_COUNT_OWNER_H

/* game build 25480438. Owner map: stock Throw A99574..A99670 and Drop
 * 11ABB0A..11ABBE4. Count row: stock 9D44D0/9D48E0 and 0.3.2 observer.
 * These are guarded observations. Saved addresses are compared as identities. */
#define RVA_OWNER_ROOT 0x3326D20u
#define RVA_OWNER_NONE 0x3483C20u
#define RVA_NETWORK_ENTITY 0xFD9BA0u
#define RVA_NETWORK_NONE 0x348456Cu
#define RVA_COUNT_ROOT 0x33269A8u
#define RVA_COUNT_NONE 0x3483C34u

typedef uint32_t *(*NetworkEntityFn)(uint32_t *out, uint32_t link);
typedef struct { uintptr_t buckets; uint32_t slots, empty, multiplier; } KeyMap;
typedef struct { uint32_t key, index; } KeyBucket;
typedef struct { uintptr_t root; uint32_t index, link, key; } CountOwner;
typedef struct { uintptr_t root, descriptor, words; uint32_t index; } CountRow;
typedef enum { COUNT_UNAVAILABLE, COUNT_MISSING, COUNT_STALE, COUNT_ZERO, COUNT_POSITIVE } CountState;

static int count_read(uintptr_t base, size_t offset, void *out, size_t bytes)
{
    return base && offset <= UINTPTR_MAX - base && bytes <= UINTPTR_MAX - (base + offset) &&
           g_api->read(base + offset, out, bytes) == 0;
}

static int same_map(const KeyMap *a, const KeyMap *b)
{
    return a->buckets == b->buckets && a->slots == b->slots &&
           a->empty == b->empty && a->multiplier == b->multiplier;
}

/* Return the first matching or terminating bucket using stock's 32-bit
 * arithmetic. The probe cap is a refusal bound, as in the live observer. */
static int key_bucket(const KeyMap *map, uint32_t key, size_t *offset, KeyBucket *bucket)
{
    if (!map->slots || (map->slots & (map->slots - 1)) || !map->multiplier || key == map->empty) return 0;
    for (uint32_t i = 0; i < map->slots && i < 4096; ++i) {
        *offset = (size_t)((key * map->multiplier + i) & (map->slots - 1)) * sizeof *bucket;
        if (!count_read(map->buckets, *offset, bucket, sizeof *bucket)) return 0;
        if (bucket->key == key || bucket->key == map->empty) return 1;
    }
    return 0;
}

static int same_bucket(const KeyBucket *a, const KeyBucket *b)
{
    return a->key == b->key && a->index == b->index;
}

static int resolve_count_owner(uint32_t actor, CountOwner *out)
{
    uintptr_t root, root_again;
    KeyMap map, map_again;
    KeyBucket bucket, bucket_again;
    size_t offset, link_offset;
    uint32_t actor_none, entity_none, network_none, link, link_again, key;
    if (!count_read(g_game, RVA_OWNER_NONE, &actor_none, sizeof actor_none) || actor == actor_none ||
        !count_read(g_game, RVA_COUNT_NONE, &entity_none, sizeof entity_none) ||
        !count_read(g_game, RVA_NETWORK_NONE, &network_none, sizeof network_none) ||
        !count_read(g_game, RVA_OWNER_ROOT, &root, sizeof root) ||
        !count_read(root, 0xf8, &map, offsetof(KeyMap, multiplier) + sizeof map.multiplier) ||
        !key_bucket(&map, actor, &offset, &bucket) || bucket.key != actor || bucket.index >= 8)
        return 0;

    /* Eight 0x78-byte records at +0x547830, ending at the inline
     * buckets of the next map (+0x547bf0). The link is record +0x68. */
#ifdef MOTION_JOINED_SAMPLES_TRIAL
    uint8_t instruction[30], closing[30];
    uint32_t displacement;
    if (!g_api->read_code || g_api->read_code(g_game + 0x11ABBCBu, instruction, sizeof instruction) ||
        !joined_samples_count_offset(instruction, &displacement))
        return 0;
    link_offset = (size_t)displacement + (size_t)bucket.index * 0x78;
#else
    link_offset = 0x547898 + (size_t)bucket.index * 0x78;
#endif
    if (!count_read(root, link_offset, &link, sizeof link) || link == 0x7fff) return 0;
    key = entity_none;
    __try {
        if (((NetworkEntityFn)STOCK_AT(RVA_NETWORK_ENTITY))(&key, link) != &key) return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }

    if (key == entity_none || key == network_none || key == UINT32_MAX ||
        !count_read(root, link_offset, &link_again, sizeof link_again) || link_again != link ||
        !count_read(map.buckets, offset, &bucket_again, sizeof bucket_again) || !same_bucket(&bucket, &bucket_again) ||
        !count_read(root, 0xf8, &map_again, offsetof(KeyMap, multiplier) + sizeof map_again.multiplier) ||
        !same_map(&map, &map_again) ||
        !count_read(g_game, RVA_OWNER_ROOT, &root_again, sizeof root_again) || root != root_again)
        return 0;
#ifdef MOTION_JOINED_SAMPLES_TRIAL
    if (g_api->read_code(g_game + 0x11ABBCBu, closing, sizeof closing) ||
        memcmp(instruction, closing, sizeof instruction))
        return 0;
#endif
    *out = (CountOwner){root, bucket.index, link, key};
    return 1;
}

static int same_owner(const CountOwner *a, const CountOwner *b)
{
    return a->root == b->root && a->index == b->index && a->link == b->link && a->key == b->key;
}

static CountState count_row(uint32_t key, CountRow *row, uint64_t *sum)
{
    struct {
        uint32_t capacity, reserved, total, active;
        uintptr_t auxiliary;
        KeyMap map;
        uintptr_t descriptors, cache, rows;
    } manager, again;
    KeyBucket bucket, bucket_again;
    uintptr_t root, root_again, descriptor, descriptor_again;
    uint32_t none, associated, associated_again, words[8], words_again[8];
    uint8_t flags, flags_again;
    size_t offset, row_offset;

    *sum = 0;
    if (!count_read(g_game, RVA_COUNT_NONE, &none, sizeof none) || key == none ||
        !count_read(g_game, RVA_COUNT_ROOT, &root, sizeof root) ||
        !count_read(root, 0, &manager, sizeof manager) ||
        !key_bucket(&manager.map, key, &offset, &bucket)) return COUNT_UNAVAILABLE;
    if (bucket.key != key || bucket.index == UINT32_MAX) return COUNT_MISSING;
#ifdef MOTION_JOINED_SAMPLES_TRIAL
    /* Stock add appends inactive descriptors to total. Only the active
     * prefix has live count rows (52FBC0, 52FC40). */
    if (manager.active > manager.total || manager.total > manager.capacity)
        return COUNT_STALE;
#else
    if (!manager.total || manager.total > manager.active || manager.active > manager.capacity)
        return COUNT_STALE;
#endif
    if (bucket.index >= manager.active || !manager.rows ||
        !count_read(manager.descriptors, (size_t)bucket.index * 8, &descriptor, sizeof descriptor) ||
        !count_read(descriptor, 8, &associated, sizeof associated) || associated != key ||
        !count_read(descriptor, 0x14, &flags, sizeof flags) || !(flags & 1))
        return COUNT_STALE;

    row_offset = (size_t)bucket.index * 0x4c + 4;
    if (!count_read(manager.rows, row_offset, words, sizeof words) ||
        !count_read(manager.rows, row_offset, words_again, sizeof words_again) ||
        !count_read(descriptor, 8, &associated_again, sizeof associated_again) ||
        !count_read(descriptor, 0x14, &flags_again, sizeof flags_again) ||
        !count_read(manager.descriptors, (size_t)bucket.index * 8, &descriptor_again, sizeof descriptor_again) ||
        !count_read(manager.map.buckets, offset, &bucket_again, sizeof bucket_again) ||
        !count_read(root, 0, &again, sizeof again) ||
        !count_read(g_game, RVA_COUNT_ROOT, &root_again, sizeof root_again)) return COUNT_UNAVAILABLE;
    if (root != root_again || memcmp(&manager, &again, sizeof manager) ||
        !same_bucket(&bucket, &bucket_again) || descriptor != descriptor_again ||
        associated != associated_again || flags != flags_again || memcmp(words, words_again, sizeof words))
        return COUNT_STALE;

    *row = (CountRow){root, descriptor, manager.rows + row_offset, bucket.index};
    for (unsigned i = 0; i < 8; ++i) *sum += words[i];
    return *sum ? COUNT_POSITIVE : COUNT_ZERO;
}

static int same_row(const CountRow *a, const CountRow *b)
{
    return a->root == b->root && a->descriptor == b->descriptor && a->words == b->words && a->index == b->index;
}

static const char *count_state_name(CountState state)
{
    static const char *const names[] = {"count_unavailable", "count_missing", "count_stale", "no_samples", "positive"};
    return names[state];
}
#endif
