/* EIF-SPLIT-022. Two stock producers reach the state function with only a record pointer:
 *   throw   A97A40(context, dt)  reads its actor key from context+14h (A97A6D), state call A980C9
 *   cancel  A8FB50(context)      reads its actor key from context+28h (A8FB7B), state call A8FE9D
 * Each detour copies that key by value into a scope on its own stack, calls the original with the same operands, and
 * leaves the scope on return or unwind. Nothing is decided here; the SPLIT-020 consumer does the action-map check.
 * Compiled only with the private switch, which is off by default. */
#ifdef EIF_SPLIT_NATIVE_RETURN_OWNER
#include <windows.h>
#include <stddef.h>
#include "native_return_owner.h"
#include "return_owner_adapter.h"

typedef uintptr_t (*ThrowProducer)(void* context, float dt);
typedef uintptr_t (*CancelProducer)(void* context);

static ThrowProducer throw_original;
static CancelProducer cancel_original;
static volatile LONG adapter_installed, adapter_armed;

static uintptr_t throw_detour(void* context, float dt)
{
    EifReturnOwner scope;
    if (!adapter_armed) return throw_original(context, dt);
    eif_return_owner_enter(&scope, EIF_RETURN_THROW, *(const uint32_t*)((const uint8_t*)context + 0x14));
    __try { return throw_original(context, dt); }
    __finally { eif_return_owner_leave(&scope); }
}

static uintptr_t cancel_detour(void* context)
{
    EifReturnOwner scope;
    if (!adapter_armed) return cancel_original(context);
    eif_return_owner_enter(&scope, EIF_RETURN_CANCEL, *(const uint32_t*)((const uint8_t*)context + 0x28));
    __try { return cancel_original(context); }
    __finally { eif_return_owner_leave(&scope); }
}

/* Entry through the key read, then each state call: the exact retained bytes of build 25480438. */
static const char throw_entry[] =
    "48 89 5c 24 18 48 89 6c 24 20 56 57 41 54 41 56 41 57 48 81 ec 80 00 00 00 0f 29 7c 24 60 "
    "48 8b 05 ab 45 ba 01 48 33 c4 48 89 44 24 58 8b 79 14";
static const char cancel_entry[] =
    "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 ec 60 "
    "48 8b 05 9d c4 ba 01 48 33 c4 48 89 44 24 50 8b 41 28";
static const char throw_state_call[] = "e8 c2 bd ff ff";
static const char cancel_state_call[] = "e8 ee 3f 00 00";

int eif_return_adapter_install(const HfApi* api, HfMod* mod, uintptr_t game)
{
    if (!api || !mod || !game || api->version < 13 ||
        api->size < offsetof(HfApi, code_matches) + sizeof api->code_matches || !api->hook || !api->code_matches)
        return EIF_RETURN_ADAPTER_NO_SDK;
    /* code_matches returns nonzero on a match and reads through earlier hooks. */
    if (!api->code_matches(game + 0xa97a40, throw_entry) || !api->code_matches(game + 0xa8fb50, cancel_entry) ||
        !api->code_matches(game + 0xa980c9, throw_state_call) || !api->code_matches(game + 0xa8fe9d, cancel_state_call))
        return EIF_RETURN_ADAPTER_PIN;
    if (InterlockedCompareExchange(&adapter_installed, 1, 0)) return EIF_RETURN_ADAPTER_REPEAT;
    if (api->hook(mod, game + 0xa97a40, (void*)throw_detour, (void**)&throw_original) || !throw_original)
        return EIF_RETURN_ADAPTER_THROW_HOOK;
    if (api->hook(mod, game + 0xa8fb50, (void*)cancel_detour, (void**)&cancel_original) || !cancel_original)
        return EIF_RETURN_ADAPTER_CANCEL_HOOK;
    InterlockedExchange(&adapter_armed, 1);
    return EIF_RETURN_ADAPTER_OK;
}

int eif_return_adapter_armed(void) { return adapter_armed != 0; }
#endif
