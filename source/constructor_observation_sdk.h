/* Read-only SDK scope and explicit arming. No hook installation/native invocation. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_SDK_H
#define USS_CONSTRUCTOR_OBSERVATION_SDK_H
#include "constructor_observation_context.h"
#include "constructor_observation_bridge.h"
#include "sdk_compat.h"
#include "eif_session.h"
#include "avatar_record_layout.h"
typedef struct ConstructorSdkScope {
    const HfApi* api;HfMod* mod;uint64_t game,exe,game_size,exe_size;
    const uint64_t* epoch;uint32_t thread;void* thread_user;uint32_t (*thread_id)(void*);
    HfSession armed_session;
} ConstructorSdkScope;
typedef struct ConstructorSdkObservation {
    ConstructorSdkScope scope;ConstructorNativeIo native;ConstructorReadIo io;ConstructorRecording record;
} ConstructorSdkObservation;
static inline int constructor_sdk_read(void* user,uint64_t at,void* out,unsigned size)
{ConstructorSdkScope* s=user;return s && uss_sdk_compatible(s->api) && s->api->read && s->api->read((uintptr_t)at,out,size)==0;}
static int constructor_avatar_read(void* user,uint64_t at,void* out,unsigned size)
{return constructor_read((ConstructorReadBudget*)user,at,out,size);}
/* An intermediate scope is not proof by itself. The owning snapshot (or arm
 * acquisition) finalizes budget.avatar once, after all current scope checks. */
static inline int constructor_local_actor(ConstructorReadBudget* b,uint64_t game,uint64_t game_size,uint32_t* actor)
{
    AvatarRecordLayout* layout=&b->avatar;uint64_t player=0,owner=0,record=0;
    uint32_t local=0,index=UINT32_MAX,cap,empty,mult,value;unsigned i;
    unsigned char table[20],bucket[8],descriptor[24];
    if(!actor || (!layout->valid && !arl_begin(layout,constructor_avatar_read,b,game,game_size)) ||
       layout->game!=game || layout->size!=game_size || layout->user!=b ||
       !constructor_read(b,game+0x3326468,&player,8) || !binding_address(player,0x3ac) ||
       !constructor_read(b,player+0x3a8,&local,4) || !constructor_read(b,game+0x3326b90,&owner,8) ||
       !binding_address(owner,0xf21a88+20) || !constructor_read(b,owner+0xf21a88,table,20))return 0;
    cap=binding_u32(table+8);empty=binding_u32(table+12);mult=binding_u32(table+16);
    if(!cap || cap>1048576 || (cap&(cap-1)) || local==empty || !binding_address(binding_u64(table),(uint64_t)cap*8))return 0;
    for(i=0;i<cap && i<128;++i){uint32_t slot=(local*mult+i)&(cap-1);
        if(!constructor_read(b,binding_u64(table)+(uint64_t)slot*8,bucket,8))return 0;
        if(binding_u32(bucket)==local){index=binding_u32(bucket+4);break;}if(binding_u32(bucket)==empty)return 0;}
    if(index>=1048576 || !arl_record(layout,owner,index,&record,NULL) ||
       !constructor_read(b,record,descriptor,24) || !(value=binding_u32(descriptor+8)) || value==UINT32_MAX)return 0;
    *actor=value;return 1;
}
/* Recheck existing metadata predicates after the owning final source reads.
 * Source finalization adds callbacks after scope sampling; repeat the existing
 * metadata/lifetime predicates after those callbacks before publishing. Nested
 * scope readers deliberately do not call this owner boundary. */
static inline int constructor_sdk_metadata_final(void* user,uint64_t epoch,uint32_t thread)
{
 ConstructorSdkScope* s=user;HfSession session={0};size_t gs=0,es=0;
 if(!s||!uss_sdk_compatible(s->api)||!s->mod||
    !s->epoch||*s->epoch!=epoch||!epoch||s->thread!=thread||!s->thread_id||s->thread_id(s->thread_user)!=thread||
    !s->api->game_state||!s->api->module_base||!s->api->session||s->api->game_state(s->mod)!=HF_STATE_MISSION||
    s->api->module_base("game.dll",&gs)!=s->game||gs!=s->game_size||
    s->api->module_base("helldivers2.exe",&es)!=s->exe||es!=s->exe_size)return 0;
 s->api->session(s->mod,&session);
 return !memcmp(&session,&s->armed_session,sizeof session)&&*s->epoch==epoch&&s->thread_id(s->thread_user)==thread;
}
static inline int constructor_sdk_scope(void* user,ConstructorReadBudget* b,ConstructorScope* out)
{
    ConstructorSdkScope* s=user;ConstructorScope value={0};HfSession session={0},after={0};size_t gs=0,es=0;
    uint64_t peers=0,self=0,host=0;uint32_t count=0;
    if(!s || !out || !b || (b->scope_final&&(b->scope_final!=constructor_sdk_metadata_final||b->scope_user!=s)) || !uss_sdk_compatible(s->api) || !s->mod || !s->epoch || !*s->epoch ||
       !s->thread_id || !s->thread || s->thread_id(s->thread_user)!=s->thread || !s->api->module_base || !s->api->game_state || !s->api->session ||
       s->api->game_state(s->mod)!=HF_STATE_MISSION || s->api->module_base("game.dll",&gs)!=s->game || gs!=s->game_size ||
       s->api->module_base("helldivers2.exe",&es)!=s->exe || es!=s->exe_size ||
       s->game_size<0x347cef8u || s->exe_size<0x1b135c0u || !binding_address(s->game,0x347cef8) || !binding_address(s->exe,0x1b135c0))return 0;
    value.epoch=*s->epoch;s->api->session(s->mod,&session);
    if(session.role>HF_SESSION_JOINER || memcmp(&session,&s->armed_session,sizeof(session)) ||
       !constructor_read(b,s->game+0x347cef0,&peers,8) || !binding_address(peers,0x162dc) ||
       !constructor_read(b,peers+0x162d8,&count,4) ||
       !constructor_read(b,peers+0xb398,&self,8) || !constructor_read(b,peers+0xb3a8,&host,8) ||
       !eif_own_session(session.role,count,self,host) ||
       !constructor_local_actor(b,s->game,s->game_size,&value.actor))return 0;
    s->api->session(s->mod,&after);
    if(memcmp(&session,&after,sizeof(session)) || *s->epoch!=value.epoch || s->thread_id(s->thread_user)!=s->thread ||
       s->api->game_state(s->mod)!=HF_STATE_MISSION || s->api->module_base("game.dll",&gs)!=s->game || gs!=s->game_size ||
       s->api->module_base("helldivers2.exe",&es)!=s->exe || es!=s->exe_size)return 0;
    value.game=s->game;value.exe=s->exe;value.thread=s->thread;value.mission=value.solo=1;
    b->scope_user=s;b->scope_final=constructor_sdk_metadata_final;*out=value;return 1;
}
static inline int constructor_sdk_observation_final(ConstructorSdkScope* s,ConstructorReadBudget* b,uint64_t epoch,uint32_t thread)
{return s&&b&&b->scope_user==s&&b->scope_final==constructor_sdk_metadata_final&&constructor_budget_final(b,epoch,thread);}
static inline int constructor_sdk_arm(ConstructorSdkObservation* s,uint32_t member,uint64_t resource,uint32_t selector,uint64_t now)
{
    ConstructorReadBudget budget={0};ConstructorScope scope={0};ConstructorSnapshot check={0};uint64_t roots[4]={0};unsigned i;
    static const uint32_t offsets[3]={0x3326738,0x3326dc0,0x346d560};
    if(!s || s->record.armed || s->record.busy || s->record.ready || s->record.arms>=CTOR_MAX_ARMS || !member || member==UINT32_MAX || !resource ||
       (selector!=3 && selector!=EIF163_EXTRA_SELECTOR) || !uss_sdk_compatible(s->scope.api) || !s->scope.api->session || !s->scope.mod)return 0;
    memset(&s->scope.armed_session,0,sizeof(s->scope.armed_session));s->scope.api->session(s->scope.mod,&s->scope.armed_session);
    s->native=(ConstructorNativeIo){0};s->native.memory_user=&s->scope;s->native.read=constructor_sdk_read;
    s->native.plan.scope_user=&s->scope;s->native.plan.scope=constructor_sdk_scope;s->native.plan.exe=s->scope.exe;s->native.plan.resource=resource;
    s->io=(ConstructorReadIo){&s->native,s->scope.game,constructor_native_read,constructor_native_context};budget.io=&s->io;
    if(!constructor_sdk_scope(&s->scope,&budget,&scope))return 0;
    for(i=0;i<3;++i)if(!constructor_read(&budget,s->scope.game+offsets[i],&roots[i],8))return 0;
    if(!constructor_read(&budget,s->scope.exe+0x1b135b8,&roots[3],8) ||
       !bound_snapshot_capture(constructor_budget_read,&budget,scope.epoch,roots[3],roots[0],scope.actor,&s->native.plan.owner) ||
       !extra_member_capture(constructor_budget_read,&budget,scope.epoch,roots[3],roots[1],member,resource,&s->native.plan.member))return 0;
    s->native.plan.expected=(ConstructorIdentity){scope.epoch,roots[2],scope.actor,member,selector,scope.thread};
    if(!constructor_sdk_observation_final(&s->scope,&budget,scope.epoch,scope.thread))return 0;
    if(!constructor_memory_snapshot(&s->io,&s->native.plan.expected,&check,&budget))return 0;
    return constructor_record_arm(&s->record,&s->native.plan.expected,now,15000);
}
/* Called by a future platform observer; never invokes or suppresses the native original. */
static inline uint64_t constructor_sdk_observe_record(ConstructorSdkObservation* s,unsigned stage,const ConstructorCall* call,uint64_t token,uint64_t now)
{
    ConstructorIdentity current;ConstructorReadBudget budget={0};uint64_t accepted;
    if(!s || !call || stage>1)return 0;
    current=s->record.expected;
    if(stage==0){
        if(!s->scope.thread_id || s->scope.thread_id(s->scope.thread_user)!=current.thread)return 0;
        if(s->record.busy){if(s->record.nested<UINT32_MAX)++s->record.nested;return 0;}
        if(!s->record.armed)return 0;
        if(call->controller!=current.controller || (uint32_t)call->actor!=current.actor || (uint32_t)call->weapon!=current.weapon)return 0;
        accepted=constructor_record_begin(&s->record,&current,now,NULL);if(!accepted)return 0;
        s->record.caller=call->caller;s->record.entered_at=now;s->record.returned_at=0;
        (void)constructor_memory_snapshot(&s->io,&current,&s->record.before,&budget);
        return accepted;
    }
    if(!token || !s->record.busy || token!=s->record.token)return 0;
    (void)constructor_memory_snapshot(&s->io,&current,&s->record.after,&budget);
    if(!s->scope.epoch || *s->scope.epoch!=current.epoch)current.epoch=s->scope.epoch?*s->scope.epoch:0;
    if(!s->scope.thread_id || s->scope.thread_id(s->scope.thread_user)!=current.thread)current.thread=0;
    s->record.returned_at=now;
    (void)constructor_record_finish(&s->record,token,&current,&s->record.after);return 0;
}
#endif
