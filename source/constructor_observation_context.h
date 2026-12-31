/* Native-layout identity proof for a briefly armed observation. No SDK entry or native effect. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_CONTEXT_H
#define USS_CONSTRUCTOR_OBSERVATION_CONTEXT_H
#include "constructor_observation_reader.h"
#include "bound_snapshot.h"
#include "extra_member_reader.h"
typedef struct ConstructorScope {
    uint64_t epoch,game,exe;uint32_t thread,actor,mission,solo;
} ConstructorScope;
typedef struct ConstructorContextPlan {
    uint64_t exe,resource;
    ConstructorIdentity expected;
    BoundSnapshot owner;ExtraMemberObservation member;
    void* scope_user;int (*scope)(void*,ConstructorReadBudget*,ConstructorScope*); /* SDK/session adapter, not a cached success flag. */
} ConstructorContextPlan;
/* The same IO user carries the immutable arm proof and the raw read provider. */
typedef struct ConstructorNativeIo {
    ConstructorContextPlan plan;void* memory_user;
    int (*read)(void*,uint64_t,void*,unsigned);
} ConstructorNativeIo;
static inline int constructor_native_read(void* user,uint64_t at,void* out,unsigned size)
{ConstructorNativeIo* native=user;return native && native->read && native->read(native->memory_user,at,out,size);}
static inline int constructor_budget_read(void* user,uint64_t at,void* out,unsigned size)
{return constructor_read((ConstructorReadBudget*)user,at,out,size);}
static inline int constructor_held_member(ConstructorReadBudget* b,uint64_t manager,uint32_t actor,uint32_t* out)
{
    unsigned char table[20],again[20],bucket[8];uint64_t rows=0,rows2=0;uint32_t cap,empty,mult,index=UINT32_MAX,value=0,value2=0;unsigned i;
    if(!binding_address(manager,0x68) || !constructor_read(b,manager+0x30,table,20))return 0;
    cap=binding_u32(table+8);empty=binding_u32(table+12);mult=binding_u32(table+16);
    if(!cap || cap>1048576 || (cap&(cap-1)) || actor==empty || !binding_address(binding_u64(table),(uint64_t)cap*8))return 0;
    for(i=0;i<cap && i<128;++i){uint32_t slot=(actor*mult+i)&(cap-1);
        if(!constructor_read(b,binding_u64(table)+(uint64_t)slot*8,bucket,8))return 0;
        if(binding_u32(bucket)==actor){index=binding_u32(bucket+4);break;}if(binding_u32(bucket)==empty)return 0;}
    if(index>=16384 || !constructor_read(b,manager+0x60,&rows,8) || !binding_address(rows,((uint64_t)index+1)*0x1d0) ||
       !constructor_read(b,rows+(uint64_t)index*0x1d0,&value,4) || !constructor_read(b,manager+0x30,again,20) || memcmp(table,again,20) ||
       !constructor_read(b,manager+0x60,&rows2,8) || rows!=rows2 || !constructor_read(b,rows+(uint64_t)index*0x1d0,&value2,4) || value!=value2)return 0;
    *out=value;return 1;
}
static inline int constructor_native_context(ConstructorReadBudget* b,ConstructorIdentity* output)
{
    ConstructorNativeIo* native;const ConstructorContextPlan* plan;ConstructorScope first={0},last={0};
    BoundSnapshot owner={0};ExtraMemberObservation member={0};uint64_t roots[4]={0},again[4]={0};uint32_t held=0;unsigned i;
    static const uint32_t offsets[3]={0x3326738,0x3326dc0,0x3326420};
    if(!b || !b->io || !b->io->user || !output)return 0;
    native=b->io->user;plan=&native->plan;
    if(!plan->scope || !plan->resource || !plan->scope(plan->scope_user,b,&first) || first.mission!=1 || first.solo!=1 ||
       first.game!=b->io->game || first.exe!=plan->exe || first.epoch!=plan->expected.epoch || first.actor!=plan->expected.actor || first.thread!=plan->expected.thread ||
       !binding_address(first.game,0x347ce78) || !binding_address(first.exe,0x1b135c0))return 0;
    for(i=0;i<3;++i)if(!constructor_read(b,first.game+offsets[i],&roots[i],8))return 0;
    if(!constructor_read(b,first.exe+0x1b135b8,&roots[3],8) || roots[0]!=plan->owner.binding.manager || roots[1]!=plan->member.manager || roots[3]!=plan->owner.instance.registry)return 0;
    if(!bound_snapshot_capture(constructor_budget_read,b,first.epoch,roots[3],roots[0],first.actor,&owner) ||
       !entity_instance_same_lifetime(&owner.instance,&plan->owner.instance) || !snapshot_binding_equal(&owner.binding,&plan->owner.binding) ||
       binding_u32(owner.row+28)!=plan->expected.selector ||
       !extra_member_capture(constructor_budget_read,b,first.epoch,roots[3],roots[1],plan->expected.weapon,plan->resource,&member) ||
       !entity_instance_same_lifetime(&member.instance,&plan->member.instance) || member.parent!=first.actor ||
       !constructor_held_member(b,roots[2],first.actor,&held) || held!=plan->expected.weapon)return 0;
    if(plan->expected.selector==3){if(binding_u32(owner.row+8)!=held)return 0;}
    else if(plan->expected.selector==EIF163_EXTRA_SELECTOR){
        static const unsigned native_fields[5]={0,4,8,12,16};
        for(i=0;i<5;++i)if(binding_u32(owner.row+native_fields[i])==held)return 0;
    }else return 0;
    for(i=0;i<3;++i)if(!constructor_read(b,first.game+offsets[i],&again[i],8) || roots[i]!=again[i])return 0;
    if(!constructor_read(b,first.exe+0x1b135b8,&again[3],8) || roots[3]!=again[3] ||
       !plan->scope(plan->scope_user,b,&last) || memcmp(&first,&last,sizeof(first)))return 0;
    *output=plan->expected;return 1;
}
#endif
