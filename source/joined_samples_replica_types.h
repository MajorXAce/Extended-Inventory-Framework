#ifndef EIF_JOINED_SAMPLES_REPLICA_TYPES_H
#define EIF_JOINED_SAMPLES_REPLICA_TYPES_H
#include "hellforge_mod.h"
#include "entity_instance.h"

typedef struct JsIdentityScope {
    HfSession session;
    uint64_t epoch,registry;
} JsIdentityScope;
typedef struct JsIdentityDescriptor {
    uintptr_t address;
    unsigned char bytes[0x15];
} JsIdentityDescriptor;
typedef struct JscEntity {
    EntityInstance life;
    JsIdentityDescriptor descriptor;
    uint32_t net;
    unsigned authority;
} JscEntity;
#endif
