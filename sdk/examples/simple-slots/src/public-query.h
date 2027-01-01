/* Part of eif.h: how a mod asks EIF for its slot functions. You do not need to edit or include this file yourself. */
#pragma once

#include <stdint.h>
#include "eif.h"

#define EIF_QUERY_EXPORT "eif_query_v1"
#define EIF_CARRIED_SLOTS_INTERFACE 1u

typedef struct EifQueryV1 {
    uint32_t size;
    uint32_t interface_id;
    uint32_t major;
} EifQueryV1;

typedef struct EifBindingV1 {
    uint32_t size;
    EifRegisterFn register_slots;
    EifDrawFn draw;
} EifBindingV1;

typedef int (*EifQueryFn)(const HfApi*, HfMod*, const EifQueryV1*, EifBindingV1*);
