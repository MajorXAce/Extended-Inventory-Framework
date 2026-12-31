/* Private linear-only motion for stock build 25480438. */
typedef void (*MotionSpeed)(uint32_t, const float *, const float *);
typedef void *(*MotionUnit)(uint32_t);
typedef uint32_t (*MotionActor)(uint32_t, uint32_t, uint32_t *);
typedef uint32_t (*MotionBody)(uint32_t, uint32_t *);

typedef struct {
    uintptr_t descriptor;
    uint64_t resource;
    uint32_t entity, unit;
    DWORD thread;
    float linear[3];
} MotionCredit;

typedef struct {
    uintptr_t exe, table, target;
    unsigned char entry[32];
    MotionUnit unit;
    MotionActor actor;
    MotionBody body;
    UnitPoseFn pose;
} MotionStock;

static MotionStock g_motion;
enum { MOTION_OFF, MOTION_PENDING, MOTION_BOUND };
static volatile LONG g_motion_state;
static SRWLOCK g_motion_lock = SRWLOCK_INIT;
static MotionCredit g_motion_credit;
static int g_motion_conflict;
/* Game-thread only. This receipt cannot be fed back into the effect path. */
static struct {
    MotionCredit credit;
    uint32_t actor;
} g_motion_watch;

static int motion_linear(const float *v)
{
    return fabsf(v[0]) <= 25.0f && fabsf(v[1]) <= 25.0f && fabsf(v[2]) <= 25.0f &&
           (v[0] != 0.0f || v[1] != 0.0f || v[2] != 0.0f);
}

static int motion_image(uintptr_t base, size_t image_size, uint32_t stamp)
{
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    return count_read(base, 0, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
           dos.e_lfanew > 0 && (size_t)dos.e_lfanew <= 4096 &&
           count_read(base, (size_t)dos.e_lfanew, &nt, sizeof nt) &&
           nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
           nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt.FileHeader.TimeDateStamp == stamp && nt.OptionalHeader.SizeOfImage == image_size;
}

#ifdef EIF_MOTION045_HOST
static int motion_code(uintptr_t base, size_t image_size, uintptr_t at, size_t bytes);
#else
static int motion_code(uintptr_t base, size_t image_size, uintptr_t at, size_t bytes)
{
    MEMORY_BASIC_INFORMATION m;
    if (at < base || at - base > image_size || bytes > image_size - (at - base) ||
        VirtualQuery((void *)at, &m, sizeof m) != sizeof m || m.State != MEM_COMMIT ||
        m.Type != MEM_IMAGE || (uintptr_t)m.AllocationBase != base ||
        (m.Protect != PAGE_EXECUTE && m.Protect != PAGE_EXECUTE_READ)) return 0;
    return at >= (uintptr_t)m.BaseAddress && at - (uintptr_t)m.BaseAddress <= m.RegionSize &&
           bytes <= m.RegionSize - (at - (uintptr_t)m.BaseAddress);
}

#endif

static const char *motion_table(const MotionStock *stock)
{
    uintptr_t table, sibling, target;
    if (!stock->table || !count_read(g_game, 0x3326338u, &table, sizeof table) || table != stock->table)
        return "physics cell readback";
    if (!count_read(table, 0x08u, &sibling, sizeof sibling) || sibling != stock->exe + 0x77F4F0u)
        return "physics sibling readback";
    if (!stock->target || !count_read(table, 0xA0u, &target, sizeof target) || target != stock->target)
        return "BodySpeed slot readback";
    return NULL;
}

static int motion_caller(void)
{
    static const unsigned char caller[] = {
        0x41,0x8b,0x0c,0x06,0x48,0x8b,0x05,0x5f,0xf2,0xc5,0x02,0xff,0x90,0xa0,0,0,0
    };
    unsigned char code[sizeof caller];
    return motion_code(g_game, g_game_size, g_game + 0x6C70CEu, sizeof code) &&
           count_read(g_game, 0x6C70CEu, code, sizeof code) && !memcmp(code, caller, sizeof code);
}

static const char *motion_binding(const MotionStock *stock, int startup, unsigned char *observed)
{
    unsigned char entry[32];
    const char *reason = motion_table(stock);
    if (reason) return reason;
    if (!motion_caller()) return "stock caller";
    if (!motion_code(stock->exe, 0x39E8000u, stock->exe + 0x77F4F0u, 1))
        return "sibling code residence";
    if (!(motion_code(stock->exe, 0x39E8000u, stock->target, sizeof entry) ||
          motion_code(g_game, g_game_size, stock->target, sizeof entry)) ||
        stock->target == stock->exe + 0x77F4F0u) return "target code residence";
    if (!count_read(stock->target, 0, entry, sizeof entry)) return "target entry read";
    if (!startup && memcmp(entry, stock->entry, sizeof entry)) return "target entry drift";
    reason = motion_table(stock);
    if (reason) return reason;
    if (observed) memcpy(observed, entry, sizeof entry);
    return NULL;
}

static uintptr_t motion_named(const MotionStock *stock, const char *name, uintptr_t rva)
{
    uintptr_t target = g_api->function(g_mod, name);
    return target == stock->exe + rva && motion_code(stock->exe, 0x39E8000u, target, 1) ? target : 0;
}

static const char *motion_prepare(MotionStock *stock, uintptr_t process_image)
{
    size_t exe_size = 0;
    if (g_api->size < offsetof(HfApi, function) + sizeof g_api->function || !g_api->function)
        return "stock function resolver unavailable";
    stock->exe = g_api->module_base("helldivers2.exe", &exe_size);
    if (!stock->exe || stock->exe != process_image || exe_size != 0x39E8000u ||
        !motion_image(stock->exe, exe_size, 0x6AB382E4u)) return "helldivers2.exe image pin";
    if (g_game_size != 0x4744000u || !motion_image(g_game, g_game_size, 0x6AB3B43Fu))
        return "game.dll image pin";
    stock->unit = (MotionUnit)motion_named(stock, "UnitFromHandle", 0x9D8C0u);
    if (!stock->unit) return "UnitFromHandle mapping/RVA";
    stock->actor = (MotionActor)motion_named(stock, "UnitActorByName", 0x799DE0u);
    if (!stock->actor) return "UnitActorByName mapping/RVA";
    stock->body = (MotionBody)motion_named(stock, "PhysicsHandleBody", 0x77D6F0u);
    if (!stock->body) return "PhysicsHandleBody mapping/RVA";
    stock->pose = (UnitPoseFn)motion_named(stock, "UnitNodeWorldPosition", 0x1FD190u);
    if (!stock->pose) return "UnitNodeWorldPosition mapping/RVA";
    return motion_caller() ? NULL : "stock caller";
}

/* A missing initial cell can become ready later. An incompatible binding is terminal. */
static const char *motion_load_table(MotionStock *stock, int *pending)
{
    *pending = 0;
    if (!count_read(g_game, 0x3326338u, &stock->table, sizeof stock->table)) {
        *pending = 1;
        return "physics table cell unreadable";
    }
    if (!stock->table) {
        *pending = 1;
        return "physics table cell null";
    }
    if (!count_read(stock->table, 0xA0u, &stock->target, sizeof stock->target) || !stock->target)
        return "BodySpeed slot unavailable";
    const char *reason = motion_binding(stock, 1, stock->entry);
    return reason ? reason : motion_binding(stock, 0, NULL);
}

static const char *motion_validate_start(MotionStock *stock, uintptr_t process_image, int *pending)
{
    *pending = 0;
    const char *reason = motion_prepare(stock, process_image);
    return reason ? reason : motion_load_table(stock, pending);
}

static void motion_log_binding(MotionStock stock, const char *phase)
{
    const int in_exe = stock.target >= stock.exe && stock.target - stock.exe < 0x39E8000u;
    char hex[65];
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof stock.entry; ++i) {
        hex[i * 2] = digits[stock.entry[i] >> 4];
        hex[i * 2 + 1] = digits[stock.entry[i] & 15];
    }
    hex[64] = 0;
    note("motion045: binding phase=%s build=25480438 pid=%lu table=%p target=%p module=%s base=%p rva=%llx bytes=%s",
         phase, GetCurrentProcessId(), (void *)stock.table, (void *)stock.target,
         in_exe ? "helldivers2.exe" : "game.dll", (void *)(in_exe ? stock.exe : g_game),
         (unsigned long long)(stock.target - (in_exe ? stock.exe : g_game)), hex);
}

static void motion_start(void)
{
    MotionStock stock = {0};
    int pending;
    const char *reason = motion_validate_start(&stock, (uintptr_t)GetModuleHandleW(NULL), &pending);
    if (reason && !pending) {
        note("motion045: startup binding refused reason=%s; stock Drop retained", reason);
        return;
    }
    g_motion = stock;
    if (pending) note("motion045: startup binding pending reason=%s", reason);
    else motion_log_binding(stock, "startup");
    InterlockedExchange(&g_motion_state, pending ? MOTION_PENDING : MOTION_BOUND);
}

/* EngineEntityIndex carries an entity generation byte separate from UnitRegistry. */
static int motion_entity_alive(uint32_t entity)
{
    uintptr_t registry, generations;
    uint32_t size, index = entity & 0x3FFFFFu;
    uint8_t generation;
    return entity && entity != UINT32_MAX &&
           count_read(g_motion.exe, 0x1B135B8u, &registry, sizeof registry) &&
           count_read(registry, 0x80u, &size, sizeof size) && index < size &&
           count_read(registry, 0x88u, &generations, sizeof generations) &&
           count_read(generations, index, &generation, sizeof generation) &&
           generation == ((entity >> 22) & 0xFFu);
}

static int motion_descriptor(MotionCredit *credit, int capture)
{
    uint64_t resource;
    uint32_t key, unit;
    uint8_t flags;
    const uintptr_t d = credit->descriptor;
    if (!motion_entity_alive(credit->entity) ||
        (uintptr_t)((DescriptorFn)STOCK_AT(RVA_DESCRIPTOR))(credit->entity) != d ||
        !count_read(d, 0, &resource, sizeof resource) || resource != credit->resource ||
        !count_read(d, 8, &key, sizeof key) || key != credit->entity ||
        !count_read(d, 0xC, &unit, sizeof unit) || !unit || unit == UINT32_MAX ||
        !count_read(d, 0x14, &flags, sizeof flags) || !(flags & 1)) return 0;
    if (capture) credit->unit = unit;
    return credit->unit == unit;
}

static void motion_publish(const Request *q, uintptr_t descriptor, uint64_t resource)
{
    if (!g_motion_state) return;
    if (!motion_linear(q->motion_linear)) {
        note("motion045: refused entity=%08x reason=linear vector unavailable or out of bounds", q->container);
        return;
    }
    MotionCredit credit = {0};
    credit.entity = q->container;
    credit.resource = resource;
    credit.descriptor = descriptor;
    credit.thread = GetCurrentThreadId();
    memcpy(credit.linear, q->motion_linear, sizeof credit.linear);
    if (resource != CONTAINER || !motion_descriptor(&credit, 1)) {
        note("motion045: refused entity=%08x reason=credited identity unavailable", q->container);
        return;
    }
    AcquireSRWLockExclusive(&g_motion_lock);
    if (g_motion_credit.entity) g_motion_conflict = 1;
    else g_motion_credit = credit;
    ReleaseSRWLockExclusive(&g_motion_lock);
}

#define MOTION_BODY_INDEX_MASK 0xFFFFFFu

static const char *motion_body_reason(uint32_t world, uint32_t body)
{
    if (world == 4) return "physics world unavailable";
    if (world > 3) return "physics world out of range";
    return (body & MOTION_BODY_INDEX_MASK) == MOTION_BODY_INDEX_MASK ? "physics body unavailable" : NULL;
}

static void motion_report_body(const char *phase, const MotionCredit *credit, uint32_t actor,
                               uint32_t world, uint32_t body, const char *reason)
{
    note("motion045: body phase=%s entity=%08x unit=%08x actor=%08x world=%u raw_body=%08x body_index=%06x status=%s",
         phase, credit->entity, credit->unit, actor, world, body, body & MOTION_BODY_INDEX_MASK,
         reason ? reason : "ready");
}

static void motion_observe_once(void)
{
    MotionCredit credit = g_motion_watch.credit;
    const uint32_t first_actor = g_motion_watch.actor;
    g_motion_watch.credit.entity = 0;
    if (!credit.entity) return;
    const char *reason = "identity changed";
    __try {
        if (credit.thread != GetCurrentThreadId() || t_cleanup || t_drop) reason = "scope";
        else if (motion_descriptor(&credit, 0) && g_motion.unit(credit.unit)) {
            const uint32_t actor = g_motion.actor(credit.unit, 0x4C3A8F75u, NULL);
            if (actor == first_actor) {
                uint32_t body = UINT32_MAX;
                const uint32_t world = g_motion.body(actor, &body);
                motion_report_body("next-tick-read-only", &credit, actor, world, body,
                                   motion_body_reason(world, body));
                return;
            }
            note("motion045: body observation entity=%08x unit=%08x actor_before=%08x actor_now=%08x",
                 credit.entity, credit.unit, first_actor, actor);
            reason = actor == UINT32_MAX ? "actor unavailable" : "actor changed";
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { reason = "observation exception"; }
    note("motion045: body observation refused entity=%08x unit=%08x reason=%s",
         credit.entity, credit.unit, reason);
}

/* Smoke's signed values in native BodySpeed angular-input units. */
static const struct {
    double tumble_from, tumble_to, twist_from, twist_to;
} g_smoke_preset = {-4.0, -5.0, -2.0, -5.0};

/* Non-steep frame math from the qualified Motion 038 helper. */
typedef struct { double x, y, z; } MotionSpinVec;

static double motion_spin_dot(MotionSpinVec a, MotionSpinVec b)
{
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

static MotionSpinVec motion_spin_cross(MotionSpinVec a, MotionSpinVec b)
{
    return (MotionSpinVec){a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

static int motion_spin_normalize(MotionSpinVec *v)
{
    const double square = motion_spin_dot(*v, *v);
    if (!isfinite(square) || square <= 0) return 0;
    const double scale = 1.0 / sqrt(square);
    v->x *= scale;
    v->y *= scale;
    v->z *= scale;
    return 1;
}

static int motion_smoke_angular(const float linear[3], const float up[3], double draw_x,
                                double draw_z, float angular[3])
{
    if (!(draw_x >= 0 && draw_x < 1) || !(draw_z >= 0 && draw_z < 1)) return 0;
    MotionSpinVec forward = {linear[0], linear[1], linear[2]}, vertical = {up[0], up[1], up[2]};
    const double up_square = motion_spin_dot(vertical, vertical);
    if (!(up_square >= 0.99 && up_square <= 1.01) || !motion_spin_normalize(&vertical) ||
        !motion_spin_normalize(&forward) || fabs(motion_spin_dot(forward, vertical)) > 0.98) return 0;

    MotionSpinVec side = motion_spin_cross(forward, vertical);
    if (!motion_spin_normalize(&side)) return 0;
    vertical = motion_spin_cross(side, forward);
    const double x = g_smoke_preset.tumble_from + draw_x*(g_smoke_preset.tumble_to - g_smoke_preset.tumble_from);
    const double z = g_smoke_preset.twist_from + draw_z*(g_smoke_preset.twist_to - g_smoke_preset.twist_from);
    angular[0] = (float)(x*side.x + z*vertical.x);
    angular[1] = (float)(x*side.y + z*vertical.y);
    angular[2] = (float)(x*side.z + z*vertical.z);
    return isfinite(angular[0]) && isfinite(angular[1]) && isfinite(angular[2]);
}

static int motion_spin_input(const MotionCredit *credit, uint32_t body, float up[3], float angular[3])
{
    static const unsigned char loads[] = {
        0xf3,0x0f,0x10,0x05,0xa5,0x66,0xbc,0x02, 0xf3,0x0f,0x10,0x0d,0x99,0x66,0xbc,0x02,
        0xf3,0x0f,0x10,0x15,0x99,0x66,0xbc,0x02
    };
    unsigned char observed[sizeof loads];
    float again[3];
    if (!motion_code(g_game, g_game_size, g_game + 0x6C6827u, sizeof observed) ||
        !count_read(g_game, 0x6C6827u, observed, sizeof observed) || memcmp(loads, observed, sizeof loads) ||
        !count_read(g_game, 0x328CED0u, up, sizeof again) ||
        !count_read(g_game, 0x328CED0u, again, sizeof again) || memcmp(up, again, sizeof again)) return 0;

    /* Two private deterministic draws keyed to this credit, without touching the stock RNG. */
    uint32_t draw = credit->entity ^ (credit->unit * 0x9e3779b9u) ^ body;
    draw = draw * 1664525u + 1013904223u;
    const double x = (double)draw * (1.0 / 4294967296.0);
    draw = draw * 1664525u + 1013904223u;
    const double z = (double)draw * (1.0 / 4294967296.0);
    return motion_smoke_angular(credit->linear, up, x, z, angular);
}

static const char *motion_effect(MotionCredit *credit)
{
    if (credit->thread != GetCurrentThreadId() || !g_active || t_cleanup || t_drop) return "scope";
    if (!motion_descriptor(credit, 0) || !g_motion.unit(credit->unit)) return "identity";
    float at[3];
    if (!count_read((uintptr_t)g_motion.pose(credit->unit, 0), 0, at, sizeof at) ||
        !(fabsf(at[0]) <= 100000.0f && fabsf(at[1]) <= 100000.0f && fabsf(at[2]) <= 100000.0f))
        return "placement";
    const uint32_t actor = g_motion.actor(credit->unit, 0x4C3A8F75u, NULL);
    uint32_t body = UINT32_MAX, body_again = UINT32_MAX;
    if (actor == UINT32_MAX) return "actor";
    const uint32_t world = g_motion.body(actor, &body);
    const char *reason = motion_body_reason(world, body);
    motion_report_body("credited-tick", credit, actor, world, body, reason);
    if (reason) {
        g_motion_watch.credit = *credit;
        g_motion_watch.actor = actor;
        return reason;
    }
    const char *binding = motion_binding(&g_motion, 0, NULL);
    if (binding) return binding;
    float world_up[3], angular[3];
    int spin = 0;
    __try { spin = motion_spin_input(credit, body, world_up, angular); }
    __except (EXCEPTION_EXECUTE_HANDLER) { spin = 0; }
    if (!motion_descriptor(credit, 0) || !g_motion.unit(credit->unit) ||
        g_motion.actor(credit->unit, 0x4C3A8F75u, NULL) != actor ||
        g_motion.body(actor, &body_again) != world || body_again != body) return "drift";
    binding = motion_binding(&g_motion, 0, NULL);
    if (binding) return binding;
    ((MotionSpeed)g_motion.target)(actor, credit->linear, spin ? angular : NULL);
    if (spin)
        note("motion045: spin entity=%08x up=%.6f,%.6f,%.6f angular=%.6f,%.6f,%.6f",
             credit->entity, world_up[0], world_up[1], world_up[2], angular[0], angular[1], angular[2]);
    else note("motion045: spin entity=%08x linear-only; angular input unavailable", credit->entity);
    note("motion045: applied entity=%08x unit=%08x actor=%08x world=%u raw_body=%08x velocity=%.3f,%.3f,%.3f",
         credit->entity, credit->unit, actor, world, body, credit->linear[0], credit->linear[1], credit->linear[2]);
    return NULL;
}

static void motion_tick(void)
{
    if (!g_active || !g_motion_state) return;
    motion_observe_once();
    AcquireSRWLockExclusive(&g_motion_lock);
    MotionCredit credit = g_motion_credit;
    const int conflict = g_motion_conflict;
    g_motion_credit.entity = 0;
    g_motion_conflict = 0;
    ReleaseSRWLockExclusive(&g_motion_lock);
    if (!credit.entity) return;
    const char *reason = "multiple credits";
    if (!conflict) {
        __try {
            if (credit.thread != GetCurrentThreadId() || t_cleanup || t_drop) reason = "scope";
            else {
                reason = NULL;
                if (g_motion_state == MOTION_PENDING) {
                    MotionStock stock = g_motion;
                    int pending;
                    InterlockedExchange(&g_motion_state, MOTION_OFF);
                    reason = motion_load_table(&stock, &pending);
                    if (!reason) {
                        g_motion = stock;
                        motion_log_binding(stock, "credited-tick");
                        InterlockedExchange(&g_motion_state, MOTION_BOUND);
                    }
                }
                if (!reason) reason = motion_effect(&credit);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { reason = "exception; dispatch may have entered"; }
    }
    if (reason) note("motion045: refused entity=%08x unit=%08x reason=%s", credit.entity, credit.unit, reason);
}
