#ifdef EIF_PING_CARRIED
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

#include "fixed_jmp_install.h"

enum { PING_SITE = 0xa49091, PING_TARGET = 0x9a8050 };
uintptr_t ping_original;
extern void ping_call(void);
static Fji ping_patch;

int ping_startup(uintptr_t image, size_t size, FjiAlloc alloc,
                 void (*log)(void*, const char*), void* user)
{
    static const unsigned char setup[] = {
        0x44, 0x8b, 0xc3, 0x48, 0x8b, 0x0d, 0xaa, 0xd6, 0x8d, 0x02, 0x8b, 0x50, 0x08
    };
    static const unsigned char call[] = {0xe8, 0xba, 0xef, 0xf5, 0xff};
    static const unsigned char continuation[] = {0x84, 0xc0, 0x0f, 0x85, 0x58, 0x03, 0x00, 0x00};
    static const unsigned char target[] = {0x48, 0x83, 0xec, 0x08, 0x3b, 0x15, 0xc6, 0xbb, 0xad, 0x02};
    const FjiPin context[] = {
        {PING_SITE - sizeof setup, sizeof setup, setup, 0},
        {PING_SITE + sizeof call, sizeof continuation, continuation, 0},
        {PING_TARGET, sizeof target, target, 0}
    };
    const FjiSite site = {PING_SITE, sizeof call, call, (void*)ping_call, 0xe8};
    const FjiPlan plan = {&site, 1, context, ARRAYSIZE(context), NULL};
    DWORD64 base = 0;
    const RUNTIME_FUNCTION* unwind = RtlLookupFunctionEntry((DWORD64)ping_call, &base, NULL);
    if (!unwind || base + unwind->BeginAddress != (DWORD64)ping_call) {
        if (log)
            log(user, "PING CARRIED refused: missing exact wrapper unwind");
        return 1;
    }
    ping_original = image + PING_TARGET;
    unsigned status = fji_install(&ping_patch, image, size, &plan, alloc);
    if (log) {
        char line[160];
        _snprintf_s(line, sizeof line, _TRUNCATE,
                    "PING CARRIED status=%u why=%u written=%u",
                    status, ping_patch.why, ping_patch.written);
        log(user, line);
    }
    return status != FJI_UNCERTAIN && !ping_patch.pause.count &&
           !ping_patch.pause.release_failure && !ping_patch.pause.lost_holds;
}
#else
typedef int ping_call_not_built;
#endif
