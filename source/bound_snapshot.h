/* Pair-independent snapshot sampler. Platform must supply freshly validated
 * session/module roots; these arguments are not a live resolver. */
#ifndef USS_BOUND_SNAPSHOT_H
#define USS_BOUND_SNAPSHOT_H
#include "entity_instance.h"
typedef struct BoundSnapshot {
    EntityInstance instance;
    SnapshotBinding binding;
    unsigned char row[48];
} BoundSnapshot;
static inline int snapshot_binding_equal(const SnapshotBinding* a,const SnapshotBinding* b)
{
    return a->manager==b->manager && a->row==b->row && a->descriptor==b->descriptor &&
        a->owner==b->owner && a->index==b->index && !memcmp(a->table,b->table,20) &&
        !memcmp(a->arrays,b->arrays,24) && !memcmp(a->identity,b->identity,24);
}
static inline int bound_snapshot_capture(SnapshotRead read,void* user,uint64_t session,
    uint64_t registry,uint64_t manager,uint32_t owner,BoundSnapshot* output)
{
    BoundSnapshot sample={0};EntityInstance after={0};SnapshotBinding binding_after={0};
    if(!output || !entity_instance_capture(read,user,session,registry,owner,&sample.instance) ||
        !snapshot_binding_resolve(read,user,manager,owner,&sample.binding) ||
        !binding_address(sample.binding.row,sizeof(sample.row)) ||
        !read(user,sample.binding.row,sample.row,sizeof(sample.row)) ||
        !snapshot_binding_resolve(read,user,manager,owner,&binding_after) ||
        !entity_instance_capture(read,user,session,registry,owner,&after) ||
        !snapshot_binding_equal(&sample.binding,&binding_after) ||
        !entity_instance_equal(&sample.instance,&after))return 0;
    *output=sample;return 1;
}
#endif
