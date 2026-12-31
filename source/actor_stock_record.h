/* Offline stage-specific reader. Facts only, never departure/effect authority. */
#ifndef EIF_ACTOR_STOCK_RECORD_H
#define EIF_ACTOR_STOCK_RECORD_H
#include "extra_platform_reader.h"
#include "eif_session.h"
enum { ASR_NOT_REQUESTED=0,ASR_ABSENT=1,ASR_PRESENT=2 };
typedef struct AsrConfig {
 const HfApi* api;HfMod* mod;uintptr_t game,exe;size_t game_size,exe_size;
 const uint64_t* epoch_cell;uint64_t epoch;uint32_t actor,requested;
 uintptr_t inventory_manager,record;unsigned max_calls,max_bytes;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 uint64_t reattach_peer;uint32_t reattach_key;
#endif
} AsrConfig;
enum { ASR_HELD_EMPTY=0,ASR_HELD_UNQUALIFIED=1 };
/* Only actor/row/stock IDs/raw held facts. No implied descriptor validation. */
typedef struct AsrInventoryFacts {
 uintptr_t roots[5],row_address;unsigned char avatar_header[24],row[48];
 uint32_t local_unit,avatar,slots[4],active_selector,held;unsigned held_metadata;
} AsrInventoryFacts;
typedef struct AsrCapture {
 BoundSnapshot actor;AsrInventoryFacts inventory;UssPrimaryFields action;
 ExtraMemberObservation target;unsigned target_state;uint32_t requested;
 uint64_t self_peer;unsigned read_calls,read_bytes;
} AsrCapture;
typedef struct AsrAccounting {unsigned calls,bytes;const char* failure;
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
 unsigned read_refusals;
#endif
} AsrAccounting;
static int asr_target(Reader* r,const AsrConfig* c,uint64_t registry,const Inventory* inv,AsrCapture* out)
{
 static const unsigned offsets[6]={0,4,8,16,16,12};
 unsigned char descriptor[24];uint32_t entity,kind;
 out->requested=c->requested;
 if(!c->requested){out->target_state=ASR_NOT_REQUESTED;return 1;}
 entity=u32(inv->row+offsets[c->requested-1]);
 if(!valid_id(entity)){out->target_state=ASR_ABSENT;return 1;}
 if(!weapon(r,c->game+0x3326dc0,inv->roots[4],entity,descriptor,&kind)||
    !extra_member_capture(extra_platform_read,r,c->epoch,registry,inv->roots[4],entity,binding_u64(descriptor),&out->target)||
    memcmp(descriptor,out->target.descriptor,24)||out->target.parent!=inv->avatar)return 0;
 out->target_state=ASR_PRESENT;return 1;
}
/* Same documented semantic fields as deputy146: role/version and bounded NUL host text. */
static int asr_session_equal(const HfSession* a,const HfSession* b)
{
 unsigned i;if(a->role!=b->role||a->version!=b->version)return 0;
 for(i=0;i<sizeof(a->host);++i){if(a->host[i]!=b->host[i])return 0;if(!a->host[i])return 1;}
 return 0; /* Unterminated text is unknown, not equal padding. */
}
/* Private stage-specific sampler: graph's qualified root/local-avatar/held-row
 * operands, composed with actual actor binding/instance readers. The temporary
 * Inventory is an internal adapter for primary_fields/asr_target ONLY; it is
 * never published as a fully validated inventory and has no weapon identities. */
static int asr_inventory(Reader* r,const AsrConfig* c,uint64_t registry,Inventory* out,const AvatarRecordLayout* layout)
{
 uintptr_t globals[5],held_rows;unsigned i;uint32_t owner_index,held_index;BoundSnapshot actor={0};
 Inventory value={0};uint64_t avatar_at,avatar_array;
 if(!resolve(r,c->game,c->game_size,globals))return 0;
 for(i=0;i<5;++i)if(!get_ptr(r,globals[i],&value.roots[i]))return 0;
 if(value.roots[2]!=c->inventory_manager||!get(r,value.roots[1]+0x3a8,&value.local_unit,4)||!valid_id(value.local_unit)||
#ifdef EIF_JOINED_DEPARTURE_REATTACH
    (c->reattach_peer&&(value.local_unit!=c->reattach_key||
       !joined_real_slot(r,c->game,value.roots[1],value.local_unit,c->reattach_peer))&&
       (r->failure="REJOIN_ROSTER",1))||
#endif
    !lookup(r,value.roots[0]+0xf21a88,value.local_unit,&owner_index)||owner_index>1048576||
    !arl_record(layout,value.roots[0],owner_index,&avatar_at,&avatar_array)||
    !get(r,(uintptr_t)avatar_at,value.avatar_header,24))return 0;
 value.owner_records=(uintptr_t)avatar_array;value.avatar=u32(value.avatar_header+8);
 if(value.avatar!=c->actor||!bound_snapshot_capture(extra_platform_read,r,c->epoch,registry,c->inventory_manager,value.avatar,&actor)||
    memcmp(actor.binding.identity,value.avatar_header,24))return 0;
 value.row_address=(uintptr_t)actor.binding.row;memcpy(value.row,actor.row,48);
 for(i=0;i<4;++i)value.slots[i]=u32(value.row+i*4);
 value.active_selector=u32(value.row+28);
 if(!lookup(r,value.roots[3]+0x30,value.avatar,&held_index)||held_index>=16384||
    !get_ptr(r,value.roots[3]+0x60,&held_rows)||!get(r,held_rows+(uintptr_t)held_index*0x1d0,&value.held,4))return 0;
 *out=value;return 1;
}
static AsrInventoryFacts asr_inventory_facts(const Inventory* inv)
{
 AsrInventoryFacts v={0};memcpy(v.roots,inv->roots,sizeof(v.roots));v.row_address=inv->row_address;
 memcpy(v.avatar_header,inv->avatar_header,24);memcpy(v.row,inv->row,48);memcpy(v.slots,inv->slots,sizeof(v.slots));
 v.local_unit=inv->local_unit;v.avatar=inv->avatar;v.active_selector=inv->active_selector;v.held=inv->held;
 v.held_metadata=valid_id(inv->held)?ASR_HELD_UNQUALIFIED:ASR_HELD_EMPTY;return v;
}
static int asr_capture(const AsrConfig* c,AsrCapture* output,AsrAccounting* accounting)
{
 AsrCapture v={0},target_after={0};Reader r={0};Inventory inv={0},after={0};BoundSnapshot actor_after={0};UssPrimaryFields action_after={0};
 HfSession session_before={0},session_after={0};uintptr_t registry=0,registry_after=0,local=0,local_after=0;
 uint64_t self=0,host=0,self_after=0,host_after=0;uint32_t count=0,count_after=0;size_t gs=0,es=0;
 AvatarRecordLayout layout;
 unsigned call_seed=0,byte_seed=0;int ok=0;const char* build;
 if(accounting)memset(accounting,0,sizeof(*accounting));
 if(!c||!output||!c->api||!c->mod||!uss_sdk_compatible(c->api)||!c->api->read||!c->api->module_base||!c->api->session||!c->api->game_state||!c->api->build_id||
    !c->epoch_cell||!c->epoch||*c->epoch_cell!=c->epoch||!valid_id(c->actor)||c->requested>6||!c->inventory_manager||!c->record||
    !c->max_calls||c->max_calls>2165||!c->max_bytes||c->max_bytes>20000||
    !address_ok(c->game,c->game_size)||c->game_size<0x347cef8||!address_ok(c->exe,c->exe_size)||c->exe_size<0x1b135c0)return 0;
 r.api=c->api;r.slot=-1;call_seed=2165-c->max_calls;byte_seed=20000-c->max_bytes;r.calls=call_seed;r.bytes=byte_seed;
 r.failure="CONTEXT";build=c->api->build_id();
 if(!build||strcmp(build,"25480438")||c->api->module_base("game.dll",&gs)!=c->game||gs!=c->game_size||
    c->api->module_base("helldivers2.exe",&es)!=c->exe||es!=c->exe_size||c->api->game_state(c->mod)!=HF_STATE_MISSION)goto done;
 c->api->session(c->mod,&session_before);
 if(session_before.role>HF_SESSION_JOINER)goto done;
 r.failure=NULL;
 if(!arl_begin(&layout,inventory_avatar_read,&r,c->game,c->game_size))goto done;
 if(!get_ptr(&r,c->game+0x347cef0,&local)||!get(&r,local+0x162d8,&count,4)||
    !get(&r,local+0xb398,&self,8)||!get(&r,local+0xb3a8,&host,8)||
#ifdef EIF_JOINED_DEPARTURE_REATTACH
    (c->reattach_peer&&self&&c->reattach_peer!=self&&(r.failure="REJOIN_SELF",1))||
#endif
    !eif_own_session(session_before.role,count,self,host)||
    !get_ptr(&r,c->exe+0x1b135b8,&registry)||!asr_inventory(&r,c,registry,&inv,&layout)||
    inv.avatar!=c->actor||inv.roots[2]!=c->inventory_manager||
    !bound_snapshot_capture(extra_platform_read,&r,c->epoch,registry,c->inventory_manager,c->actor,&v.actor)||
    v.actor.binding.row!=inv.row_address||memcmp(v.actor.row,inv.row,48)||memcmp(v.actor.binding.identity,inv.avatar_header,24)||
    !primary_fields(&r,c->game,&inv,&v.action)||v.action.action.record!=c->record||u32(v.action.row)!=c->actor||
    !asr_target(&r,c,registry,&inv,&v))goto done;
 if(!asr_inventory(&r,c,registry,&after,&layout)||memcmp(&inv,&after,sizeof(after))||
    !get_ptr(&r,c->exe+0x1b135b8,&registry_after)||registry_after!=registry||
    !bound_snapshot_capture(extra_platform_read,&r,c->epoch,registry,c->inventory_manager,c->actor,&actor_after)||
    !entity_instance_equal(&v.actor.instance,&actor_after.instance)||!snapshot_binding_equal(&v.actor.binding,&actor_after.binding)||memcmp(v.actor.row,actor_after.row,48)||
    !primary_fields(&r,c->game,&after,&action_after)||memcmp(&v.action,&action_after,sizeof(action_after))||
    !asr_target(&r,c,registry,&after,&target_after)||target_after.target_state!=v.target_state||memcmp(&target_after.target,&v.target,sizeof(v.target))||
    !get_ptr(&r,c->game+0x347cef0,&local_after)||local_after!=local||!get(&r,local+0x162d8,&count_after,4)||count_after!=count||
#ifdef EIF_JOINED_DEPARTURE_REATTACH
    !get(&r,local+0xb398,&self_after,8)||
    (c->reattach_peer&&self_after&&c->reattach_peer!=self_after&&(r.failure="REJOIN_SELF",1))||
    self_after!=self||!get(&r,local+0xb3a8,&host_after,8)||host_after!=host)goto done;
#else
    !get(&r,local+0xb398,&self_after,8)||self_after!=self||!get(&r,local+0xb3a8,&host_after,8)||host_after!=host)goto done;
#endif
 if(!arl_final(&layout))goto done;
 c->api->session(c->mod,&session_after);
 build=c->api->build_id();
 if(!asr_session_equal(&session_before,&session_after)||*c->epoch_cell!=c->epoch||!build||strcmp(build,"25480438")||
    c->api->game_state(c->mod)!=HF_STATE_MISSION||c->api->module_base("game.dll",&gs)!=c->game||gs!=c->game_size||
    c->api->module_base("helldivers2.exe",&es)!=c->exe||es!=c->exe_size)goto done;
 v.inventory=asr_inventory_facts(&inv);v.self_peer=self;v.read_calls=r.calls-call_seed;v.read_bytes=r.bytes-byte_seed;*output=v;ok=1;
done:
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
 if(accounting)accounting->read_refusals=r.read_refusals;
#endif
 if(accounting){accounting->calls=r.calls-call_seed;accounting->bytes=r.bytes-byte_seed;accounting->failure=ok?NULL:(r.failure?r.failure:"INCOHERENT");}
 return ok;
}
#endif
