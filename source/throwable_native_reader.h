#ifndef EIF_THROWABLE_NATIVE_READER_H
#define EIF_THROWABLE_NATIVE_READER_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "r829_publication.h"
#include "native_layout.h"

#define TNR_ACTION UINT64_C(0x1900000002)
enum { TNR_CATEGORY=2, TNR_ACTIONS=97, TNR_INDEX=25, TNR_LIMIT=16 };
typedef struct TnrLayout {
    uintptr_t root_cell, manager_cell;
    uint32_t lane_base, lane_stride, copy_size, total, records, device;
    uint32_t bindings, states, state_records, lane_end;
} TnrLayout;
typedef int (*TnrRead)(void*,uintptr_t,void*,size_t);
typedef uintptr_t (*TnrResolve)(void*,uintptr_t,uint64_t);
typedef struct TnrReader {
    TnrRead read;
    TnrResolve resolve;
    void* context;
    R829Publication* publisher;
    TnrLayout layout;
} TnrReader;
typedef struct TnrNativeRow {
    unsigned char flag,pad[3];
    float level,held,since;
} TnrNativeRow;
typedef struct TnrBinding {
    uint32_t descriptor,related,type,rule;
    float seconds;
} TnrBinding;
typedef struct TnrHash {
    uintptr_t entries;
    uint32_t capacity,empty,multiplier;
} TnrHash;
typedef struct TnrSample {
    uintptr_t root, lane, binding;
    uint64_t publication, incarnation;
    uint32_t actor, device, consumed;
    TnrBinding desc;
    TnrNativeRow total, button;
} TnrSample;

static inline int tnr_read(const TnrReader* reader,uintptr_t address,void* out,size_t size)
{
    return address && size && address<=UINTPTR_MAX-size && reader->read(reader->context,address,out,size);
}

static inline int tnr_at(const TnrReader* reader,uintptr_t address,size_t offset,void* out,size_t size)
{
    return address<=UINTPTR_MAX-offset && tnr_read(reader,address+offset,out,size);
}

static inline int tnr_hash(const TnrReader* reader,uintptr_t root,uint32_t at,TnrHash* map)
{
    /* Both native hash headers have 20 payload bytes before the next field. */
    return tnr_at(reader,root,at,map,20) && map->entries && map->capacity &&
        map->capacity<=1048576 && !(map->capacity&(map->capacity-1));
}

static inline uintptr_t tnr_entry(const TnrReader* reader,const TnrHash* map,uint32_t key,size_t stride,
                                  uint32_t* present)
{
    *present=0;
    for(uint32_t probe=0;probe<map->capacity && probe<128;++probe){
        const size_t offset=(size_t)((key*map->multiplier+probe)&(map->capacity-1))*stride;
        uint32_t found;
        if(!tnr_at(reader,map->entries,offset,&found,sizeof found))return 0;
        if(found==key){*present=1;return map->entries+offset;}
        if(found==map->empty)return map->entries+offset;
    }
    return 0;
}

static inline uint32_t tnr_lane_capacity(uint32_t base,uint32_t stride,uint32_t end)
{
    return eif_avatar_lane_capacity(base,stride,end);
}

static inline int tnr_lane_matches(const TnrLayout* layout, uintptr_t manager,
                                   uint32_t lane_index, uintptr_t lane)
{
    if (!manager || lane_index>=TNR_LIMIT ||
        lane_index>=tnr_lane_capacity(layout->lane_base,layout->lane_stride,layout->lane_end))
        return 0;
    const size_t offset=(size_t)layout->lane_base+(size_t)layout->lane_stride*lane_index;
    return layout->copy_size && offset<=layout->lane_end &&
           layout->copy_size<=layout->lane_end-offset &&
           manager<=UINTPTR_MAX-offset-layout->copy_size && lane==manager+offset;
}

static inline int tnr_sample(const TnrReader* reader,uint32_t actor,uint64_t incarnation,
                             uint32_t lane_index,uintptr_t lane,TnrSample* out)
{
    const TnrLayout* layout=&reader->layout;
    const size_t action=TNR_CATEGORY*TNR_ACTIONS+TNR_INDEX;
    const uint32_t key=(TNR_CATEGORY<<16)|TNR_INDEX;
    TnrSample sample={0};
    TnrHash bindings={0}, states={0};
    TnrNativeRow root_button={0};
    uintptr_t manager=0, root_now=0;
    uint32_t present=0, count=0, state_index=0;
    if(!reader->publisher || !reader->resolve || !actor || !incarnation || lane_index>=TNR_LIMIT ||
       !tnr_read(reader,layout->manager_cell,&manager,sizeof manager) ||
       !tnr_read(reader,layout->root_cell,&sample.root,sizeof sample.root))return 0;
    if(!tnr_lane_matches(layout,manager,lane_index,lane))return 0;
    sample.publication=r829_pub_snapshot(reader->publisher,sample.root);
    if(!sample.publication || !tnr_at(reader,sample.root,layout->device,&sample.device,sizeof sample.device) ||
       !tnr_hash(reader,sample.root,layout->bindings,&bindings) ||
       !tnr_hash(reader,sample.root,layout->states,&states))return 0;
    const uintptr_t entry=tnr_entry(reader,&bindings,key,0x148,&present);
    if(!entry || !present || !tnr_at(reader,entry,4,&count,sizeof count) || !count || count>TNR_LIMIT)return 0;
    sample.binding=reader->resolve(reader->context,sample.root,TNR_ACTION);
    if(entry>UINTPTR_MAX-8 || sample.binding<entry+8 ||
       (sample.binding-entry-8)%sizeof(TnrBinding))return 0;
    const size_t index=(sample.binding-entry-8)/sizeof(TnrBinding);
    if(index>=count || !tnr_read(reader,sample.binding,&sample.desc,sizeof sample.desc) ||
       sample.desc.descriptor>>20==0xfff ||
       !isfinite(sample.desc.seconds))return 0;
    const uintptr_t state=tnr_entry(reader,&states,key,8,&present);
    if(!state || (present && (!tnr_at(reader,state,4,&state_index,sizeof state_index) ||
       state_index>=states.capacity ||
       !tnr_at(reader,sample.root,(size_t)layout->state_records+24ull*state_index,
               &sample.consumed,sizeof sample.consumed))) || sample.consumed>2)return 0;
    const size_t button=(size_t)layout->records+action*0x200+index*32;
    if(button+sizeof sample.button>layout->copy_size ||
       !tnr_at(reader,lane,button,&sample.button,sizeof sample.button) ||
       !tnr_at(reader,sample.root,button,&root_button,sizeof root_button) ||
       memcmp(&sample.button,&root_button,sizeof root_button) ||
       !tnr_at(reader,lane,(size_t)layout->total+action*32,&sample.total,sizeof sample.total) ||
       !isfinite(sample.total.level) || !isfinite(sample.button.level) ||
       !isfinite(sample.button.held) || !isfinite(sample.button.since) ||
       sample.button.held<0.0f || sample.button.since<0.0f ||
       !tnr_read(reader,layout->root_cell,&root_now,sizeof root_now) || root_now!=sample.root ||
       r829_pub_snapshot(reader->publisher,root_now)!=sample.publication)return 0;
    sample.actor=actor;
    sample.incarnation=incarnation;
    sample.lane=lane;
    *out=sample;
    return 1;
}
#endif
