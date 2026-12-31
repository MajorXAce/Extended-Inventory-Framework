/* Read-only composition from the replay frame to the registry/SDK resolver.
 * Platform owns code qualification, publication, immutable binding lifetime and owner thread. */
#ifndef USS_ADS_EXIT_REPLAY_LOOKUP_H
#define USS_ADS_EXIT_REPLAY_LOOKUP_H
#include "ads_exit_replay_capture.h"
#include "ads_exit_member_sdk.h"
typedef struct AemReplaySlot {uint32_t selector;InventorySlotHandle handle;} AemReplaySlot;
typedef struct AemReplayBinding {
 ConstructorSdkScope scope;const InventoryMembershipRegistry* registry;
 uintptr_t expected_return;unsigned count;AemReplaySlot slots[IMR_CAPACITY];
} AemReplayBinding;
typedef struct AemReplayProof {unsigned reason;AemReceipt decision;ConstructorReadBudget reads[2];uint32_t member;} AemReplayProof;
enum {AEM_REPLAY_NATIVE,AEM_REPLAY_CONTEXT,AEM_REPLAY_SLOT,AEM_REPLAY_LOOKUP,AEM_REPLAY_OK};
static inline uint64_t aem_replay_resolve(const AemReplayBinding* binding,const AemReplayCapture* capture,AemReplayProof* output)
{
 AemReplayProof proof={0};AemSdk sdk={0};AemIo io;InventorySlotHandle pinned_slot={0};unsigned found=0;uint64_t result=0;
 if(!capture||capture->selector<IMR_FIRST_EXTRA_SELECTOR||capture->selector>=UINT32_MAX)goto done;
 proof.reason=AEM_REPLAY_CONTEXT;
 if(!binding||!binding->registry||!binding->expected_return||capture->caller!=binding->expected_return||
    !binding->scope.thread_id||binding->scope.thread_id(binding->scope.thread_user)!=binding->scope.thread||
    !binding->scope.epoch||!*binding->scope.epoch||binding->count>IMR_CAPACITY||
    binding->registry->thread!=binding->scope.thread||binding->registry->retired)goto done;
 proof.reason=AEM_REPLAY_SLOT;
 for(unsigned i=0;i<binding->count;++i)if(binding->slots[i].selector==capture->selector){pinned_slot=binding->slots[i].handle;++found;}
 if(found!=1)goto done;
 sdk.scope=binding->scope;sdk.registry=binding->registry;sdk.expected=pinned_slot;
 /* The binding outlives co-op role changes, so this lookup is held to the session it starts under. */
 if(sdk.scope.api&&sdk.scope.api->session)sdk.scope.api->session(sdk.scope.mod,&sdk.scope.armed_session);
 sdk.call.lookup=(AemFrame){capture->gpr[13],capture->gpr[1],capture->gpr[11],pinned_slot.owner,(uint32_t)capture->selector,binding->scope.thread};
 sdk.call.input_row=capture->gpr[10];
 io=(AemIo){&sdk,aem_sdk_capture};proof.reason=AEM_REPLAY_LOOKUP;
 if(aem_resolve(binding->registry,&pinned_slot,&io,&sdk.call.lookup,&proof.member,&proof.decision)==AEM_OVERRIDE){
  result=AEM_REPLAY_TAG|proof.member;proof.reason=AEM_REPLAY_OK;
 }
 proof.reads[0]=sdk.budgets[0];proof.reads[1]=sdk.budgets[1];
done:
 if(output)*output=proof;return result;
}
#endif
