/* Pair/type-policy independent member identity/parent reader. No game root
 * resolution, classification admission, attachment or other native call. */
#ifndef USS_EXTRA_MEMBER_READER_H
#define USS_EXTRA_MEMBER_READER_H
#include "entity_instance.h"
typedef struct ExtraMemberObservation {
    EntityInstance instance;uint64_t manager,unit,row;uint32_t index,parent,kind;
    unsigned char header[72],descriptor[24],fields[20];
} ExtraMemberObservation;
static inline int extra_member_capture(SnapshotRead read,void* user,uint64_t session,
    uint64_t registry,uint64_t manager,uint32_t entity,uint64_t resource,ExtraMemberObservation* output)
{
    ExtraMemberObservation value={0};EntityInstance after={0};unsigned char bucket[8],pointer[8],header_after[72],descriptor_after[24],fields_after[20];
    uint64_t table,units,rows;uint32_t capacity,empty,multiplier,count,i,index=UINT32_MAX;
    if(!read || !output || !resource || !binding_address(manager,72) ||
       !entity_instance_capture(read,user,session,registry,entity,&value.instance) ||
       !read(user,manager,value.header,72))return 0;
    count=binding_u32(value.header+12);table=binding_u64(value.header+32);
    capacity=binding_u32(value.header+40);empty=binding_u32(value.header+44);multiplier=binding_u32(value.header+48);
    units=binding_u64(value.header+56);rows=binding_u64(value.header+64);
    if(!count || count>16384 || count>binding_u32(value.header) || !capacity || capacity>1048576 ||
       (capacity&(capacity-1)) || entity==empty || !binding_address(table,(uint64_t)capacity*8) ||
       !binding_address(units,(uint64_t)count*8) || !binding_address(rows,(uint64_t)count*48))return 0;
    for(i=0;i<capacity && i<128;++i){uint32_t at=(entity*multiplier+i)&(capacity-1);
        if(!snapshot_binding_read(read,user,table+(uint64_t)at*8,bucket,8))return 0;
        if(binding_u32(bucket)==entity){index=binding_u32(bucket+4);break;}
        if(binding_u32(bucket)==empty)return 0;
    }
    if(index>=count || !snapshot_binding_read(read,user,units+(uint64_t)index*8,pointer,8))return 0;
    value.manager=manager;value.index=index;value.unit=binding_u64(pointer);value.row=rows+(uint64_t)index*48;
    if(!snapshot_binding_read(read,user,value.unit,value.descriptor,24) ||
       binding_u32(value.descriptor+8)!=entity || binding_u64(value.descriptor)!=resource ||
       !snapshot_binding_read(read,user,value.row,value.fields,20) ||
       !read(user,manager,header_after,72) || memcmp(value.header,header_after,72) ||
       !snapshot_binding_read(read,user,value.unit,descriptor_after,24) || memcmp(value.descriptor,descriptor_after,24) ||
       !snapshot_binding_read(read,user,value.row,fields_after,20) || memcmp(value.fields,fields_after,20) ||
       !entity_instance_capture(read,user,session,registry,entity,&after) || !entity_instance_equal(&value.instance,&after))return 0;
    value.parent=binding_u32(value.fields+4);value.kind=binding_u32(value.fields+12);*output=value;return 1;
}
#endif
