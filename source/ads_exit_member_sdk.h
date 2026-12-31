/* Bounded read-only snapshot provider for the scoped-exit caller. No hook/native call. */
#ifndef USS_ADS_EXIT_MEMBER_SDK_H
#define USS_ADS_EXIT_MEMBER_SDK_H
#include "ads_exit_member_lookup.h"
#include "constructor_observation_sdk.h"
typedef struct AemSdkCall {AemFrame lookup;uint64_t input_row;} AemSdkCall;
typedef struct AemSdk {
    ConstructorSdkScope scope;
    const InventoryMembershipRegistry* registry;
    InventorySlotHandle expected;
    AemSdkCall call;
    unsigned attempts,failed;
    ConstructorReadBudget budgets[2];
} AemSdk;
/* Escaping budget copies are counters/source diagnostics, never callback proof.
 * The local io dies here; copied avatar.user must not retain that borrow. */
static inline void aem_sdk_detach_receipt(ConstructorReadBudget* b)
{b->io=NULL;b->avatar.valid=0;b->avatar.read=NULL;b->avatar.user=NULL;b->scope_user=NULL;b->scope_final=NULL;}
static inline int aem_sdk_read(void* user,uint64_t address,void* output,unsigned bytes)
{return constructor_sdk_read(user,address,output,bytes);}
static inline int aem_sdk_action(ConstructorReadBudget* b,uint64_t manager,uint64_t input_row,
    uint64_t descriptor,uint32_t actor)
{
    uint32_t count=0,again=0;uint64_t index,pointer=0,after=0;unsigned char identity[24],recheck[24];
    if(!binding_address(manager,0x118)||input_row<manager||(input_row-manager)%0x1238)return 0;
    index=(input_row-manager)/0x1238;
    if(!constructor_read(b,manager+0x70,&count,4)||!count||count>4096||index>=count||
       !binding_address(manager+0x110+index*8,8)||
       !constructor_read(b,manager+0x110+index*8,&pointer,8)||pointer!=descriptor||
       !snapshot_binding_read(constructor_budget_read,b,descriptor,identity,24)||binding_u32(identity+8)!=actor||
       !constructor_read(b,manager+0x70,&again,4)||again!=count||
       !constructor_read(b,manager+0x110+index*8,&after,8)||after!=pointer||
       !snapshot_binding_read(constructor_budget_read,b,descriptor,recheck,24)||memcmp(identity,recheck,24))return 0;
    return 1;
}
static inline int aem_sdk_capture(void* user,const AemFrame* frame,AemSnapshot* output)
{
    AemSdk* sdk=user;ConstructorReadBudget* b;ConstructorReadIo io;
    ConstructorScope before={0},after={0};AemSnapshot value={0};ExtraMemberObservation member={0};
    const InventoryRegistryEntry* item;uint64_t roots[6]={0},again[6]={0},registration;unsigned n,index;
    static const uint32_t offsets[5]={0x347cf18,0x347ce70,0x3326738,0x3326dc0,0x3326d20};
    if(!sdk||!frame||!output||!sdk->scope.thread_id||
       sdk->scope.thread_id(sdk->scope.thread_user)!=sdk->scope.thread||frame->thread!=sdk->scope.thread)return 0;
    if(sdk->failed||sdk->attempts>=2)return 0;
    index=sdk->attempts++;b=&sdk->budgets[index];*b=(ConstructorReadBudget){0};
    if(!sdk->registry||sdk->registry->retired||sdk->registry->thread!=sdk->scope.thread||
       sdk->expected.owner!=frame->actor||sdk->expected.index>=IMR_CAPACITY||sdk->scope.game_size<0x347cf20||
       !binding_address(sdk->scope.game,0x347cf20))goto fail;
    if(frame->state!=sdk->call.lookup.state||frame->row!=sdk->call.lookup.row||frame->descriptor!=sdk->call.lookup.descriptor||
       frame->actor!=sdk->call.lookup.actor||frame->selector!=sdk->call.lookup.selector||frame->thread!=sdk->call.lookup.thread)goto fail;
    item=&sdk->registry->entries[sdk->expected.index];
    if(!item->used||item->selector!=frame->selector||!item->state||item->state->phase!=EXTRA_BOUND||
       item->serial!=sdk->expected.serial||sdk->registry->incarnation!=sdk->expected.incarnation||
       sdk->registry->session!=sdk->expected.session||sdk->registry->owner.binding.owner!=sdk->expected.owner)goto fail;
    registration=item->registration;
    if(item->state->registration!=registration)goto fail;
    io=(ConstructorReadIo){&sdk->scope,sdk->scope.game,aem_sdk_read,NULL};b->io=&io;
    if(!constructor_sdk_scope(&sdk->scope,b,&before)||before.actor!=frame->actor||before.thread!=frame->thread)goto fail;
    for(n=0;n<5;++n)if(!constructor_read(b,before.game+offsets[n],&roots[n],8))goto fail;
    if(!constructor_read(b,before.exe+0x1b135b8,&roots[5],8)||
       !binding_address(roots[0],0x869ae8)||roots[0]+0x869ae0!=roots[1]||roots[1]!=frame->state||
       roots[2]!=sdk->registry->owner.binding.manager||roots[5]!=sdk->registry->owner.instance.registry||
       !aem_sdk_action(b,roots[4],sdk->call.input_row,frame->descriptor,frame->actor)||
       !bound_snapshot_capture(constructor_budget_read,b,before.epoch,roots[5],roots[2],frame->actor,&value.evidence.owner)||
       value.evidence.owner.binding.row!=frame->row||binding_u32(value.evidence.owner.row+28)!=frame->selector||
       !extra_member_capture(constructor_budget_read,b,before.epoch,roots[5],roots[3],item->state->evidence.member.entity,
           binding_u64(item->state->evidence.descriptor),&member))goto fail;
    value.evidence.member=member.instance;memcpy(value.evidence.descriptor,member.descriptor,24);
    value.evidence.parent=member.parent;value.evidence.complete=1;
    if(!extra_slot_current(item->state,&value.evidence)||
       !aem_sdk_action(b,roots[4],sdk->call.input_row,frame->descriptor,frame->actor))goto fail;
    for(n=0;n<5;++n)if(!constructor_read(b,before.game+offsets[n],&again[n],8)||roots[n]!=again[n])goto fail;
    if(!constructor_read(b,before.exe+0x1b135b8,&again[5],8)||roots[5]!=again[5]||
       !constructor_sdk_scope(&sdk->scope,b,&after)||memcmp(&before,&after,sizeof before)||b->failed||
       !constructor_sdk_observation_final(&sdk->scope,b,before.epoch,before.thread)||b->failed||
       item->registration!=registration||item->state->registration!=registration||!item->used||
       !extra_slot_current(item->state,&value.evidence)||
       item->serial!=sdk->expected.serial||sdk->registry->incarnation!=sdk->expected.incarnation||sdk->registry->retired)goto fail;
    value.session=before.epoch;value.owner_root=roots[0];value.state_root=roots[1];value.descriptor=frame->descriptor;
    value.associated_actor=before.actor;value.thread=before.thread;value.session_ready=1;*output=value;aem_sdk_detach_receipt(b);return 1;
fail:
    aem_sdk_detach_receipt(b);sdk->failed=1;return 0;
}
#endif
