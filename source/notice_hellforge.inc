/* The notice screen through HellForge's screens (SDK 19; EIF moves to SDK 20 in step 2, when this is wired in).
 *
 * Reads the game state from HellForge and the game's menu state from the same place HellForge's own screen code does
 * (build 25480438). The including file provides hellforge_mod.h, windows.h, api, mod and notice_log. */
#ifndef EIF_NOTICE_HELLFORGE_INC
#define EIF_NOTICE_HELLFORGE_INC
#include "notice_screen.h"

static const HfApi* nh_api;
static HfMod* nh_mod;

enum { NH_MENU_STATES = 0x347CE28, NH_MENUS = 0x4288, NH_OPEN = 0xC, NH_DEPTH = 0x28, NH_PENDING = 0x98, NH_FIRST = 0x14, NH_MOD_MENU = 40,
       NH_XAML = 288 * 1024 };   /* a full list of the longest entries, every character escaped */
_Static_assert(NH_XAML > NL_REPORTS * ((NL_LINE + NL_TEXT) * 6 + 520) + 4096, "screen text buffer too small");

static NlList nh_list;                 /* guarded by nh_lock: any thread may report */
static SRWLOCK nh_lock = SRWLOCK_INIT;
static NsScreen nh_screen;
static char nh_xaml[NH_XAML];

#ifdef EIF_NOTICE_DISPLAY_DIAGNOSTIC
static unsigned nh_diag_budget = 64;
#define NH_DIAG(...) do { if (nh_diag_budget) { --nh_diag_budget; notice_log(__VA_ARGS__); } } while (0)
#else
#define NH_DIAG(...) ((void)0)
#endif

/* Text into an attribute. "{}" keeps a leading brace from being read as markup. */
static void nh_append(char* out, size_t size, size_t* at, const char* text, int escape)
{
    for (; *text; ++text) {
        const char* put = NULL;
        if (escape)
            put = *text == '&' ? "&amp;" : *text == '<' ? "&lt;" : *text == '>' ? "&gt;" :
                  *text == '"' ? "&quot;" : *text == '\'' ? "&apos;" : NULL;
        const size_t n = put ? strlen(put) : 1;
        if (*at + n + 1 > size) return;
        memcpy(out + *at, put ? put : text, n);
        *at += n;
    }
    out[*at] = 0;
}
static void nh_text(char* out, size_t size, size_t* at, const char* style, const char* extra, const char* text)
{
    nh_append(out, size, at, "<TextBlock TextWrapping=\"Wrap\" Style=\"{StaticResource ", 0);
    nh_append(out, size, at, style, 0);
    nh_append(out, size, at, "}\" ", 0);
    nh_append(out, size, at, extra, 0);
    nh_append(out, size, at, " Text=\"{}", 0);
    nh_append(out, size, at, text, 1);
    nh_append(out, size, at, "\"/>", 0);
}

static void nh_build(char* out, size_t size, const NlReport** reports, unsigned count, int has_menu)
{
    static const char* const headings[NL_TYPES] = {
        [NL_CODE_CHANGED] = "GAME CODE CHANGED",
        [NL_UNSUPPORTED_GAME] = "UNSUPPORTED GAME",
        [NL_START_FAILED] = "STARTUP FAILED",
        [NL_ADDED_SLOTS_STOPPED] = "ADDED SLOTS",
        [NL_NEEDS_NEWER_EIF] = "EIF UPDATE NEEDED",
        [NL_SLOT_FILE_MISTAKE] = "SLOT FILE ERROR",
        [NL_TOO_MANY_SLOTS] = "SLOT LIMIT",
        [NL_FEATURE_FAILED] = "FEATURE UNAVAILABLE",
        [NL_MOD_REPORT] = "MOD REPORT",
        [NL_WEAPON_CONFLICT] = "SLOT CONFLICT"
    };
    char line[NL_LINE];
    size_t at = 0;
    unsigned any_seen = 0;
    const int off = count && nl_head(reports[0]->type) == NL_HEAD_OFF;
    for (unsigned i = 0; i < count; ++i) any_seen |= reports[i]->seen;
    const char* title = count > 1 ? "EIF NOTICES" :
        count && reports[0]->type == NL_ADDED_SLOTS_STOPPED ? "EIF ADDED SLOTS UNAVAILABLE" :
        off ? "EIF IS TURNED OFF" : "EIF: 1 THING NEEDS YOUR ATTENTION";
    nh_append(out, size, &at,
        "<Grid xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" "
        "xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\" Background=\"#B0000000\">"
        "<Border HorizontalAlignment=\"Stretch\" VerticalAlignment=\"Stretch\" MaxWidth=\"900\" MaxHeight=\"611\" "
        "Margin=\"20\" BorderBrush=\"#DBDDDE\" BorderThickness=\"0,4,0,0\">"
        "<Border.Background><LinearGradientBrush StartPoint=\"0,0\" EndPoint=\"1,0\">"
        "<GradientStop Color=\"#ED1A1A22\" Offset=\"0\"/><GradientStop Color=\"#CF171921\" Offset=\"1\"/>"
        "</LinearGradientBrush></Border.Background>"
        "<Grid><Grid.RowDefinitions><RowDefinition Height=\"Auto\"/><RowDefinition Height=\"*\"/>"
        "<RowDefinition Height=\"Auto\"/><RowDefinition Height=\"Auto\"/></Grid.RowDefinitions>"
        "<Border Background=\"#7509090E\" Padding=\"40,16,40,16\" MinHeight=\"82\">"
        "<Grid><Grid.ColumnDefinitions><ColumnDefinition Width=\"*\"/><ColumnDefinition Width=\"Auto\"/>"
        "</Grid.ColumnDefinitions>", 0);
    nh_text(out, size, &at, "Headerstyle", "Foreground=\"#FFFFFF\" FontSize=\"39\" FontWeight=\"Bold\" VerticalAlignment=\"Center\"", title);
    if (count > 1) {
        char count_text[32];
        snprintf(count_text, sizeof count_text, "%u REPORTS", count);
        nh_text(out, size, &at, "Body_Medium",
                "Grid.Column=\"1\" Margin=\"24,0,0,0\" Foreground=\"#DADCE2\" "
                "HorizontalAlignment=\"Right\" VerticalAlignment=\"Center\"", count_text);
    }
    nh_append(out, size, &at,
        "</Grid></Border><ScrollViewer Grid.Row=\"1\" VerticalScrollBarVisibility=\"Auto\">"
        "<StackPanel Margin=\"56,28,48,24\">", 0);
    for (unsigned i = 0; i < count; ++i) {
        const NlType type = reports[i]->type;
        if (i) nh_append(out, size, &at, "<Border Height=\"1\" Background=\"#45454D\" Margin=\"0,20,0,18\"/>", 0);
        nh_text(out, size, &at, "Headerstyle", "Foreground=\"#FFE900\" FontSize=\"25\" FontWeight=\"Bold\" Margin=\"0,0,0,3\"",
                (unsigned)type < NL_TYPES ? headings[type] : "REPORT");
        nl_line(reports[i], has_menu, line, sizeof line);
        if (any_seen && !reports[i]->seen) {                                       /* DRAFT mark for new entries */
            char marked[NL_LINE + 8];
            snprintf(marked, sizeof marked, "NEW  %s", line);
            nh_text(out, size, &at, "Body_Medium", "FontSize=\"24\" Margin=\"0,6,0,0\"", marked);
        } else nh_text(out, size, &at, "Body_Medium", "FontSize=\"24\" Margin=\"0,6,0,0\"", line);
        if (reports[i]->type == NL_FEATURE_FAILED && reports[i]->affects[0]) {
            char affected[NL_TEXT + sizeof "Affects: ."];
            snprintf(affected, sizeof affected, "Affects: %s.", reports[i]->affects); /* Draft wording. */
            nh_text(out, size, &at, "Body_Medium", "Margin=\"0,0,0,0\"", affected);
        }
    }
    nh_append(out, size, &at,
        "</StackPanel></ScrollViewer><Border Grid.Row=\"2\" Padding=\"40,8,40,14\">", 0);
    nh_text(out, size, &at, "Body_Medium", "Foreground=\"#DADCE2\" FontWeight=\"Bold\"",
            off ? "Details are in the EIF log." : "Everything else still works. Details are in the EIF log.");
    nh_append(out, size, &at,
        "</Border><Border Grid.Row=\"3\" Background=\"#FA030304\" Padding=\"40,0\" MinHeight=\"80\"><Button x:Name=\"Close\" Padding=\"0,12\" VerticalAlignment=\"Center\" "
        "Background=\"Transparent\" BorderThickness=\"0\" HorizontalAlignment=\"Left\">"
        "<StackPanel Orientation=\"Horizontal\" IsHitTestVisible=\"False\">"
        "<Border Background=\"#F6F6F6\" CornerRadius=\"3\" MinWidth=\"55\" MinHeight=\"38\" Padding=\"7,2\">"
        "<TextBlock Text=\"ESC\" Foreground=\"#090909\" FontSize=\"20\" FontWeight=\"Bold\" HorizontalAlignment=\"Center\" VerticalAlignment=\"Center\"/>"
        "</Border><TextBlock Text=\"BACK\" Foreground=\"#E5E5E5\" FontWeight=\"Bold\" VerticalAlignment=\"Center\" Margin=\"12,0,0,0\"/>"
        "</StackPanel></Button></Border></Grid></Border></Grid>", 0);
}

static void nh_on_click(HfMod* m, int screen, const char* element, void* user)
{ (void)m; (void)element; (void)user; ns_clicked(&nh_screen, screen); }
static void nh_on_close(HfMod* m, int screen, const char* element, void* user)
{ (void)m; (void)element; (void)user; ns_closed(&nh_screen, screen); }

static int nh_open(void* context, const NlReport** reports, unsigned count, int has_menu, const NlList* list)
{
    (void)context; (void)list;
    nh_build(nh_xaml, sizeof nh_xaml, reports, count, has_menu);
    const int id = nh_api->ui_open(nh_mod, nh_xaml, HF_UI_MENU);
    NH_DIAG("NOTICE005 ui_open id=%d rows=%u", id, count);
    if (id) {
        const int click = nh_api->ui_on(nh_mod, id, "Close", nh_on_click, NULL);
        const int closed = nh_api->ui_on(nh_mod, id, NULL, nh_on_close, NULL);
        NH_DIAG("NOTICE005 handlers click=%d close=%d", click, closed);
        (void)click; (void)closed;
    }
    return id;
}
static void nh_close(void* context, int id)
{
    (void)context;
    const int result = nh_api->ui_close(nh_mod, id);
    NH_DIAG("NOTICE005 explicit close id=%d queue_result=%d", id, result);
    (void)result;
}
static void nh_log(void* context, const char* what) { (void)context; notice_log("NOTICE screen %s", what); }

#ifdef EIF_NOTICE_LEGACY_FIXTURE
/* A report from any part of EIF. Logged first, in case the screen can never open. Returns the entry for details, held
 * until notice_done; NULL = no room. */
static NlReport* notice_begin(NlType type, const char* who, const char* other, const char* key)
{
    AcquireSRWLockExclusive(&nh_lock);
    NlReport* report = nl_add(&nh_list, type, who, other, key);
    if (!report) {
        ReleaseSRWLockExclusive(&nh_lock);
        notice_log("NOTICE dropped, list full: type=%d mod=%s", (int)type, who ? who : "");
    }
    return report;
}
static void notice_done(NlReport* report, int has_menu)
{
    char line[NL_LINE];
    nl_line(report, has_menu, line, sizeof line);
    char affected[NL_TEXT] = "";
    if (report->type == NL_FEATURE_FAILED) nl_copy(affected, sizeof affected, report->affects);
    ReleaseSRWLockExclusive(&nh_lock);
    if (affected[0]) notice_log("NOTICE report: %s Affects: %s.", line, affected);
    else notice_log("NOTICE report: %s", line);
}

#endif

static int nh_ui_ready(void)
{
    return nh_api->size >= offsetof(HfApi, ui_close) + sizeof nh_api->ui_close &&
           nh_api->ui_open && nh_api->ui_on && nh_api->ui_close;
}

#ifdef EIF_NOTICE_PRIVATE_FIXTURE
/* Private callers supply a trusted local identity. No exported payload or dispatch ABI. */
typedef enum NhResult {
    NH_ACCEPTED, NH_UNAVAILABLE, NH_DECLINED, NH_DUPLICATE, NH_LOGGED_ONLY
} NhResult;

static int nh_key(const char* key)
{
    if (!key || !*key) return 0;
    for (size_t i = 0; i < NL_NAME; ++i) {
        const char c = key[i];
        if (!c) return 1;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '-' || c == '_' || c == '.')) return 0;
    }
    return 0;
}

static int nh_too_long(const char* text, size_t limit)
{
    if (!text) return 0;
    for (size_t i = 0; i <= limit; ++i)
        if (!text[i]) return 0;
    return 1;
}

static NhResult nh_report(NlType type, const char* who, const char* key,
                          const char* what, const char* works, const char* todo,
                          const char* affects, int host_only)
{
    enum { NH_REPORT_TEXT = 159 };
    if (!nh_api) return NH_UNAVAILABLE;
    if ((type != NL_MOD_REPORT && type != NL_FEATURE_FAILED && type != NL_WEAPON_CONFLICT) ||
        !who || !*who || nh_too_long(who, NL_NAME - 1) || !nh_key(key) ||
        !what || !*what || (type == NL_MOD_REPORT && (!works || !*works))) return NH_DECLINED;

    AcquireSRWLockExclusive(&nh_lock);
    for (unsigned i = 0; i < nh_list.count; ++i) {
        const NlReport* r = &nh_list.reports[i];
        if (r->type == type && !strcmp(r->mod, who) && !strcmp(r->key, key)) {
            ReleaseSRWLockExclusive(&nh_lock);
            return NH_DUPLICATE;
        }
    }
    const int long_text = nh_too_long(what, NH_REPORT_TEXT) || nh_too_long(works, NH_REPORT_TEXT) ||
                          nh_too_long(todo, NH_REPORT_TEXT) || nh_too_long(affects, NH_REPORT_TEXT);
    NlReport* entry = NULL;
    if (!long_text && nh_ui_ready()) entry = nl_add(&nh_list, type, who, NULL, key);
    if (entry) {
        nl_copy(entry->what, sizeof entry->what, what);
        nl_copy(entry->works, sizeof entry->works, works);
        nl_copy(entry->todo, sizeof entry->todo, todo);
        nl_copy(entry->affects, sizeof entry->affects, affects);
        entry->host_only = host_only != 0;
    }
    ReleaseSRWLockExclusive(&nh_lock);
    char log_what[NH_REPORT_TEXT + 1], log_works[NH_REPORT_TEXT + 1];
    char log_todo[NH_REPORT_TEXT + 1], log_affects[NH_REPORT_TEXT + 1];
    nl_copy(log_what, sizeof log_what, what);
    nl_copy(log_works, sizeof log_works, works);
    nl_copy(log_todo, sizeof log_todo, todo);
    nl_copy(log_affects, sizeof log_affects, affects);
    notice_log("NOTICE %s %s/%s: %s %s %s%s%s%s",
               entry ? "accepted" : "logged only", who, key, log_what, log_works,
               log_todo, log_affects[0] ? " Affects: " : "", log_affects,
               long_text ? " [truncated]" : "");
    return entry ? NH_ACCEPTED : NH_LOGGED_ONLY;
}

static void nh_fake_reports(void)
{
    (void)nh_report(NL_FEATURE_FAILED, "EIF fixture", "fake-wheel",
                    "example wheel integration", NULL, NULL, "Fixture & Tools", 0);
    (void)nh_report(NL_MOD_REPORT, "Fixture Tools", "fake-plugin",
                    "The example feature is unavailable.", "Other fixture actions still work.",
                    NULL, NULL, 0);
    (void)nh_report(NL_MOD_REPORT, "Fixture Host", "fake-host",
                    "Example choice is pending.", "Other fixture actions still work.", NULL, NULL, 1);
}

#endif

/* Called on the game thread. UI operations are queued by HellForge. */
static void notice_tick(uint64_t now, int joined, int has_menu, int foreground)
{
    static const NsHost host = {NULL, nh_open, nh_close, nh_log};
    NsInput in = {now, NS_UNKNOWN, joined, has_menu, 0, 0, 0};
    uintptr_t states = 0;
    size_t extent = 0;
    uint32_t menu[(NH_PENDING + sizeof(uint32_t) - NH_OPEN) / sizeof(uint32_t)];
    if (!nh_ui_ready()) return;
    const uint32_t state = nh_api->game_state(nh_mod);
    in.place = !foreground || state == HF_STATE_NONE ? NS_UNKNOWN :
               state == HF_STATE_SHIP ? NS_SHIP : NS_AWAY;
    const uintptr_t game = nh_api->module_base("game.dll", &extent);
    if (in.place == NS_SHIP && nh_api->read && game &&
        extent >= NH_MENU_STATES + sizeof states && game <= UINTPTR_MAX - extent &&
        !nh_api->read(game + NH_MENU_STATES, &states, sizeof states) && states >= 0x10000 &&
        states <= UINTPTR_MAX - NH_MENUS - NH_OPEN - sizeof menu &&
        !nh_api->read(states + NH_MENUS + NH_OPEN, menu, sizeof menu)) {
        const uint32_t current = menu[0];
        const uint32_t depth = menu[(NH_DEPTH - NH_OPEN) / sizeof(uint32_t)];
        const uint32_t pending = menu[(NH_PENDING - NH_OPEN) / sizeof(uint32_t)];
        const uint32_t first = menu[(NH_FIRST - NH_OPEN) / sizeof(uint32_t)];
        in.menus_known = 1;
        in.menu_empty = !current && !depth && !pending;
        in.compatible_top = current == NH_MOD_MENU && depth == 1 && first == NH_MOD_MENU && !pending;
    }
#ifdef EIF_NOTICE_DISPLAY_DIAGNOSTIC
    static int last_gate = -1, last_phase = -1;
    const int gate = (int)in.place * 8 + in.menus_known * 4 + in.menu_empty * 2 + in.compatible_top;
    if (gate != last_gate) {
        last_gate = gate;
        NH_DIAG("NOTICE005 gate state=%u foreground=%d place=%d known=%d empty=%d compatible_top=%d",
                state, foreground, (int)in.place, in.menus_known, in.menu_empty, in.compatible_top);
    }
#endif
    AcquireSRWLockExclusive(&nh_lock);
    ns_tick(&nh_screen, &nh_list, &in, &host);
#ifdef EIF_NOTICE_DISPLAY_DIAGNOSTIC
    if ((int)nh_screen.phase != last_phase) {
        last_phase = (int)nh_screen.phase;
        NH_DIAG("NOTICE005 phase=%d attempts=%u", last_phase, nh_screen.attempts);
    }
#endif
    ReleaseSRWLockExclusive(&nh_lock);
}
#endif
