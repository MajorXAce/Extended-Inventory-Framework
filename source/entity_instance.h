/* Read-only native-layout instance check, derived from reviewed EvpAlive source.
 * Registry address must be independently resolved/pinned by a later platform. */
#ifndef USS_ENTITY_INSTANCE_H
#define USS_ENTITY_INSTANCE_H
#include "snapshot_binding.h"
typedef struct EntityInstance {
    uint64_t session,registry,generations;uint32_t entity,index,capacity;unsigned char generation;
} EntityInstance;
static inline int entity_instance_capture(SnapshotRead read,void* user,uint64_t session,
    uint64_t registry,uint32_t entity,EntityInstance* output)
{
    EntityInstance captured={0};unsigned char first[16],last[16],generation,again;
    if(!output || !session || !entity || entity==UINT32_MAX || !binding_address(registry,0x90) ||
        !snapshot_binding_read(read,user,registry+0x80,first,16))return 0;
    captured.session=session;captured.registry=registry;captured.entity=entity;
    captured.index=entity&0x3fffff;captured.capacity=binding_u32(first);
    captured.generations=binding_u64(first+8);
    /* 22-bit index bounds the extent; this does not assert all slots are live. */
    if(!captured.capacity || captured.capacity>0x400000 || captured.index>=captured.capacity ||
        !binding_address(captured.generations,captured.capacity) ||
        !snapshot_binding_read(read,user,captured.generations+captured.index,&generation,1) ||
        generation!=((entity>>22)&0xff) ||
        !snapshot_binding_read(read,user,registry+0x80,last,16) || memcmp(first,last,16) ||
        !snapshot_binding_read(read,user,captured.generations+captured.index,&again,1) || again!=generation)return 0;
    captured.generation=generation;*output=captured;return 1;
}
/* Registry extent is capture metadata, not a lasting entity identifier.
 * Keep storage identity conservative: a relocated generation array still refuses.
 * Callers must supply freshly captured, bounds-validated tokens. */
static inline int entity_instance_same_lifetime(const EntityInstance* a,const EntityInstance* b)
{
    return a && b && a->session==b->session && a->registry==b->registry &&
        a->generations==b->generations && a->entity==b->entity && a->index==b->index &&
        a->generation==b->generation;
}
/* Strict equality remains required within one coherent capture. */
static inline int entity_instance_equal(const EntityInstance* a,const EntityInstance* b)
{
    return a && b && a->session==b->session && a->registry==b->registry &&
        a->generations==b->generations && a->entity==b->entity && a->index==b->index &&
        a->capacity==b->capacity && a->generation==b->generation;
}
#endif
