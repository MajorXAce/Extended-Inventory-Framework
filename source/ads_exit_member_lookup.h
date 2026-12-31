/* Pure extra-member decision for the scoped-exit driver. No native effect or IO. */
#ifndef USS_ADS_EXIT_MEMBER_LOOKUP_H
#define USS_ADS_EXIT_MEMBER_LOOKUP_H
#include "inventory_membership_registry.h"
enum {AEM_NATIVE,AEM_OVERRIDE,AEM_REFUSED};
typedef struct AemFrame {
    uint64_t state,row,descriptor;
    uint32_t actor,selector;
    unsigned thread;
} AemFrame;
typedef struct AemSnapshot {
    uint64_t session,owner_root,state_root,descriptor;
    uint32_t associated_actor;
    unsigned thread,session_ready;
    ExtraSlotEvidence evidence;
} AemSnapshot;
typedef struct AemIo {void* user;int (*capture)(void*,const AemFrame*,AemSnapshot*);} AemIo;
typedef struct AemReceipt {unsigned captures,reason;} AemReceipt;
enum {AEM_NO_WORK,AEM_ARGUMENT,AEM_BEFORE,AEM_IDENTITY,AEM_REGISTRY,AEM_AFTER,AEM_CHANGED,AEM_OK};
static inline int aem_shape(const AemFrame* frame,const AemSnapshot* snapshot)
{
    return snapshot->session_ready && snapshot->session && snapshot->thread==frame->thread &&
        snapshot->state_root==frame->state && binding_address(snapshot->owner_root,0x869ae8) &&
        snapshot->owner_root+0x869ae0==frame->state && snapshot->descriptor==frame->descriptor &&
        snapshot->associated_actor==frame->actor && snapshot->evidence.owner.binding.owner==frame->actor &&
        snapshot->evidence.owner.binding.row==frame->row &&
        snapshot->evidence.owner.instance.session==snapshot->session &&
        binding_u32(snapshot->evidence.owner.row+28)==frame->selector;
}
static inline unsigned aem_resolve(const InventoryMembershipRegistry* registry,const InventorySlotHandle* handle,
    const AemIo* io,const AemFrame* frame,uint32_t* output,AemReceipt* receipt)
{
    AemReceipt proof={0,AEM_NO_WORK};AemSnapshot before={0},after={0};InventoryMemberResult first={0},last={0};
    InventoryMemberQuery query={0};AemFrame captured;InventorySlotHandle expected;unsigned result=AEM_REFUSED;
    if(!frame){proof.reason=AEM_ARGUMENT;goto done;}
    /* Replay native selection unchanged, including native/reserved default cases. */
    if(frame->selector<IMR_FIRST_EXTRA_SELECTOR){result=AEM_NATIVE;goto done;}
    proof.reason=AEM_ARGUMENT;
    if(!registry || !handle || !io || !io->capture || !output || !frame->thread || !frame->actor ||
       frame->actor==UINT32_MAX || frame->selector==UINT32_MAX || !binding_address(frame->state,8) ||
       !binding_address(frame->row,48) || !binding_address(frame->descriptor,24))goto done;
    captured=*frame;frame=&captured;expected=*handle;handle=&expected;
    proof.reason=AEM_BEFORE;++proof.captures;if(!io->capture(io->user,frame,&before))goto done;
    proof.reason=AEM_IDENTITY;if(!aem_shape(frame,&before))goto done;
    query=(InventoryMemberQuery){IMR_OWNED,frame->actor,frame->selector,0,frame->thread,1,before.session};
    proof.reason=AEM_REGISTRY;
    if(imr_lookup(registry,&query,handle,&before.evidence,&first)!=IMR_MEMBER)goto done;
    proof.reason=AEM_AFTER;++proof.captures;if(!io->capture(io->user,frame,&after))goto done;
    proof.reason=AEM_CHANGED;
    if(!aem_shape(frame,&after) || before.session!=after.session || before.owner_root!=after.owner_root ||
       before.state_root!=after.state_root || !entity_instance_same_lifetime(&before.evidence.owner.instance,&after.evidence.owner.instance) ||
       !entity_instance_same_lifetime(&before.evidence.member,&after.evidence.member) ||
       !snapshot_binding_equal(&before.evidence.owner.binding,&after.evidence.owner.binding) ||
       memcmp(before.evidence.owner.row,after.evidence.owner.row,sizeof before.evidence.owner.row) ||
       memcmp(before.evidence.descriptor,after.evidence.descriptor,sizeof before.evidence.descriptor) ||
       before.evidence.parent!=after.evidence.parent ||
       imr_lookup(registry,&query,handle,&after.evidence,&last)!=IMR_MEMBER ||
       first.member!=last.member || first.member_registration!=last.member_registration ||
       !imr_handle_equal(first.handle,last.handle))goto done;
    *output=last.member;proof.reason=AEM_OK;result=AEM_OVERRIDE;
done:
    if(receipt)*receipt=proof;return result;
}
#endif
