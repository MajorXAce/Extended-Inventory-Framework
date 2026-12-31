/* HOST harness. The prototype is compiled in and loaded through a fake HellForge API over a buffer holding the pinned
 * game image. Real stock code that runs here: the descriptor lookup FD9D40, the sample sum 9D48E0, the launch-position
 * routine 6C5BC0 (with its collision ray result authored), network resolver FD9BA0, Drop 11AB970 and transfer 9D44D0.
 * Authored: throw A99540 (clears the hand, then calls real 6C5BC0), physics launch, entity spawn body, engine
 * pose getters, ray, notifications, post-transfer ability, key allocator and Throwable record. The spawn call is retargeted
 * by the real installer (thread holds, near relay, readback). SDK hooks are emulated as HellForge's loader keeps them
 * (mod-loader/hooks.c HookFirst and HookChainAdd): it remembers the ADDRESS of each hooker's original pointer and writes a
 * later joiner's detour through it. */
#include "hand_origin.c"
#include <stdlib.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d: %s\n%s", __LINE__, #x, logbuf); exit(1); } } while (0)

enum { PLAYER = 0x181, ITEM = 0x1b3, SMOKE = 0x1b4, BALL = 0x1b5, CONTAINER_KEY = 0x2a0,
       OWNER = 0x45010380, OTHER_OWNER = 0x72010545, LINK = 0x152, OTHER_LINK = 0x27c, PLAYER_INDEX = 5 };

typedef void (*LaunchPosFn)(void *manager, uint32_t item, const float *aim, float *direction, float strength,
                            uint32_t player, float max_reach, uint8_t flag);

static uint8_t *image, *entities, *components, *clean, *owner_map;
static uintptr_t count_descriptors[3];
static int transfer_notifications;
static void (*during_throw)(void);
static size_t image_bytes;
static char logbuf[65536];
static HfApi api;
static HfEventCallback loaded_cb;
static HfTickCallback tick_cb;
static int hooks_made, hooks_removed, fail_hook_at, key_is_down;
static const char *build_name = "25480438";
static uint32_t state_name = HF_STATE_NONE;
static void **saved_original[2]; /* A99540, 6C65F0 */
static void **saved_obs[2];      /* A93E90, A99180: the optional observer hooks */
static int request_calls, alt_calls;
static uint64_t request_args[4], alt_args[4];
static int64_t fake_ms;
static int64_t test_clock(void) { return fake_ms; }
static uint64_t stock_request(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { ++request_calls; request_args[0] = a; request_args[1] = b; request_args[2] = c; request_args[3] = d; return 0x5151; }
static uint64_t stock_alt(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { ++alt_calls; alt_args[0] = a; alt_args[1] = b; alt_args[2] = c; alt_args[3] = d; return 0x6262; }
static int late_throw_calls, late_launch_calls, late_spawn_calls;
static uint64_t (*late_throw_next)(uint64_t, uint64_t, uint64_t, uint64_t);
static uint64_t (*late_launch_next)(uint64_t, uint64_t, const float *, const float *, uint64_t);
static SpawnFn late_spawn_next;
static uint64_t spawn_stack_seen[2];

static float player_pose[16], held_pose[16], other_pose[16], ray_hit_distance;
static int throw_calls, launch_calls, spawn_calls, throw_skips_launch, throw_launches_twice, spawn_reenters;
static uint32_t held_slot, spawn_entity_seen;
static uint32_t hand_words[0x30 / 4], withdrawal_words[0x1d0 / 4];
static unsigned withdrawal_calls, withdrawal_index;
static uint64_t spawn_resource_seen, seen_launch_a5;
static float spawned_matrix[16];

static void f_log(HfMod *mod, const char *format, ...)
{
    size_t n = strlen(logbuf);
    va_list a;
    (void)mod;
    va_start(a, format);
    vsnprintf(logbuf + n, sizeof logbuf - n - 2, format, a);
    va_end(a);
    strcat_s(logbuf, sizeof logbuf, "\n");
}
static const char *f_build(void) { return build_name; }
static int f_on(HfMod *m, HfEvent e, HfEventCallback c, void *u) { (void)m; (void)u; if (e == HF_EVENT_GAME_LOADED) loaded_cb = c; return 0; }
static int f_tick(HfMod *m, HfTickCallback c, void *u) { (void)m; (void)u; tick_cb = c; return 1; }
static uintptr_t f_base(const char *name, size_t *size) { (void)name; if (size) *size = image_bytes; return (uintptr_t)image; }
static int f_matches(uintptr_t address, const char *pattern)
{
    const uint8_t *p = (const uint8_t *)address;
    while (*pattern) {
        char *end;
        if (*pattern == ' ') { ++pattern; continue; }
        if ((uint8_t)strtoul(pattern, &end, 16) != *p++) return 0;
        pattern = end;
    }
    return 1;
}
static void jump(uint32_t rva, void *to)
{
    uint8_t code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(code + 2, &to, 8);
    memcpy(image + rva, code, sizeof code);
    FlushInstructionCache(GetCurrentProcess(), image + rva, sizeof code);
}

static uint64_t stock_throw(uint64_t player, uint64_t item, uint64_t b3, uint64_t b4);
static uint64_t stock_launch(uint64_t m, uint64_t item, const float *p, const float *v, uint64_t a5)
{ (void)m; (void)item; (void)p; (void)v; ++launch_calls; seen_launch_a5 = a5; return 0; }

static uint32_t *counts_row(uint32_t index) { return (uint32_t *)(components + 0x10000 + index * 0x4C); }
static void add_entity(uint32_t key, uint32_t index, uint64_t resource, uint32_t unit);
static uint64_t stock_spawn(void *manager, uint32_t entity, uint64_t resource, const uint8_t *info, uint64_t s5, uint64_t s6)
{
    (void)manager;
    ++spawn_calls;
    spawn_stack_seen[0] = s5; spawn_stack_seen[1] = s6;
    spawn_entity_seen = entity;
    spawn_resource_seen = resource;
    if (entity == CONTAINER_KEY && resource == CONTAINER) add_entity(entity, 5, resource, 3);
    memcpy(spawned_matrix, info + 8, sizeof spawned_matrix);
    if (spawn_reenters) { /* a nested spawn of the same resource inside the drop keeps the stock pose */
        uint8_t other[0x60] = {0};
        float one = 7.0f;
        spawn_reenters = 0;
        memcpy(other + 8 + 48, &one, 4);
        on_spawn(manager, 0x999, CONTAINER, other, 0, 0); /* a second pass through the retargeted call */
        CHECK(spawned_matrix[12] == 7.0f);
        memcpy(spawned_matrix, info + 8, sizeof spawned_matrix);
        spawn_entity_seen = entity;
    }
    return 1;
}
static int f_hook(HfMod *mod, uintptr_t target, void *detour, void **original)
{
    const uint32_t rva = (uint32_t)(target - (uintptr_t)image);
    (void)mod;
    if (++hooks_made == fail_hook_at) return 1;
    if (rva == RVA_THROW) { *original = (void *)stock_throw; saved_original[0] = original; }
    else if (rva == RVA_LAUNCH) { jump(rva, detour); *original = (void *)stock_launch; saved_original[1] = original; }
    else if (rva == RVA_REQUEST) { *original = (void *)stock_request; saved_obs[0] = original; }
    else if (rva == RVA_ALT_RELEASE) { *original = (void *)stock_alt; saved_obs[1] = original; }
    else return 1; /* nothing else may be hooked, the global spawn entry least of all */
    return 0;
}
static int f_unhook(HfMod *mod, uintptr_t target) { (void)mod; (void)target; ++hooks_removed; return 0; }
static int f_read(uintptr_t at, void *out, size_t size)
{ SIZE_T n = 0; return ReadProcessMemory(GetCurrentProcess(), (void *)at, out, size, &n) && n == size ? 0 : 1; }
static int f_read_code(uintptr_t at, void *out, size_t size) { return f_read(at, out, size); }
static uint32_t f_state(HfMod *mod) { (void)mod; return state_name; }

/* Mods that join after ours: what HookChainAdd does to the hooker in front of them. */
static uint64_t late_throw(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { ++late_throw_calls; return late_throw_next(a, b, c, d); }
static uint64_t late_launch(uint64_t a, uint64_t b, const float *p, const float *v, uint64_t e)
{ ++late_launch_calls; return late_launch_next(a, b, p, v, e); }
static void join_late(void)
{
    *(void **)&late_throw_next = *saved_original[0]; *saved_original[0] = (void *)late_throw;
    *(void **)&late_launch_next = *saved_original[1]; *saved_original[1] = (void *)late_launch;
}
/* HellForge's lazy spawner hook on the global entry, which crashed the failed build's neighbourhood. */
static uint64_t late_spawn(void *m, uint32_t e, uint64_t r, const uint8_t *info, uint64_t s5, uint64_t s6)
{ ++late_spawn_calls; return late_spawn_next(m, e, r, info, s5, s6); }
static void join_spawner(void) { late_spawn_next = stock_spawn; jump(RVA_SPAWN, (void *)late_spawn); }

static const uint8_t *record_for_any(uint64_t resource) { static uint8_t record[0x168]; (void)resource; return record; }

static const float *unit_pose(uint32_t unit, int32_t node)
{ return node ? 0 : unit == 1 ? player_pose : unit == 2 ? held_pose : unit == 9 ? 0 : other_pose; }
static const float *unit_position(uint32_t unit, int32_t node) { return unit_pose(unit, node) + 12; }
static int ray(uint32_t world, const float *origin, const float *dir, float length, int a, float *hit, int b)
{
    int i;
    (void)world; (void)length; (void)a; (void)b;
    if (ray_hit_distance < 0) return 0;
    for (i = 0; i < 3; ++i) hit[i] = origin[i] + dir[i] * ray_hit_distance;
    return 1;
}
static uint32_t allocate_key(void *self, uint64_t hash) { (void)self; (void)hash; return CONTAINER_KEY; }

/* A99540 as far as this experiment depends on it: the hand is cleared, then the stock position routine runs. */
static uint64_t stock_throw(uint64_t player, uint64_t item, uint64_t b3, uint64_t b4)
{
    float aim[3] = {1, 0, 0}, direction[3] = {2, 0, 0};
    ++throw_calls;
    (void)b3; (void)b4;
    held_slot = 0;
    hand_words[4] = 0;
    if (!throw_skips_launch) {
        ((LaunchPosFn)(image + 0x6C5BC0))(components + 0x20000, (uint32_t)item, aim, direction, 20.0f, (uint32_t)player, 0.75f, 0);
        if (throw_launches_twice) {
            float d2[3] = {1, 0, 0};
            ((LaunchPosFn)(image + 0x6C5BC0))(components + 0x20000, (uint32_t)item, aim, d2, 20.0f, (uint32_t)player, 0.75f, 0);
        }
    }
    if (during_throw) during_throw();
    return 0x1234;
}

static void put64(void *at, uint64_t v) { memcpy(at, &v, 8); }
static void put32(void *at, uint32_t v) { memcpy(at, &v, 4); }
static void add_entity(uint32_t key, uint32_t index, uint64_t resource, uint32_t unit)
{
    uint8_t *record = entities + 0x1E65E3 * 8 + (size_t)index * 0x18;
    uint8_t *bucket = entities + 0x100 + (key & 63) * 8;
    put32(bucket, key); put32(bucket + 4, index);
    put64(record, resource); put32(record + 8, key); put32(record + 0xC, unit);
    record[0x14] = 1;
}
static uint8_t *record_at(uint32_t index) { return entities + 0x1E65E3 * 8 + (size_t)index * 0x18; }

static void identity(float *m, float x, float y, float z)
{ memset(m, 0, 64); m[0] = m[5] = m[10] = m[15] = 1.0f; m[12] = x; m[13] = y; m[14] = z; }

static void notify_change(uint32_t key, uint32_t type, const void *bytes)
{
    (void)key; (void)type; (void)bytes;
    ++transfer_notifications;
}

static void ignore_ability(void) {}

static void map_entry(uint8_t *buckets, size_t slot, uint32_t key, uint32_t value)
{
    put32(buckets + slot * 8, key);
    put32(buckets + slot * 8 + 4, value);
}

static void count_world(void)
{
    uint8_t *network = entities + 0x400;
    uint8_t *sample = components + 0x1000;
    uint8_t *players = owner_map + 0xf8;
    put64(image + RVA_HAND_ROOT, (uintptr_t)(components + 0x3000));
    memset(owner_map, 0, 0x548000);
    put64(image + RVA_OWNER_ROOT, (uintptr_t)owner_map);
    put64(players, (uintptr_t)(owner_map + 0x200));
    put32(players + 8, 16);
    put32(players + 16, 2);
    /* Same low four bits in a decoy key exercise stock linear probing. */
    map_entry(owner_map + 0x200, 2, PLAYER ^ 0x10000, 0);
    map_entry(owner_map + 0x200, 3, PLAYER, PLAYER_INDEX);
    put32(owner_map + 0x547898, 0x7fff);
    put32(owner_map + 0x547898 + PLAYER_INDEX * 0x78, LINK);

    memset(network, 0, 64 * 8);
    put64(entities + 0xf22ec8, (uintptr_t)network);
    put32(entities + 0xf22ed0, 64);
    put32(entities + 0xf22ed4, 0);
    put32(entities + 0xf22ed8, 1);
    put32(image + RVA_NETWORK_NONE, UINT32_MAX);
    map_entry(network, LINK & 63, LINK, 4);
    map_entry(network, OTHER_LINK & 63, OTHER_LINK, 4);
    add_entity(OWNER, 4, 0x3333, 1);
    add_entity(OTHER_OWNER, 6, 0x4444, 1);
    memcpy(record_at(5), record_at(4), 0x18);
    put32(record_at(5) + 8, CONTAINER_KEY);
    count_descriptors[0] = (uintptr_t)record_at(4);
    count_descriptors[1] = (uintptr_t)record_at(5);
    count_descriptors[2] = (uintptr_t)record_at(6);
    put32(components, 3);
    put32(components + 8, 3);
    put32(components + 0xc, 3);
    put64(components + 0x30, (uintptr_t)count_descriptors);
    /* The avatar has no row. */
    map_entry(sample, CONTAINER_KEY & 63, CONTAINER_KEY, 1);
    map_entry(sample, (OWNER & 63), OWNER, 0);
    map_entry(sample, OTHER_OWNER & 63, OTHER_OWNER, 2);
    counts_row(0)[1] = 3;
    counts_row(0)[2] = 1;
    counts_row(0)[18] = 0x11223344;
    counts_row(1)[18] = 0x55667788;
    counts_row(2)[1] = 2;
    jump(0xFD97E0u, (void *)notify_change);
    jump(0x7CAF40u, (void *)ignore_ability);
}

static void world(void)
{
    static uint8_t unit_api[0x100], unit_table[0x100], physics_api[0x100], alloc_iface[0x20], alloc_vt[0x40], self[0x40];
    static uint64_t manager_descriptors[4];
    uint8_t *throwables = components + 0x20000;
    memcpy(image, clean, image_bytes);
    memset(entities + 0x100, 0, 64 * 8);
    put64(image + 0x346BF98, (uint64_t)entities);
    put32(image + 0x3483C4C, 0xFFFFFFFFu);
    put32(image + 0x3483C34, 0xFFFFFFFFu);
    put32(image + RVA_OWNER_NONE, UINT32_MAX);
    put64(entities + 0xF1AEB0, (uint64_t)(entities + 0x100));
    put32(entities + 0xF1AEB8, 64); put32(entities + 0xF1AEBC, 0); put32(entities + 0xF1AEC0, 1);
    add_entity(PLAYER, 0, 0x1111, 1);
    add_entity(ITEM, 1, HELD_ITEM, 2);
    held_slot = ITEM;
    add_entity(SMOKE, 2, 0x2222, 3);
    add_entity(BALL, 3, 0x16F397CA5F51F271ull, 3);
    identity(player_pose, 10, 20, 30);
    identity(held_pose, 10.5f, 20, 31.4f);
    identity(other_pose, 10.4f, 20, 31.2f);
    /* a rotated hand: 90 degrees about z, with a marker in each row's fourth element */
    held_pose[0] = 0; held_pose[1] = 1; held_pose[4] = -1; held_pose[5] = 0;
    /* component 154, the sample counts: map at +0x18, rows at +0x40 */
    memset(components, 0, 0x30000);
    { /* Separate lookup domains from 9AB950 and 785D10. */
        uint8_t *hand = components + 0x3000, *withdraw = components + 0x4000;
        static uintptr_t withdrawal_descriptors[1];
        put64(hand + 0x28, (uintptr_t)(hand + 0x100));
        put32(hand + 0x30, 64);
        put32(hand + 0x38, 1);
        map_entry(hand + 0x100, PLAYER & 63, PLAYER, 0);
        put64(hand + 0x50, (uintptr_t)hand_words);
        hand_words[4] = ITEM;
        put64(image + RVA_WITHDRAW_ROOT, (uintptr_t)withdraw);
        put64(withdraw + 0x30, (uintptr_t)(withdraw + 0x100));
        put32(withdraw + 0x38, 64);
        put32(withdraw + 0x40, 1);
        map_entry(withdraw + 0x100, PLAYER & 63, PLAYER, 0);
        withdrawal_descriptors[0] = (uintptr_t)record_at(0);
        put64(withdraw + 0x48, (uintptr_t)withdrawal_descriptors);
        put64(withdraw + 0x60, (uintptr_t)withdrawal_words);
        memset(withdrawal_words, 0, sizeof withdrawal_words);
        withdrawal_words[0x50 / 4 * 2] = ITEM;
    }
    put64(image + 0x33269A8, (uint64_t)components);
    put64(components + 0x18, (uint64_t)(components + 0x1000));
    put32(components + 0x20, 64); put32(components + 0x24, 0); put32(components + 0x28, 1);
    put64(components + 0x40, (uint64_t)(components + 0x10000));
    /* throwable manager for 6C5BC0: map at +0x30, descriptors at +0x48, world id at [+0]+0xAC */
    put64(throwables + 0, (uint64_t)(throwables + 0x800));
    put64(throwables + 0x30, (uint64_t)(throwables + 0x400));
    put32(throwables + 0x38, 64); put32(throwables + 0x3C, 0); put32(throwables + 0x40, 1);
    put64(throwables + 0x48, (uint64_t)manager_descriptors);
    put32(throwables + 0x400 + (ITEM & 63) * 8, ITEM); put32(throwables + 0x400 + (ITEM & 63) * 8 + 4, 0);
    manager_descriptors[0] = (uint64_t)record_at(1);
    map_entry(throwables + 0x400, SMOKE & 63, SMOKE, 1);
    map_entry(throwables + 0x400, BALL & 63, BALL, 2);
    manager_descriptors[1] = (uint64_t)record_at(2);
    manager_descriptors[2] = (uint64_t)record_at(3);
    { /* 11D9DF0's second table, with no entries */
      static uint8_t no_modifiers[0x2000];
      put64(image + 0x33264F8, (uint64_t)no_modifiers); }
    /* engine tables */
    put64(image + 0x3326308, (uint64_t)unit_api);
    put64(unit_api + 0x18, (uint64_t)unit_table);
    put64(unit_table + 0x88, (uint64_t)unit_position);
    put64(unit_table + 0x90, (uint64_t)unit_pose);
    put64(image + 0x3326328, (uint64_t)physics_api);
    put64(physics_api + 0x68, (uint64_t)ray);
    put64(unit_api + 0xC0, (uint64_t)alloc_iface);
    put64(alloc_iface, (uint64_t)alloc_vt);
    put64(alloc_vt + 0x18, (uint64_t)allocate_key);
    put64(entities, (uint64_t)self);
}

static int key_state(void) { return key_is_down; }
static void reset(void)
{
    memset(&g_site, 0, sizeof g_site); memset(&g_site_setup, 0, sizeof g_site_setup);
    memset(&g_clear_site, 0, sizeof g_clear_site); memset(&g_clear_setup, 0, sizeof g_clear_setup);
    g_clear = 0; t_cleanup = 0; g_cleanup_attempted = 0;
    saved_original[0] = saved_original[1] = 0; state_name = HF_STATE_NONE;
    saved_obs[0] = saved_obs[1] = 0; request_calls = alt_calls = 0; memset(&g_oo, 0, sizeof g_oo);
    g_oo_started = g_oo_ended = g_oo_hooks = 0; g_request = 0; g_alt_release = 0; fake_ms = 100000; g_clock = test_clock;
    late_throw_calls = late_launch_calls = late_spawn_calls = 0;
    g_active = g_armed = 0; g_throw = 0; g_launch = 0; g_spawn = 0; t_release = t_drop = 0;
    g_line_count = g_line_written = 0; g_key_was = 0; g_prop = 0; g_prop_checks = 0;
    memset(&g_prop_identity, 0, sizeof g_prop_identity);
    logbuf[0] = 0; hooks_made = hooks_removed = fail_hook_at = 0; build_name = "25480438"; key_is_down = 0;
    throw_calls = launch_calls = spawn_calls = throw_skips_launch = throw_launches_twice = spawn_reenters = 0;
    ray_hit_distance = -1;
    transfer_notifications = 0;
    withdrawal_calls = withdrawal_index = 0;
    during_throw = NULL;
    world();
}
static void load(void)
{
    reset();
    CHECK(hellforge_mod_init(&api, (HfMod *)1) == 0);
    /* A99540 has no jump written: the test calls the detour itself. */
    jump(0x50CD90, (void *)record_for_any); /* stands for the item's Throwable record, read by 6C5BC0 */
    loaded_cb((HfMod *)1, HF_EVENT_GAME_LOADED, 0);
    CHECK(g_active);
    count_world();
    jump(RVA_SPAWN, (void *)stock_spawn); /* the authored spawn body, behind the retargeted call */
}
static void tick(float dt) { tick_cb((HfMod *)1, dt, 0); }
static void press(void) { key_is_down = 0; tick(0.016f); key_is_down = 1; tick(0.016f); key_is_down = 0; tick(0.016f); }
static uint64_t throw_item(uint32_t item) { uint64_t r = on_throw(PLAYER, item, 1, 0); tick(0.016f); return r; }
static int near3(const float *a, float x, float y, float z) { return fabsf(a[0] - x) < 1e-3f && fabsf(a[1] - y) < 1e-3f && fabsf(a[2] - z) < 1e-3f; }

static void stock_drop_alone(void)
{ (void)((DropFn)(image + RVA_DROP))(record_at(0)); }

static LONG CALLBACK report_fault(EXCEPTION_POINTERS *e)
{
    const uint8_t *at = (const uint8_t *)e->ExceptionRecord->ExceptionAddress;
    if (e->ExceptionRecord->ExceptionCode == 0xC0000005 && image && at >= image && at < image + image_bytes) {
        printf("FAULT rva=%llx data=%llx\n%s", (unsigned long long)(at - image),
               (unsigned long long)e->ExceptionRecord->ExceptionInformation[1], logbuf);
        fflush(stdout);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static int site_is_stock(void) { return !memcmp(image + RVA_SPAWN_SITE, clean + RVA_SPAWN_SITE, 5); }
static void start(void) { CHECK(!hellforge_mod_init(&api, (HfMod *)1)); }
static void game_loaded(void) { loaded_cb((HfMod *)1, HF_EVENT_GAME_LOADED, 0); }

static void install_tests(void)
{
    unsigned i;
    uintptr_t target = 0;
    load();
    CHECK(strstr(logbuf, "ACTIVE; spawn_site=11abacd applied") && hooks_made == 4 && g_oo_hooks == 3);
    /* the loader holds the globals themselves */
    CHECK(saved_original[0] == (void **)&g_throw && saved_original[1] == (void **)&g_launch);
    /* one call retargeted to a relay that reaches on_spawn; the spawn entry and its neighbours are stock */
    CHECK(hfcr_target((uintptr_t)image + RVA_SPAWN_SITE, image + RVA_SPAWN_SITE, &target) && target == g_site.relay);
    CHECK(*(void **)(g_site.relay + 6) == (void *)on_spawn && g_spawn == (SpawnFn)(image + RVA_SPAWN));
    CHECK(!memcmp(image + RVA_SPAWN_SITE + 5, clean + RVA_SPAWN_SITE + 5, 16) && !memcmp(image + 0x11ABAA1, clean + 0x11ABAA1, RVA_SPAWN_SITE - 0x11ABAA1));
    game_loaded(); CHECK(hooks_made == 4 && g_site.commits == 1); /* a second event changes nothing */
    for (i = 0; i < sizeof PINS / sizeof PINS[0]; ++i) {
        reset(); start();
        image[PINS[i].rva] ^= 1;
        game_loaded();
        CHECK(!hooks_made && !g_active && !g_site_setup.claimed && strstr(logbuf, "REFUSED code_pin"));
    }
    /* the site pin reaches past the last code pin: a changed call or following byte refuses before anything is written */
    for (i = 0; i < 2; ++i) {
        reset(); start(); image[i ? 0x11ABAD1 : RVA_SPAWN_SITE + 1] ^= 1; game_loaded();
        CHECK(!hooks_made && !g_active && strstr(logbuf, "REFUSED spawn_site") && !g_site.commits);
    }
    /* wrong startup moment: not at the menu-free loading state, or the game roots already exist */
    reset(); start(); state_name = HF_STATE_NONE + 1; game_loaded();
    CHECK(!hooks_made && !g_active && site_is_stock() && strstr(logbuf, "REFUSED spawn_site"));
    reset(); start(); put64(image + 0x346D560, 0x10000); game_loaded();
    CHECK(!hooks_made && !g_active && site_is_stock() && strstr(logbuf, "REFUSED spawn_site"));
    /* a refused hook rolls back the earlier one; the applied call only forwards */
    for (i = 1; i <= 2; ++i) {
        reset(); fail_hook_at = (int)i; start(); game_loaded();
        CHECK(!g_active && hooks_removed == (int)i - 1 && strstr(logbuf, "REFUSED hook") && !site_is_stock());
        count_world();
        jump(RVA_SPAWN, (void *)stock_spawn);
        press(); CHECK(!g_armed);
        ((DropFn)(image + RVA_DROP))(record_at(0));
        CHECK(spawn_calls == 1 && near3(spawned_matrix + 12, 10, 20, 30.5f));
    }
    /* the observer hooks are optional: a refused hook or a changed prologue leaves the transfer path active */
    for (i = 3; i <= 4; ++i) {
        reset(); fail_hook_at = (int)i; start(); game_loaded();
        CHECK(g_active && strstr(logbuf, "OBS_UNAVAILABLE") && strstr(logbuf, "reason=hook") && g_oo_hooks == (i == 3 ? 2 : 1) && hooks_removed == 1);
    }
    for (i = 0; i < 2; ++i) {
        reset(); start(); image[OBS_PINS[i].rva] ^= 1; game_loaded();
        CHECK(g_active && hooks_made == 3 && strstr(logbuf, "reason=code_pin") && g_oo_hooks == (i ? 1 : 2));
    }
    reset(); build_name = "1"; CHECK(hellforge_mod_init(&api, (HfMod *)1) == 1);
}

/* Unarmed startup with every later joiner the failed runs had: nothing is skipped and every argument arrives. */
static void late_chain_tests(void)
{
    uint8_t info[0x60] = {0};
    float p[3] = {0};
    load(); join_late(); join_spawner();
    CHECK(on_throw(PLAYER, ITEM, 1, 0) == 0x1234 && late_throw_calls == 1 && throw_calls == 1);
    CHECK(late_launch_calls == 1 && launch_calls == 1 && (uint32_t)seen_launch_a5 == PLAYER);
    on_launch(1, SMOKE, p, p, 0x123456789ull);
    CHECK(late_launch_calls == 2 && seen_launch_a5 == 0x123456789ull);
    CHECK(on_spawn(entities, 0x777, 0x2222, info, 0x1111222233334444ull, 0x5555666677778888ull) == 1);
    CHECK(late_spawn_calls == 1 && spawn_calls == 1 && spawn_entity_seen == 0x777 && spawn_resource_seen == 0x2222);
    CHECK(spawn_stack_seen[0] == 0x1111222233334444ull && spawn_stack_seen[1] == 0x5555666677778888ull);
    /* the unchanged stock drop, through the retargeted call and the later spawner hook */
    stock_drop_alone();
    CHECK(late_spawn_calls == 2 && spawn_calls == 2 && near3(spawned_matrix + 12, 10, 20, 30.5f));
    /* and an armed throw with the chains joined still makes exactly one container at the hand */
    load(); join_late(); join_spawner(); press(); throw_item(ITEM);
    CHECK(spawn_calls == 1 && late_spawn_calls == 1 && late_throw_calls == 1 && near3(spawned_matrix + 12, 11.25f, 20, 31.4f));
}

static void positive_tests(void)
{
    float stock_matrix[16];
    /* the stock drop alone: the control pose, at the player root plus 0.5 */
    load(); stock_drop_alone();
    CHECK(spawn_calls == 1 && spawn_resource_seen == CONTAINER && spawn_entity_seen == CONTAINER_KEY);
    CHECK(near3(spawned_matrix + 12, 10, 20, 30.5f) && spawned_matrix[0] == 1.0f);
    memcpy(stock_matrix, spawned_matrix, sizeof stock_matrix);
    /* unarmed throw: untouched, the prop launch is forwarded and no container appears */
    load(); CHECK(throw_item(ITEM) == 0x1234);
    CHECK(throw_calls == 1 && launch_calls == 1 && !spawn_calls && (uint32_t)seen_launch_a5 == PLAYER && counts_row(0)[1] == 3);
    /* armed, open ground */
    load(); press(); CHECK(strstr(logbuf, "ARMED"));
    CHECK(throw_item(ITEM) == 0x1234);
    CHECK(throw_calls == 1 && !launch_calls && spawn_calls == 1 && !g_armed && !t_release && !t_drop);
    CHECK(near3(spawned_matrix + 12, 11.25f, 20, 31.4f));                  /* 0.75 m along the throw from the hand */
    CHECK(spawned_matrix[0] == 0 && spawned_matrix[1] == 1 && spawned_matrix[4] == -1 && spawned_matrix[10] == 1);
    CHECK(spawned_matrix[3] == stock_matrix[3] && spawned_matrix[7] == stock_matrix[7] && spawned_matrix[11] == stock_matrix[11] &&
          spawned_matrix[15] == stock_matrix[15]);
    CHECK(strstr(logbuf, "from_hand=0.7500") && strstr(logbuf, "samples_before=4 owner_after=0 owner_row=no_samples container_after=4 container_row=positive confirmed=1"));
    CHECK(strstr(logbuf, "stock_position=10.0000,20.0000,30.5000 used_position=11.2500,20.0000,31.4000"));
    CHECK(counts_row(1)[1] == 3 && counts_row(1)[2] == 1 && !counts_row(0)[1]);
    CHECK(transfer_notifications == 4 && counts_row(0)[18] == 0x11223344 && counts_row(1)[18] == 0x55667788);
    tick(1.0f);
    /* Stale descriptor alias for the original bucket. Retain the same resource and address. */
    put32(record_at(1) + 8, ITEM ^ 0x10000);
    tick(4.0f);
    CHECK(strstr(logbuf, "PROP after=1s identity_match=1 descriptor_bit=1 posed=1") &&
          strstr(logbuf, "PROP after=5s identity_match=0 descriptor_bit=0 posed=0"));
    /* Clearing a descriptor flag says nothing about hand membership. */
    load(); press(); throw_item(ITEM); record_at(1)[0x14] = 0; tick(1.0f); tick(0.016f);
    CHECK(strstr(logbuf, "PROP after=1s identity_match=1 descriptor_bit=0 posed=0"));
    load(); press(); throw_item(ITEM); put32(record_at(1) + 0xC, 9); tick(1.0f); tick(0.016f);
    CHECK(strstr(logbuf, "PROP after=1s identity_match=0 descriptor_bit=0 posed=0"));
    load(); press(); throw_item(ITEM);
    /* consumed once: the next throw and the next ordinary drop are stock */
    CHECK(throw_item(ITEM) == 0x1234 && launch_calls == 1 && spawn_calls == 1);
    stock_drop_alone(); CHECK(spawn_calls == 2 && near3(spawned_matrix + 12, 10, 20, 30.5f));
    /* a wall at 0.4 m: the stock routine shortens the start position */
    load(); ray_hit_distance = 0.4f; press(); throw_item(ITEM);
    CHECK(spawn_calls == 1 && spawned_matrix[12] > 10.5f && spawned_matrix[12] < 11.0f);
    /* a repeated launch call in the same throw makes one container */
    load(); throw_launches_twice = 1; press(); throw_item(ITEM); CHECK(spawn_calls == 1 && !launch_calls);
    /* a second container spawn nested inside our drop keeps its own pose */
    load(); spawn_reenters = 1; press(); throw_item(ITEM); CHECK(spawn_calls == 2 && near3(spawned_matrix + 12, 11.25f, 20, 31.4f));
}

/* The caller's creation data is put back after the spawn, byte for byte. */
static void restore_test(void)
{
    uint8_t info[0x60], before[0x60];
    Request q = {0};
    unsigned i;
    load();
    for (i = 0; i < sizeof info; ++i) info[i] = (uint8_t)(i * 7 + 1);
    memcpy(before, info, sizeof info);
    identity(q.held.pose, 1, 2, 3);
    q.position[0] = 4; q.position[1] = 5; q.position[2] = 6;
    t_drop = &q;
    on_spawn(entities, 0x555, CONTAINER, info, 0, 0);
    t_drop = 0;
    CHECK(near3(spawned_matrix + 12, 4, 5, 6) && !memcmp(info, before, sizeof info) && q.spawned && q.container == 0x555);
}

static void refusal_tests(void)
{
    /* Smoke and ball while armed: forwarded, the request stays for the Samples item */
    load(); press(); throw_item(SMOKE); throw_item(BALL);
    CHECK(throw_calls == 2 && g_armed && !spawn_calls && !strstr(logbuf, "BOUND"));
    throw_item(ITEM); CHECK(spawn_calls == 1);
    /* a launch for another item inside the bound throw is forwarded, not taken as the release */
    load(); press(); throw_skips_launch = 1; throw_item(ITEM);
    CHECK(!spawn_calls && strstr(logbuf, "NO_DROP reason=no_launch_call") && counts_row(0)[1] == 3);
    load(); press();
    { Request q = {0}; q.item = ITEM; memcpy(q.held.pose, held_pose, 64); t_release = &q; on_launch(1, SMOKE, held_pose + 12, held_pose, 5); t_release = 0;
      CHECK(launch_calls == 1 && !q.released); }
    /* a start position out of reach is not used and the launch is forwarded */
    load(); press(); identity(held_pose, 10.5f, 20, 31.4f); ray_hit_distance = 40.0f;
    { Request q = {0}; float far_away[3] = {50, 0, 0}; q.item = ITEM; memcpy(q.held.pose, held_pose, 64); t_release = &q;
      on_launch(1, ITEM, far_away, far_away, 5); t_release = 0; CHECK(launch_calls == 1 && !q.released && q.bad_position); }
    /* no samples: the stock throw runs unchanged and nothing is created */
    load(); counts_row(0)[1] = 0; counts_row(0)[2] = 0; press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && !g_armed && strstr(logbuf, "REFUSED reason=no_samples"));
    /* a scaled or unreadable hand pose refuses the same way */
    load(); held_pose[1] = 2; press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "REFUSED reason=held_pose"));
    load(); record_at(0)[0x14] = 0; press(); throw_item(ITEM);
    CHECK(!spawn_calls && strstr(logbuf, "REFUSED reason=player_unavailable"));
    /* an item with no Throwable entry: stock computes no position, so no container and the samples stay */
    load(); put32(components + 0x20000 + 0x400 + (ITEM & 63) * 8, 0); press(); throw_item(ITEM);
    CHECK(!spawn_calls && !launch_calls && strstr(logbuf, "NO_DROP") && counts_row(0)[1] == 3);
    /* expiry */
    load(); press(); tick(61.0f); throw_item(ITEM); CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "EXPIRED"));
    /* a held key arms once */
    load(); key_is_down = 1; tick(0.016f); tick(0.016f); throw_item(ITEM); tick(0.016f); CHECK(!g_armed && spawn_calls == 1);
}

static uint32_t native_count(uint32_t key)
{
    typedef uint32_t (*NativeCountFn)(void *, uint32_t, uint32_t);
    return ((NativeCountFn)(image + RVA_SAMPLE_SUM))(NULL, key, 0);
}

static void change_link(void) { put32(owner_map + 0x547898 + PLAYER_INDEX * 0x78, OTHER_LINK); }
static void change_owner(void) { map_entry(entities + 0x400, LINK & 63, LINK, 6); }
static void change_actor(void) { put32(record_at(0) + 8, PLAYER ^ 0x10000); }
static void lose_row(void) { map_entry(components + 0x1000, OWNER & 63, 0, 0); }
static void stale_row(void)
{
    memcpy(record_at(7), record_at(4), 0x18);
    put32(record_at(7) + 8, OWNER ^ 0x10000);
    count_descriptors[0] = (uintptr_t)record_at(7);
}
static void replace_row_descriptor(void)
{
    memcpy(record_at(7), record_at(4), 0x18);
    count_descriptors[0] = (uintptr_t)record_at(7);
}
static void zero_row(void) { counts_row(0)[1] = counts_row(0)[2] = 0; }
static void change_positive_count(void) { counts_row(0)[1] = 7; }

static void count_owner_tests(void)
{
    const struct {
        const char *name;
        void (*change)(void);
        const char *receipt;
    } turnover[] = {
        {"link changed, same owner", change_link, "after_release reason=owner_changed"},
        {"same link, different positive owner", change_owner, "after_release reason=owner_changed"},
        {"avatar full key changed", change_actor, "after_release reason=owner_changed"},
        {"row removed", lose_row, "after_release reason=count_missing"},
        {"row descriptor full key changed", stale_row, "after_release reason=count_stale"},
        {"positive row descriptor replaced", replace_row_descriptor, "after_release reason=count_row_changed"},
        {"row became empty", zero_row, "after_release reason=no_samples"}
    };

    load();
    CHECK(native_count(PLAYER) == 0 && native_count(OWNER) == 4);
    stock_drop_alone();
    CHECK(near3(spawned_matrix + 12, 10, 20, 30.5f) && native_count(OWNER) == 0 &&
          native_count(CONTAINER_KEY) == 4 && transfer_notifications == 4 && !t_drop);
    puts("CONTROL ordinary Drop: actor 00000181 has no row, stock resolves link 00000152 to 45010380 and transfers 4");

    load(); press();
    CHECK(throw_item(ITEM) == 0x1234 && native_count(OWNER) == 0 && native_count(CONTAINER_KEY) == 4 &&
          native_count(OTHER_OWNER) == 2 && spawn_calls == 1 && transfer_notifications == 4 && !held_slot);
    CHECK(strstr(logbuf, "link=00000152 owner=45010380 samples=4") && strstr(logbuf, "confirmed=1"));
    tick(1.0f);
    tick(4.0f);
    fputs(logbuf, stdout);

    load(); zero_row(); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=no_samples"));
    load(); lose_row(); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=count_missing"));
    load(); stale_row(); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=count_stale"));
    load(); record_at(4)[0x14] = 0; press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=count_stale"));
    load(); put32(owner_map + 0x547898 + PLAYER_INDEX * 0x78, 0x7fff); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=owner_unavailable"));
    load(); map_entry(entities + 0x400, LINK & 63, 0, 0); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=owner_unavailable"));
    load(); put32(image + RVA_NETWORK_NONE, OTHER_OWNER);
    map_entry(entities + 0x400, LINK & 63, 0, 0); press(); throw_item(ITEM);
    CHECK(!spawn_calls && launch_calls == 1 && strstr(logbuf, "reason=owner_unavailable"));
    puts("PASS entry refusal forwards stock for valid zero, missing/stale row, inactive descriptor and missing owner link/handle");

    for (size_t i = 0; i < sizeof turnover / sizeof turnover[0]; ++i) {
        load();
        during_throw = turnover[i].change;
        press();
        CHECK(throw_item(ITEM) == 0x1234 && !spawn_calls && !transfer_notifications && !launch_calls &&
              !g_armed && !t_release && !t_drop && strstr(logbuf, turnover[i].receipt));
        printf("PASS release recheck %s\n", turnover[i].name);
    }

    load(); during_throw = change_positive_count; press(); throw_item(ITEM);
    CHECK(spawn_calls == 1 && native_count(CONTAINER_KEY) == 8 &&
          strstr(logbuf, "samples_before=8") && strstr(logbuf, "confirmed=1"));
    puts("PASS release uses a fresh positive count; entry count 4, stock transfer 8");
}

/* Stop real 785D10 before its first downstream mutation. */
static void record_withdrawal(void *manager, uint32_t owner, uint32_t index, uint32_t mode)
{
    CHECK(manager == components + 0x4000 && owner == PLAYER && mode == 0);
    ++withdrawal_calls;
    withdrawal_index = index;
}

static void clear_withdrawal_member(void) { withdrawal_words[0x50 / 4 * 2] = 0; }
static void duplicate_withdrawal_member(void) { withdrawal_words[0x50 / 4 * 3] = ITEM; }
static void replace_prop_unit(void) { put32(record_at(1) + 0xc, 3); }
static void reuse_withdrawal_member(void)
{
    uint32_t newer_key = ITEM ^ 0x10000;
    add_entity(newer_key, 1, HELD_ITEM, 2); /* same address, bucket, resource and unit */
    withdrawal_words[0x50 / 4 * 2] = newer_key;
}

static void withdrawal_tests(void)
{
    typedef int (*WithdrawLookup)(void *, uint32_t, uint32_t, uint32_t);
    WithdrawLookup lookup = (WithdrawLookup)(image + 0x785D10);

    load(); counts_row(0)[1] = 1; counts_row(0)[2] = 0;
    press(); throw_launches_twice = 1; throw_item(ITEM);
    CHECK(spawn_calls == 1 && !launch_calls && native_count(OWNER) == 0 && native_count(CONTAINER_KEY) == 1);
    CHECK(strstr(logbuf, "hand_read=1/1/1 hand=000001b3/00000000/00000000 row_read=1/1/1 matches=1/1/1 prop_read=1 prop_same=1 distinct_container=1"));
    CHECK(!strstr(strstr(logbuf, "WITHDRAW") + 8, "WITHDRAW"));
    jump(0x785C10, (void *)record_withdrawal);
    CHECK(lookup(NULL, PLAYER, ITEM, 0) == 2 && withdrawal_calls == 1 && withdrawal_index == 2);
    CHECK(lookup(NULL, PLAYER, CONTAINER_KEY, 0) == -1 && lookup(NULL, OWNER, ITEM, 0) == -1 && withdrawal_calls == 1);
    CHECK(native_count(CONTAINER_KEY) == 1 && record_at(1)[0x14] == 1);

    load(); during_throw = clear_withdrawal_member; press(); throw_item(ITEM);
    CHECK(strstr(logbuf, "matches=1/0/0 prop_read=1 prop_same=1 distinct_container=1"));
    jump(0x785C10, (void *)record_withdrawal);
    CHECK(lookup(NULL, PLAYER, ITEM, 0) == -1 && !withdrawal_calls);

    load(); during_throw = reuse_withdrawal_member; press(); throw_item(ITEM);
    CHECK(strstr(logbuf, "matches=1/0/0 prop_read=1 prop_same=0 distinct_container=1"));
    jump(0x785C10, (void *)record_withdrawal);
    CHECK(lookup(NULL, PLAYER, ITEM, 0) == -1 && !withdrawal_calls);
    /* A stale manager entry can still pass the native numeric lookup. */
    withdrawal_words[0x50 / 4 * 2] = ITEM;
    CHECK(lookup(NULL, PLAYER, ITEM, 0) == 2 && withdrawal_calls == 1);
    CHECK(native_count(CONTAINER_KEY) == 4);

    load(); during_throw = duplicate_withdrawal_member; press(); throw_item(ITEM);
    CHECK(strstr(logbuf, "matches=1/2/2 prop_read=1 prop_same=1 distinct_container=1"));
    load(); during_throw = replace_prop_unit; press(); throw_item(ITEM);
    CHECK(strstr(logbuf, "matches=1/1/1 prop_read=1 prop_same=0 distinct_container=1"));

    load(); during_throw = zero_row; press(); throw_item(ITEM);
    CHECK(!spawn_calls && !strstr(logbuf, "WITHDRAW"));
    load(); throw_skips_launch = 1; press(); throw_item(ITEM);
    CHECK(!spawn_calls && !strstr(logbuf, "WITHDRAW"));
    load(); press(); throw_item(SMOKE); throw_item(BALL); stock_drop_alone(); tick(0.016f);
    CHECK(throw_calls == 2 && launch_calls == 2 && spawn_calls == 1 && near3(spawned_matrix + 12, 10, 20, 30.5f) &&
          native_count(CONTAINER_KEY) == 4 && !strstr(logbuf, "WITHDRAW"));
    puts("PASS withdrawal lookup and boundary observations; no retirement body executed");
}

/* ---- passive ordering observation (CLEANUP-010) ---- */
static void request_inside_throw(void) { CHECK(on_request(0x1000, 0x2000, 0x3000, 0x4000) == 0x5151); }
static int count_of(const char *needle)
{
    int n = 0; const char *at = logbuf;
    while ((at = strstr(at, needle)) != 0) { ++n; ++at; }
    return n;
}
static void observer_tests(void)
{
    /* positive: a request inside the stock throw and one after the transfer; both forwarded unchanged with every argument */
    load(); CHECK(g_oo_hooks == 3);
    CHECK(on_request(0x1000, 0x2000, 0x3000, 0x4000) == 0x5151 && request_calls == 1 && !strstr(logbuf, "OBS REQUEST"));  /* no window yet */
    during_throw = request_inside_throw; press(); fake_ms += 10;
    CHECK(throw_item(ITEM) == 0x1234);
    during_throw = 0; fake_ms += 300;
    CHECK(on_request(0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD) == 0x5151);
    CHECK(request_calls == 3 && request_args[0] == 0xAAAA && request_args[1] == 0xBBBB && request_args[2] == 0xCCCC && request_args[3] == 0xDDDD);
    tick(0.016f);
    CHECK(strstr(logbuf, "OBS BEGIN hooks=3 limit_ms=10000 caps=6/4") && count_of("OBS REQUEST n=") == 2);
    CHECK(strstr(logbuf, "OBS MARK release_seen") && strstr(logbuf, "OBS MARK spawn") && strstr(logbuf, "OBS MARK throw_returned") && strstr(logbuf, "OBS MARK result"));
    CHECK(strstr(logbuf, "OBS REQUEST n=1") && strstr(logbuf, "phase=inside_stock_throw") && strstr(logbuf, "OBS REQUEST n=2") && strstr(logbuf, "phase=after_result"));
    CHECK(strstr(logbuf, "ret=outside_game") && strstr(logbuf, "rec_dw0=") && strstr(logbuf, "hand_read=1") && strstr(logbuf, "row_read=1"));
    CHECK(strstr(logbuf, "prop_same=1"));                         /* the old prop is still the exact bound identity at the request */
    CHECK(spawn_calls == 1 && !launch_calls && !strstr(logbuf, "OBS END"));   /* transfer path identical to the unobserved run, window still open */
    /* time limit: the window ends once, later entries are only forwarded */
    fake_ms += 10001; tick(0.016f);
    CHECK(count_of("OBS END reason=time_limit") == 1);
    CHECK(on_request(1, 2, 3, 4) == 0x5151 && count_of("OBS REQUEST n=") == 2 && request_calls == 4);
    tick(0.016f); CHECK(count_of("OBS END") == 1);
    /* alternate release body: noted when the window is open, forwarded with every argument, one release cap */
    load(); press(); throw_item(ITEM);
    CHECK(on_alt_release(0x77, 0x88, 0x99, 0xAA) == 0x6262 && alt_calls == 1 && alt_args[0] == 0x77 && alt_args[3] == 0xAA);
    tick(0.016f); CHECK(strstr(logbuf, "OBS ALT_RELEASE n=1") && strstr(logbuf, "phase=after_result"));
    for (int i = 0; i < 6; ++i) on_alt_release(1, 2, 3, 4);
    tick(0.016f); CHECK(count_of("OBS ALT_RELEASE n=") == 4 && alt_calls == 7);   /* four recorded, three only forwarded and counted */
    for (int i = 0; i < 8; ++i) on_request(1, 2, 3, 4);
    tick(0.016f);
    CHECK(count_of("OBS REQUEST n=") == 6 && count_of("OBS END reason=caps") == 1 && strstr(logbuf, "dropped=3"));
    /* terminal refusal: no window opens and nothing is noted; entries forward untouched */
    load(); counts_row(0)[1] = counts_row(0)[2] = 0; press(); throw_item(ITEM);
    CHECK(!strstr(logbuf, "OBS BEGIN") && on_request(1, 2, 3, 4) == 0x5151 && !strstr(logbuf, "OBS REQUEST"));
    /* NO_DROP (start position out of reach) ends the window as terminal */
    load(); ray_hit_distance = 0.0f; press(); during_throw = 0; throw_skips_launch = 1; throw_item(ITEM); tick(0.016f);
    CHECK(strstr(logbuf, "NO_DROP") && count_of("OBS END reason=terminal") == 1);
    CHECK(on_request(1, 2, 3, 4) == 0x5151 && !strstr(logbuf, "OBS REQUEST"));
    /* a bound throw whose observer hooks are both unavailable still transfers; the window never opens */
    reset(); fail_hook_at = 3; start(); game_loaded(); CHECK(g_oo_hooks == 2);
    reset(); start(); image[OBS_PINS[0].rva] ^= 1; image[OBS_PINS[1].rva] ^= 1; game_loaded();
    CHECK(g_active && !g_oo_hooks); count_world(); jump(RVA_SPAWN, (void *)stock_spawn); jump(0x50CD90, (void *)record_for_any);
    press(); throw_item(ITEM); tick(0.016f);
    CHECK(spawn_calls == 1 && strstr(logbuf, "OBS UNAVAILABLE") && !strstr(logbuf, "OBS BEGIN"));
    /* identity: the window follows the bound player and item only; another item's throw never opens or feeds it */
    load(); press(); throw_item(SMOKE); CHECK(!strstr(logbuf, "OBS BEGIN") && g_armed);
}

int main(int argc, char **argv)
{
    FILE *f;
    long bytes;
    CHECK(argc > 1 && !fopen_s(&f, argv[1], "rb"));
    fseek(f, 0, SEEK_END); bytes = ftell(f); fseek(f, 0, SEEK_SET);
    image_bytes = 0x3500000;
    image = VirtualAlloc(0, image_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    clean = VirtualAlloc(0, image_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    owner_map = VirtualAlloc(0, 0x548000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    entities = VirtualAlloc(0, 0x1000000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    components = VirtualAlloc(0, 0x30000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    CHECK(image && clean && entities && components && owner_map && (size_t)bytes < image_bytes && fread(clean, 1, (size_t)bytes, f) == (size_t)bytes);
    fclose(f);
    api.version = HF_MOD_SDK_VERSION; api.size = sizeof api; api.log = f_log; api.build_id = f_build; api.on = f_on;
    api.on_game_thread = f_tick; api.module_base = f_base; api.hook = f_hook; api.unhook = f_unhook; api.code_matches = f_matches;
    api.read = f_read; api.read_code = f_read_code; api.game_state = f_state;
    g_key_down = key_state;
    AddVectoredExceptionHandler(1, report_fault);
    install_tests();
    late_chain_tests();
    positive_tests();
    restore_test();
    refusal_tests();
    count_owner_tests();
    withdrawal_tests();
    observer_tests();
    printf("PASS hand origin HOST checks=%d\n", checks);
    return 0;
}
