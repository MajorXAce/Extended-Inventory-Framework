/* EIF-SPLIT-022: entry adapters that carry the native producer's own key into the SPLIT-020 producer scope. */
#ifndef EIF_RETURN_OWNER_ADAPTER_H
#define EIF_RETURN_OWNER_ADAPTER_H
#include <stdint.h>
#include "hellforge_mod.h"

enum {
    EIF_RETURN_ADAPTER_OK = 0,
    EIF_RETURN_ADAPTER_NO_SDK,      /* no hook or code_matches service */
    EIF_RETURN_ADAPTER_PIN,         /* an entry or state call is not the reviewed code: nothing hooked */
    EIF_RETURN_ADAPTER_THROW_HOOK,  /* throw hook refused: nothing hooked */
    EIF_RETURN_ADAPTER_CANCEL_HOOK, /* cancel hook refused: the throw detour stays in, unarmed and transparent */
    EIF_RETURN_ADAPTER_REPEAT
};

/* Call once, at startup, after the resident state hook on 93E90. Arms only when both entries are hooked. */
int eif_return_adapter_install(const HfApi* api, HfMod* mod, uintptr_t game);
int eif_return_adapter_armed(void);

#endif
