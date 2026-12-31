/* SDK-facing fresh producer for the controlled local prototype. All reads use
 * existing guarded readers. No root scans, native calls, writes or pair state. */
#ifndef USS_EXTRA_PLATFORM_READER_H
#define USS_EXTRA_PLATFORM_READER_H
#include "primary_readiness.h"
#include "pair_member.h"
#include "extra_member_reader.h"
#include "extra_slot_state.h"
#include "eif_session.h"
typedef struct ExtraPlatformCapture {
    ExtraSlotEvidence evidence;Inventory inventory;UssPrimaryFields action;
    uint64_t self_peer;unsigned valid,read_calls,read_bytes,interaction_admissible;
    uint32_t interaction_zone,interaction_tail;unsigned char interaction_gate;
    unsigned owned_pickup_frame; /* Only the owning pickup frame may qualify this. */
} ExtraPlatformCapture;
typedef struct ExtraPlatformReader {
    const HfApi* api;HfMod* mod;
    uintptr_t game,exe;size_t game_size,exe_size;
    uint64_t epoch;uint32_t member;uint64_t resource;
    ExtraPlatformCapture last;
    const char* failure;
    uint32_t extra_selector;
} ExtraPlatformReader;
static inline int extra_platform_read(void* user,uint64_t address,void* output,unsigned size)
{return get((Reader*)user,(uintptr_t)address,output,size);}
static inline int extra_platform_capture(ExtraPlatformReader* platform,ExtraPlatformCapture* output)
{
    ExtraPlatformCapture result={0};ExtraMemberObservation member={0};BoundSnapshot owner={0};
    Inventory after={0};Reader reader={0};UssMemberEvidence interaction={0};
    HfSession session_before={0},session_after={0};uint64_t registry,registry_after,self,host,local,local_after,self_after,host_after;
    ExtraMemberObservation member_after={0};UssPrimaryFields action_after={0};
    uint32_t count,count_after,expected_held=0;size_t game_size=0,exe_size=0;
    if(!platform || !output)return 0;
    memset(&platform->last,0,sizeof(platform->last));platform->failure="CONTRACT";
    if(!platform->api || !platform->mod || !uss_sdk_compatible(platform->api) ||
       !platform->api->read || !platform->api->module_base || !platform->api->game_state || !platform->api->session ||
       !platform->epoch || !platform->member || !platform->resource || !binding_address(platform->exe,platform->exe_size) || platform->exe_size<0x1b135c0)return 0;
    reader.api=platform->api;reader.slot=-1;
    platform->failure="SCOPE";
    if(platform->api->module_base("game.dll",&game_size)!=platform->game || game_size!=platform->game_size ||
       platform->api->module_base("helldivers2.exe",&exe_size)!=platform->exe || exe_size!=platform->exe_size ||
       platform->api->game_state(platform->mod)!=HF_STATE_MISSION)return 0;
    platform->api->session(platform->mod,&session_before);
    if(session_before.role>HF_SESSION_JOINER ||
       !get_ptr(&reader,platform->game+0x347cef0,&local) ||
       !get(&reader,local+0x162d8,&count,4) ||
       !get(&reader,local+0xb398,&self,8) || !get(&reader,local+0xb3a8,&host,8) ||
       !eif_own_session(session_before.role,count,self,host) ||
       !get_ptr(&reader,platform->exe+0x1b135b8,&registry))return 0;
    platform->failure="INVENTORY";
    if(!inventory_sample(&reader,&result.inventory))return 0;
    platform->failure="OWNER_INSTANCE";
    if(!bound_snapshot_capture(extra_platform_read,&reader,platform->epoch,registry,result.inventory.roots[2],result.inventory.avatar,&owner) ||
       owner.binding.row!=result.inventory.row_address || memcmp(owner.row,result.inventory.row,48) ||
       memcmp(owner.binding.identity,result.inventory.avatar_header,24))return 0;
    platform->failure="MEMBER_INSTANCE_PARENT";
    if(!extra_member_capture(extra_platform_read,&reader,platform->epoch,registry,result.inventory.roots[4],platform->member,platform->resource,&member))return 0;
    platform->failure="INTERACTION";
    if(!member_fields(&reader,platform->game,&result.inventory,platform->member,member.descriptor,&interaction) ||
       interaction.status!=USS_MEMBER_OBSERVED || interaction.kind!=2 ||
       memcmp(interaction.descriptor,member.descriptor,24) || memcmp(interaction.interaction_descriptor,member.descriptor,24) ||
       interaction.parent!=member.parent)return 0;
    platform->failure="ACTION_FIELDS";
    if(!primary_fields(&reader,platform->game,&result.inventory,&result.action))return 0;
    platform->failure="FINAL_CONTEXT";
    if(!inventory_sample(&reader,&after) || memcmp(&result.inventory,&after,sizeof(after)) ||
       !get_ptr(&reader,platform->exe+0x1b135b8,&registry_after) || registry_after!=registry ||
       !get_ptr(&reader,platform->game+0x347cef0,&local_after) || local_after!=local ||
       !get(&reader,local+0x162d8,&count_after,4) || count_after!=count ||
       !get(&reader,local+0xb398,&self_after,8) || self_after!=self ||
       !get(&reader,local+0xb3a8,&host_after,8) || host_after!=host ||
       !extra_member_capture(extra_platform_read,&reader,platform->epoch,registry,result.inventory.roots[4],platform->member,platform->resource,&member_after) ||
       memcmp(&member,&member_after,sizeof(member)) ||
       !primary_fields(&reader,platform->game,&after,&action_after) || memcmp(&result.action,&action_after,sizeof(action_after)) ||
       platform->api->game_state(platform->mod)!=HF_STATE_MISSION ||
       platform->api->module_base("game.dll",&game_size)!=platform->game || game_size!=platform->game_size ||
       platform->api->module_base("helldivers2.exe",&exe_size)!=platform->exe || exe_size!=platform->exe_size)return 0;
    platform->api->session(platform->mod,&session_after);
    if(memcmp(&session_before,&session_after,sizeof(session_before)))return 0;
    result.evidence.owner=owner;result.evidence.member=member.instance;memcpy(result.evidence.descriptor,member.descriptor,24);
    result.evidence.parent=member.parent;result.evidence.complete=1;
    if(result.inventory.active_selector>=1 && result.inventory.active_selector<=6){
        static const unsigned offsets[6]={0,4,8,16,16,12};
        expected_held=u32(result.inventory.row+offsets[result.inventory.active_selector-1]);
    }else if(result.inventory.active_selector==(platform->extra_selector?platform->extra_selector:EIF163_EXTRA_SELECTOR))expected_held=platform->member;
    result.interaction_admissible=interaction.interaction_admissible;
    result.interaction_zone=interaction.zone;result.interaction_gate=interaction.gate;result.interaction_tail=interaction.tail;
    result.evidence.settled=expected_held && expected_held!=UINT32_MAX && result.inventory.held==expected_held && u32(result.action.row)==result.inventory.avatar &&
        u32(result.action.row+4)==result.inventory.active_selector && !u32(result.action.row+16) &&
        !u32(result.action.row+24) && !u32(result.action.row+28) &&
        !((u32(result.action.flags+12)>>15)&1) && !result.action.global_guard && !result.action.state_byte;
    result.self_peer=self;result.read_calls=reader.calls;result.read_bytes=reader.bytes;result.valid=1;
    platform->failure=NULL;platform->last=result;*output=result;return 1;
}
static inline int extra_platform_bridge_capture(void* user,ExtraSlotEvidence* evidence)
{
    ExtraPlatformCapture result={0};
    if(!evidence || !extra_platform_capture((ExtraPlatformReader*)user,&result) ||
       !result.interaction_admissible || result.evidence.parent!=result.inventory.avatar)return 0;
    *evidence=result.evidence;return 1;
}
#endif
