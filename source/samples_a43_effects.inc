/* Private research observer. Effect manager memory is read only. */
typedef struct {
    uintptr_t buckets, descriptors, state;
    uint32_t capacity, slots, empty_key, multiplier;
} EffectMapView;

static int effect_map_slot(const EffectMapView* v, uint32_t key, uint32_t probe, uint32_t* slot)
{
    if (!v->slots || v->slots > (1u << 20) || (v->slots & (v->slots - 1)) ||
        !v->buckets || key == v->empty_key || probe >= v->slots || probe >= 256) return 0;
    *slot = (key * v->multiplier + probe) & (v->slots - 1);
    return 1;
}

static int effect_span(uintptr_t base, size_t index, size_t stride, uintptr_t* at)
{
    if (!base || !stride || stride > UINTPTR_MAX - base ||
        index > (UINTPTR_MAX - base - stride) / stride) return 0;
    *at = base + index * stride;
    return 1;
}

static int effect_read(uintptr_t at, void* out, unsigned size)
{
    return at && size <= UINTPTR_MAX - at && pair_tmp_read(NULL, at, out, size);
}

static int effect_map(uintptr_t manager, EffectMapView* v)
{
    unsigned char header[0x50];
    if (!effect_read(manager, header, sizeof header)) return 0;
    memset(v, 0, sizeof *v);
    memcpy(&v->capacity, header, 4);
    memcpy(&v->buckets, header + 0x20, 8);
    memcpy(&v->slots, header + 0x28, 4);
    memcpy(&v->empty_key, header + 0x2c, 4);
    memcpy(&v->multiplier, header + 0x30, 4);
    memcpy(&v->descriptors, header + 0x38, 8);
    memcpy(&v->state, header + 0x48, 8);
    return 1;
}

static uintptr_t effect_manager(void)
{
    uintptr_t manager = 0, cell = 0;
    if (effect_span(cand_session.runtime.platform.game, 0x3326570u, 1, &cell))
        effect_read(cell, &manager, sizeof manager);
    return manager;
}

/* 1 = exact row, 0 = absent, -1 = refused. */
static int effect_lookup(uintptr_t manager, uint32_t key, uintptr_t descriptor, uint32_t* index)
{
    EffectMapView open, close;
    uintptr_t at, stored, bucket_at, descriptor_at;
    uint32_t slot, pair[2], closing[2];
    unsigned char row[0x218];
    if (!manager || effect_manager() != manager || !effect_map(manager, &open)) return -1;
    for (uint32_t probe = 0; effect_map_slot(&open, key, probe, &slot); ++probe) {
        if (!effect_span(open.buckets, slot, sizeof pair, &bucket_at) ||
            !effect_read(bucket_at, pair, sizeof pair)) return -1;
        if (pair[0] != key && pair[0] != open.empty_key) continue;
        if (!effect_map(manager, &close) || memcmp(&open, &close, sizeof open) ||
            effect_manager() != manager || !effect_read(bucket_at, closing, sizeof closing) ||
            memcmp(pair, closing, sizeof pair)) return -1;
        if (pair[0] == open.empty_key) return 0;
        if (pair[1] >= open.capacity || pair[1] == UINT32_MAX ||
            !effect_span(open.descriptors, pair[1], sizeof stored, &descriptor_at) ||
            !effect_read(descriptor_at, &stored, sizeof stored) || stored != descriptor ||
            !effect_span(open.state, pair[1], sizeof row, &at) ||
            !effect_read(at, row, sizeof row) ||
            !effect_map(manager, &close) || memcmp(&open, &close, sizeof open) ||
            effect_manager() != manager || !effect_read(bucket_at, closing, sizeof closing) ||
            memcmp(pair, closing, sizeof pair) || !effect_read(descriptor_at, &stored, sizeof stored) ||
            stored != descriptor) return -1;
        *index = pair[1];
        return 1;
    }
    return -1;
}

