/* Focused read proof for the native index getter. No action-state/interaction
 * scans, no native effects, no output mutation on failure. Native index is an
 * input; still verify its descriptor, row, owner generation and registered member. */
#ifndef USS_EXTRA_GETTER_RESOLVE_H
#define USS_EXTRA_GETTER_RESOLVE_H
#include "extra_member_reader.h"
#include "extra_slot_state.h"
static inline int extra_getter_resolve(SnapshotRead read,void* user,const ExtraSlotState* state,
    uint64_t epoch,uint64_t registry,uint64_t member_manager,uint64_t manager,uint32_t index,uint32_t* output)
{
    ExtraSlotEvidence current={0};ExtraMemberObservation member={0};EntityInstance owner_after={0};
    unsigned char arrays[24],again[48],pointer[8];uint64_t descriptors,rows,descriptor,row;
    if(!read || !output || !state || state->phase!=EXTRA_BOUND || epoch!=state->evidence.owner.instance.session ||
       manager!=state->evidence.owner.binding.manager || index!=state->evidence.owner.binding.index ||
       !entity_instance_capture(read,user,epoch,registry,state->evidence.owner.binding.owner,&current.owner.instance) ||
       !snapshot_binding_read(read,user,manager+0x40,arrays,24))return 0;
    descriptors=binding_u64(arrays);rows=binding_u64(arrays+16);
    if(index>=4096 || !binding_address(descriptors,((uint64_t)index+1)*8) || !binding_address(rows,((uint64_t)index+1)*48) ||
       !snapshot_binding_read(read,user,descriptors+(uint64_t)index*8,pointer,8))return 0;
    descriptor=binding_u64(pointer);row=rows+(uint64_t)index*48;
    current.owner.binding=state->evidence.owner.binding;
    if(descriptor!=current.owner.binding.descriptor || row!=current.owner.binding.row ||
       !snapshot_binding_read(read,user,manager+0x28,current.owner.binding.table,20) ||
       !snapshot_binding_read(read,user,descriptor,current.owner.binding.identity,24) ||
       !read(user,row,current.owner.row,48))return 0;
    memcpy(current.owner.binding.arrays,arrays,24);
    if(!extra_member_capture(read,user,epoch,registry,member_manager,state->evidence.member.entity,
        binding_u64(state->evidence.descriptor),&member) || member.kind!=2)return 0;
    current.member=member.instance;memcpy(current.descriptor,member.descriptor,24);current.parent=member.parent;current.complete=1;
    if(!extra_slot_current(state,&current) ||
       !snapshot_binding_read(read,user,manager+0x28,again,20) || memcmp(again,current.owner.binding.table,20) ||
       !snapshot_binding_read(read,user,manager+0x40,again,24) || memcmp(arrays,again,24) ||
       !snapshot_binding_read(read,user,descriptors+(uint64_t)index*8,pointer,8) || binding_u64(pointer)!=descriptor ||
       !snapshot_binding_read(read,user,descriptor,again,24) || memcmp(again,current.owner.binding.identity,24) ||
       !read(user,row,again,48) || memcmp(again,current.owner.row,48) ||
       !entity_instance_capture(read,user,epoch,registry,state->evidence.owner.binding.owner,&owner_after) ||
       !entity_instance_equal(&current.owner.instance,&owner_after))return 0;
    *output=member.instance.entity;return 1;
}
#endif
