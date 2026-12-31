#ifndef EIF_HOST1_VISUAL_COMPARE_H
#define EIF_HOST1_VISUAL_COMPARE_H
#include "entity_instance.h"
typedef struct H3Sample {
 EntityInstance member,actor;
 uint64_t resource;
 uint32_t owner,holder,node;
 unsigned owner_read,holder_read;
} H3Sample;
static inline int h3_same(const H3Sample* a,const H3Sample* b)
{
 return a->resource&&a->resource==b->resource&&
  entity_instance_same_lifetime(&a->member,&b->member)&&
  entity_instance_same_lifetime(&a->actor,&b->actor);
}
static inline int h3_return_match(uint32_t received,uint32_t retained_stock,uint32_t stock,
 uint32_t held,uint32_t stored)
{
 return stored&&retained_stock&&retained_stock!=stored&&
  received==retained_stock&&stock==retained_stock&&held==stored;
}
#endif
