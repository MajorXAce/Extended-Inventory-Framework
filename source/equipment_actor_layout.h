#ifndef EIF_EQUIPMENT_ACTOR_LAYOUT_H
#define EIF_EQUIPMENT_ACTOR_LAYOUT_H
#include "native_layout.h"
#include "equipment_site_pins.h"

typedef struct EwiActorLayout {
    uint32_t flags,select,capacity;
} EwiActorLayout;

static inline int ewi_actor_window(EifLayoutRead read,void* user,uint64_t game,size_t size,
    uint32_t rva,const unsigned char* expected,unsigned length,unsigned operand)
{
    unsigned char actual[32];
    return length<=sizeof actual && rva<=size && length<=size-rva &&
        read(user,game+rva,actual,length) &&
        !memcmp(actual,expected,operand) &&
        !memcmp(actual+operand+4,expected+operand+4,length-operand-4);
}

static inline int ewi_actor_layout(EifLayoutRead read,void* user,uint64_t game,size_t size,
    EwiActorLayout* result)
{
    static const EifLayoutSite flags={0x4DBB66,3,{0x49,0x8b,0x91}};
    static const EifLayoutSite mode={0xA51AE1,4,{0x42,0x8b,0x84,0x10}};
    static const EifLayoutSite select={0xA51EB9,6,{0xf3,0x41,0x0f,0x10,0x84,0x29}};
    static const EifLayoutSite lane={0xA3E829,3,{0x4d,0x8d,0x86}};
    static const EifLayoutSite publisher={0x12F7FDC,3,{0x48,0x8d,0x9e}};
    static const EifLayoutSite action={0x61862B,3,{0x48,0x8d,0x8e}};
    static const EifLayoutSite stride_site={0xA3E830,3,{0x48,0x69,0xd0}};
    static const EifLayoutSite copy_stride_site={0x12F7FE3,3,{0x48,0x69,0xc8}};
    EwiActorLayout current;
    uint32_t second,lane_base,published_base,action_end,stride,copy_stride;
    if(!eif_layout_displacement(read,user,game,size,&flags,&current.flags) ||
       !eif_layout_displacement(read,user,game,size,&mode,&second) ||
       !eif_layout_displacement(read,user,game,size,&select,&current.select) ||
       !eif_layout_displacement(read,user,game,size,&lane,&lane_base) ||
       !eif_layout_displacement(read,user,game,size,&publisher,&published_base) ||
       !eif_layout_displacement(read,user,game,size,&action,&action_end) ||
       !eif_layout_displacement(read,user,game,size,&stride_site,&stride) ||
       !eif_layout_displacement(read,user,game,size,&copy_stride_site,&copy_stride) ||
       lane_base!=published_base || stride!=0xa7aec || copy_stride!=stride ||
       action_end>0x2000000u || current.flags!=action_end+0xbb0 ||
       !(current.capacity=eif_avatar_lane_capacity(lane_base,stride,action_end)) ||
       current.flags>0x2000000u || (current.flags&7) || second!=current.flags+8 ||
       lane_base>0x2000000u || current.select!=lane_base+0x32c ||
       !ewi_actor_window(read,user,game,size,0xA51AE1,ewi_r842_actor_mode,
                        sizeof ewi_r842_actor_mode,4) ||
       !ewi_actor_window(read,user,game,size,0xA51EAD,ewi_r842_actor_select,
                        sizeof ewi_r842_actor_select,18))return 0;
    *result=current;
    return 1;
}
#endif
