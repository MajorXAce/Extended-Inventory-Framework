/* Private offline preparation. No expected-resource input and no native effect. */
#ifndef EIF_PICKUP_RAW_OBSERVATION_H
#define EIF_PICKUP_RAW_OBSERVATION_H
#include "actor_stock_record.h"
#include "weapon_policy.h"
#include "native_pickup_invocation_bridge.h"
typedef struct PickupRawObservation {
 BoundSnapshot owner;ExtraMemberObservation member;uint64_t resource;
 uint32_t native_kind,effective_kind,selected,held;UssUtilityFamily family;unsigned calls,bytes;
} PickupRawObservation;
/* Set by a provider that takes slot lists from mods: the positions that accept a weapon. NULL keeps the Silo/C4 rule. */
static uint32_t (*pickup_raw_slots)(uint64_t resource);
/* ASR owns each complete actor observation's source/final checks. The raw
 * member phase uses the same guarded weapon/instance readers. All three phases
 * share the supplied total read/byte allowance; no cap is raised or hidden. */
static inline int pickup_raw_observe(const AsrConfig* config,const NpiFrame* frame,PickupRawObservation* output,AsrAccounting* accounting)
{
 AsrConfig c;AsrCapture before={0},after={0};AsrAccounting a={0};Reader r={0};
 PickupRawObservation value={0};ExtraMemberObservation again={0};unsigned char descriptor[24];AvatarRecordLayout layout;
 HfSession session={0},session_after={0};size_t gs=0,es=0;
 uint32_t member,kind=0;unsigned calls=0,bytes=0;int ok=0;const char* why="RAW_ARGUMENT";
 if(accounting)memset(accounting,0,sizeof *accounting);
 if(!config||!frame||!output||frame->args[2]>UINT32_MAX||frame->args[3]!=config->actor||
    !valid_id((uint32_t)frame->args[2]))goto done;
 c=*config;c.requested=0;member=(uint32_t)frame->args[2];
 why="RAW_ACTOR_BEFORE";if(!asr_capture(&c,&before,&a)){calls=a.calls;bytes=a.bytes;goto done;}
 calls=a.calls;bytes=a.bytes;
 r.api=c.api;r.slot=-1;r.calls=2165-c.max_calls+calls;r.bytes=20000-c.max_bytes+bytes;
 c.api->session(c.mod,&session);why="RAW_MEMBER";
 if(!arl_begin(&layout,inventory_avatar_read,&r,c.game,c.game_size)||
    !weapon(&r,c.game+0x3326dc0,before.inventory.roots[4],member,descriptor,&kind)||
    !binding_u64(descriptor)||!extra_member_capture(extra_platform_read,&r,c.epoch,before.actor.instance.registry,
       before.inventory.roots[4],member,binding_u64(descriptor),&value.member)||
    memcmp(descriptor,value.member.descriptor,24)||value.member.kind!=kind)goto raw_done;
 value.native_kind=kind;
 if(kind==0&&member==before.inventory.slots[2])support_proof_pending(&r,descriptor);
 value.effective_kind=weapon_support_kind(&r,descriptor,kind);value.resource=binding_u64(descriptor);
 why="RAW_SUPPORT_FAMILY";
 if(value.resource==UINT64_C(0x9b75217d8312dd67)||(pickup_raw_slots?value.effective_kind!=2||!pickup_raw_slots(value.resource):
     uss_classify_support(descriptor,value.effective_kind)!=USS_UTILITY_SUPPORT))goto raw_done;
 value.family=uss_utility_family(descriptor);
 if(!pickup_raw_slots&&value.family!=USS_UTILITY_FAMILY_SILO&&value.family!=USS_UTILITY_FAMILY_C4)goto raw_done;
 calls=r.calls-(2165-c.max_calls);bytes=r.bytes-(20000-c.max_bytes);
 if(calls>=c.max_calls||bytes>=c.max_bytes){why="RAW_TOTAL_BUDGET";goto done;}
 c.max_calls-=calls;c.max_bytes-=bytes;why="RAW_ACTOR_AFTER";
 if(!asr_capture(&c,&after,&a)){calls+=a.calls;bytes+=a.bytes;goto done;}
 calls+=a.calls;bytes+=a.bytes;
 why="RAW_ACTOR_CHANGED";
 if(memcmp(&before.actor,&after.actor,sizeof before.actor)||memcmp(&before.inventory,&after.inventory,sizeof before.inventory)||
    memcmp(&before.action,&after.action,sizeof before.action)||before.self_peer!=after.self_peer)goto done;
 r.calls=2165-config->max_calls+calls;r.bytes=20000-config->max_bytes+bytes;
 why="RAW_MEMBER_FINAL";
 if(!extra_member_capture(extra_platform_read,&r,c.epoch,before.actor.instance.registry,before.inventory.roots[4],member,value.resource,&again)||
    memcmp(&again,&value.member,sizeof again)||!arl_final(&layout)){
  calls=r.calls-(2165-config->max_calls);bytes=r.bytes-(20000-config->max_bytes);goto done;}
 calls=r.calls-(2165-config->max_calls);bytes=r.bytes-(20000-config->max_bytes);
 c.api->session(c.mod,&session_after);why="RAW_METADATA_FINAL";
 if(!asr_session_equal(&session,&session_after)||*c.epoch_cell!=c.epoch||
    c.api->game_state(c.mod)!=HF_STATE_MISSION||c.api->module_base("game.dll",&gs)!=c.game||gs!=c.game_size||
    c.api->module_base("helldivers2.exe",&es)!=c.exe||es!=c.exe_size||uss_utility_family(descriptor)!=value.family||
    weapon_support_kind(&r,descriptor,kind)!=value.effective_kind)goto done;
 value.owner=before.actor;value.selected=before.inventory.active_selector;value.held=before.inventory.held;value.calls=calls;value.bytes=bytes;*output=value;ok=1;goto done;
raw_done:calls=r.calls-(2165-c.max_calls);bytes=r.bytes-(20000-c.max_bytes);
done:if(accounting){accounting->calls=calls;accounting->bytes=bytes;accounting->failure=ok?NULL:why;}return ok;
}
#endif
