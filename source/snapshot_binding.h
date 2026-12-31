/* Fixed-build layout, guarded read callback only. Not a native hook or spawn ID. */
#ifndef USS_SNAPSHOT_BINDING_H
#define USS_SNAPSHOT_BINDING_H
#include <stdint.h>
#include <string.h>
typedef int (*SnapshotRead)(void*,uint64_t,void*,unsigned);
typedef struct SnapshotBinding {
    uint64_t manager,row,descriptor;uint32_t owner,index;
    unsigned char table[20],arrays[24],identity[24];
} SnapshotBinding;
static inline uint32_t binding_u32(const void* p){uint32_t v;memcpy(&v,p,4);return v;}
static inline uint64_t binding_u64(const void* p){uint64_t v;memcpy(&v,p,8);return v;}
static inline int binding_address(uint64_t p,uint64_t size)
{return p>=0x10000 && p<=UINT64_C(0x00007fffffffffff) && size<=UINT64_C(0x00007fffffffffff)-p;}
static inline int snapshot_binding_read(SnapshotRead read,void* user,uint64_t address,void* out,unsigned size)
{
    unsigned char temporary[24];
    if(!read || size>sizeof(temporary) || !binding_address(address,size) || !read(user,address,temporary,size))return 0;
    memcpy(out,temporary,size);return 1;
}
static inline int snapshot_binding_resolve(SnapshotRead read,void* user,uint64_t manager,uint32_t owner,SnapshotBinding* output)
{
    SnapshotBinding value={0};unsigned char bucket[8],pointer[8],check[24];
    uint32_t capacity,empty,multiplier,probe,index=UINT32_MAX;uint64_t data,descriptors,rows;
    if(!output || !owner || owner==UINT32_MAX || !binding_address(manager,0x58))return 0;
    value.manager=manager;value.owner=owner;
    if(!snapshot_binding_read(read,user,manager+0x28,value.table,20))return 0;
    data=binding_u64(value.table);capacity=binding_u32(value.table+8);
    empty=binding_u32(value.table+12);multiplier=binding_u32(value.table+16);
    if(!capacity || capacity>4096 || (capacity&(capacity-1)) || owner==empty || !binding_address(data,(uint64_t)capacity*8))return 0;
    for(probe=0;probe<capacity && probe<128;++probe){
        uint32_t position=(owner*multiplier+probe)&(capacity-1);
        if(!snapshot_binding_read(read,user,data+(uint64_t)position*8,bucket,8))return 0;
        if(binding_u32(bucket)==owner){index=binding_u32(bucket+4);break;}
        if(binding_u32(bucket)==empty)return 0;
    }
    if(index==UINT32_MAX || index>=4096 || !snapshot_binding_read(read,user,manager+0x40,value.arrays,24))return 0;
    descriptors=binding_u64(value.arrays);rows=binding_u64(value.arrays+16);
    if(!binding_address(descriptors,((uint64_t)index+1)*8) || !binding_address(rows,((uint64_t)index+1)*48) ||
        !snapshot_binding_read(read,user,descriptors+(uint64_t)index*8,pointer,8))return 0;
    value.descriptor=binding_u64(pointer);value.index=index;value.row=rows+(uint64_t)index*48;
    if(!snapshot_binding_read(read,user,value.descriptor,value.identity,24) || binding_u32(value.identity+8)!=owner)return 0;
    /* Detect table/array movement during lookup. Later samples must resolve again. */
    if(!snapshot_binding_read(read,user,manager+0x28,check,20) || memcmp(check,value.table,20) ||
        !snapshot_binding_read(read,user,manager+0x40,check,24) || memcmp(check,value.arrays,24))return 0;
    *output=value;return 1;
}
#endif
