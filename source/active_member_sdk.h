/* Private read-only platform context for the direct native lookup prototype.
 * Reuses the tested local SDK scope reader; no camera observations or hook effects.
 * Exact image/site pins and trusted extraction of the native frame remain caller gates. */
#ifndef USS_ACTIVE_MEMBER_SDK_H
#define USS_ACTIVE_MEMBER_SDK_H
#include "active_member_authority.h"
#include "constructor_observation_sdk.h"
enum { ACTIVE_SDK_READ_LIMIT=128,ACTIVE_SDK_BYTE_LIMIT=8192 };
typedef struct ActiveMemberFrame {ActiveMemberInput member;uint64_t action_manager;uint32_t action_index;} ActiveMemberFrame;
typedef struct ActiveMemberSdk {ConstructorSdkScope scope;const ExtraSlotState* slot;} ActiveMemberSdk;
typedef struct ActiveSdkBudget {ActiveMemberSdk* context;unsigned calls,bytes,failed;} ActiveSdkBudget;
static inline int active_sdk_read(void* user,uint64_t address,void* out,unsigned size)
{
    ActiveSdkBudget* b=user;
    if(!b || !b->context || !b->context->scope.api || !b->context->scope.api->read || !out || !size || b->failed ||
       !binding_address(address,size) || b->calls>=ACTIVE_SDK_READ_LIMIT || b->bytes>ACTIVE_SDK_BYTE_LIMIT || size>ACTIVE_SDK_BYTE_LIMIT-b->bytes){if(b)b->failed=1;return 0;}
    ++b->calls;b->bytes+=size;
    if(b->context->scope.api->read((uintptr_t)address,out,size)){b->failed=1;return 0;}return 1;
}
/* Verify the action registry, not just an arbitrary descriptor containing owner. */
static inline int active_sdk_action(ActiveSdkBudget* b,uint64_t manager,uint32_t owner,uint32_t expected_index,uint64_t expected_descriptor)
{
    unsigned char table[20],bucket[8],identity[24];uint32_t count,cap,empty,mult,index=UINT32_MAX;uint64_t descriptor=0;unsigned i;
    if(!binding_address(manager,0x118) || !active_sdk_read(b,manager+0x70,&count,4) || !count || count>4096 || expected_index>=count ||
       !active_sdk_read(b,manager+0xf8,table,20))return 0;
    cap=binding_u32(table+8);empty=binding_u32(table+12);mult=binding_u32(table+16);
    if(!cap || cap>4096 || (cap&(cap-1)) || owner==empty || !binding_address(binding_u64(table),(uint64_t)cap*8))return 0;
    for(i=0;i<cap && i<128;++i){uint32_t pos=(owner*mult+i)&(cap-1);
        if(!active_sdk_read(b,binding_u64(table)+(uint64_t)pos*8,bucket,8))return 0;
        if(binding_u32(bucket)==owner){index=binding_u32(bucket+4);break;}if(binding_u32(bucket)==empty)return 0;}
    /* Native 1286435: mov rax,[r13+rax*8+0x110]; inline pointer entries, not a pointer to a table. */
    if(index!=expected_index || index>=count || !binding_address(manager,0x110+((uint64_t)index+1)*8) ||
       !active_sdk_read(b,manager+0x110+(uint64_t)index*8,&descriptor,8) || descriptor!=expected_descriptor ||
       !snapshot_binding_read(active_sdk_read,b,descriptor,identity,24) || binding_u32(identity+8)!=owner)return 0;
    return 1;
}
static inline int active_member_sdk_resolve(ActiveMemberSdk* context,const ActiveMemberFrame* frame,uint32_t* output,ActiveSdkBudget* receipt)
{
    ActiveSdkBudget budget={0};ConstructorReadIo io={0};ConstructorReadBudget sampled={0};ConstructorScope before={0},after={0};
    ConstructorSdkScope scope;ExtraSlotEvidence registered={0};ActiveMemberRead member_reads={0};uint64_t roots[5]={0},again[5]={0},registration;uint32_t held=0,member=0;unsigned i;int ok=0;
    static const uint32_t offsets[4]={0x3326738,0x3326dc0,0x3326d20,0x3326420};const char* build;
    budget.context=context;
    if(!context || !frame || !output || !context->slot || frame->member.selector!=extra_slot_selector(context->slot) || context->slot->phase!=EXTRA_BOUND ||
       !uss_sdk_compatible(context->scope.api) || !context->scope.api->build_id || !context->scope.api->read ||
       !context->scope.thread_id || context->scope.thread_id(context->scope.thread_user)!=context->scope.thread)goto done;
    build=context->scope.api->build_id();if(!build || strcmp(build,"25480438"))goto done;
    registration=context->slot->registration;registered=context->slot->evidence;
    /* The context outlives co-op role changes, so this call is held to the session it starts under. */
    scope=context->scope;if(!scope.api->session)goto done;
    scope.api->session(scope.mod,&scope.armed_session);
    io.user=&budget;io.game=context->scope.game;io.read=active_sdk_read;sampled.io=&io;
    if(!constructor_sdk_scope(&scope,&sampled,&before) || before.actor!=frame->member.request_actor)goto done;
    for(i=0;i<4;++i)if(!active_sdk_read(&budget,before.game+offsets[i],&roots[i],8))goto done;
    if(!active_sdk_read(&budget,before.exe+0x1b135b8,&roots[4],8) || roots[0]!=frame->member.manager || roots[2]!=frame->action_manager ||
       roots[4]!=context->slot->evidence.owner.instance.registry ||
       !active_sdk_action(&budget,roots[2],before.actor,frame->action_index,frame->member.action_descriptor) ||
       !constructor_held_member(&sampled,roots[3],before.actor,&held) || held!=context->slot->evidence.member.entity)goto done;
    member_reads=(ActiveMemberRead){active_sdk_read,&budget,0,0,0};
    if(!active_member_resolve(&member_reads,context->slot,before.epoch,roots[4],roots[1],&frame->member,&member) ||
       !active_sdk_action(&budget,roots[2],before.actor,frame->action_index,frame->member.action_descriptor) ||
       !constructor_held_member(&sampled,roots[3],before.actor,&held) || held!=member)goto done;
    for(i=0;i<4;++i)if(!active_sdk_read(&budget,before.game+offsets[i],&again[i],8) || again[i]!=roots[i])goto done;
    if(!active_sdk_read(&budget,before.exe+0x1b135b8,&again[4],8) || again[4]!=roots[4] ||
       !constructor_sdk_scope(&scope,&sampled,&after) || memcmp(&before,&after,sizeof(before)) || budget.failed || sampled.failed ||
       !constructor_sdk_observation_final(&scope,&sampled,before.epoch,before.thread) || budget.failed || sampled.failed ||
       context->slot->registration!=registration || context->slot->phase!=EXTRA_BOUND ||
       !extra_slot_current(context->slot,&registered))goto done;
    *output=member;ok=1;
done:
    if(receipt)*receipt=budget;return ok;
}
#endif
