/* Private Host1 publication correction and paired trace. */
#include "host1_publication.h"
typedef struct H1RpcArg {uint32_t kind,size;const void* value;} H1RpcArg;
typedef void (*H1Give)(uint64_t,uint32_t,uint32_t,uint32_t);
typedef void (*H1Send)(uint32_t,uint64_t,const H1RpcArg*,uint32_t);
typedef void (*H1Apply)(uint64_t,uint32_t,uint32_t,const H1RpcArg*,uint32_t);
static H1Give h1_give_original;
static H1Send h1_send_original;
static H1Apply h1_apply_original;
static uintptr_t h1_game;
static volatile LONG h1_ready,h1_rx_sequence,h1_join_ready;

static uint32_t h1_compact(uint32_t entity);
typedef void (*H2WieldSend)(int64_t,uint32_t,uint32_t,uint32_t);
/* The host's own selection message names a selector, not an item, so for an extra the draw is followed by one
 * that names it. extra = the last such message was for an extra, so the return to the support weapon gets one too. */
typedef struct H2Draw {
 uint32_t actor,avatar_net,mode,remaining,extra;
 uint64_t epoch;
} H2Draw;
static __declspec(thread) H2Draw h2_draw;
static H2WieldSend h2_wield_send;
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
static uint32_t ac_listed_item(uint32_t actor, uint32_t selector);
static void h1_join_items(uint64_t peer, uint32_t avatar);
#endif

static void h2_note_mode(uint32_t avatar,uint32_t mode)
{
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 const uint32_t actor=cand_api->entity_of_network(cand_mod,avatar);
 if(!valid_id(actor))return;
 const int listed=ac_listed_item(actor,mode)!=0;
 if(h2_draw.actor!=actor||h2_draw.epoch!=cand_session.epoch_cell){
  if(!listed)return; /* another character's message leaves ours alone */
  h2_draw=(H2Draw){0};
 }
 h2_draw.remaining=0;
 if(!listed&&!(h2_draw.extra&&mode==3u))return;
 h2_draw.actor=actor;h2_draw.avatar_net=avatar;h2_draw.mode=mode;h2_draw.remaining=4;
 h2_draw.epoch=cand_session.epoch_cell;
#else
 (void)avatar;(void)mode;
#endif
}

static int h1_stock(uint32_t actor,uint32_t* support,uint32_t* held);
static uint32_t h1_compact(uint32_t entity);
static void h2_tick(void)
{
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 H2Draw* draw=&h2_draw;HfSession session={0};uint32_t support=0,held=0,expected,compact;
 if(!draw->remaining)return;
 cand_api->session(cand_mod,&session);
 if(cand.stopped||draw->epoch!=cand_session.epoch_cell||cand_api->game_state(cand_mod)!=HF_STATE_MISSION||
    session.role>HF_SESSION_JOINER){
  *draw=(H2Draw){0};return;
 }
 if(h1_stock(draw->actor,&support,&held)){
  expected=draw->mode==3u?support:ac_listed_item(draw->actor,draw->mode);
  if(valid_id(expected)&&held==expected&&(compact=h1_compact(expected))<0x7fffu&&
     h1_compact(draw->actor)==draw->avatar_net&&cand_api->entity_of_network(cand_mod,compact)==expected){
   draw->remaining=0;
   draw->extra=draw->mode!=3u; /* original native owner draw already ran; do not replay it */
   cand_log("HOST2 EXACT mode=%u avatar-net=%u member-net=%u lane=0",draw->mode,draw->avatar_net,compact);
   h2_wield_send(-2,draw->actor,0,expected);
   return;
  }
 }
 if(!--draw->remaining)
  cand_log("HOST2 EXACT refused mode=%u avatar-net=%u reason=held-or-owner-unconfirmed",draw->mode,draw->avatar_net);
#endif
}

static int h1_fields(uint32_t key,const H1RpcArg* args,uint32_t count,uint32_t ids[3])
{
 H1RpcArg a[3];unsigned i;
 if(key!=0xd5b79752u&&key!=0x2671dec5u&&key!=0xa4617570u&&key!=0xfe5bf7a3u)return 0;
 const int two=key==0xa4617570u||key==0xfe5bf7a3u;
 if(count!=(two?2u:3u)||!args||cand_api->read((uintptr_t)args,a,count*sizeof *a))return 0;
 for(i=0;i<count;++i)if(a[i].kind!=1||a[i].size!=4||!a[i].value||cand_api->read((uintptr_t)a[i].value,&ids[i],4))return 0;
 return ids[0]<0x7fffu&&(two||ids[key==0x2671dec5u?2:1]<=0x7fffu);
}
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
/* The selector this PC has for a character, 0 if unreadable. */
static uint32_t h1_selected(uint32_t actor)
{
 Reader r={0};uintptr_t inv,rows;uint32_t i,selector;
 r.api=cand_api;r.slot=-1;
 return valid_id(actor)&&get_ptr(&r,h1_game+0x3326738,&inv)&&lookup(&r,inv+40,actor,&i)&&i<=4096&&
  get_ptr(&r,inv+80,&rows)&&get(&r,rows+(uintptr_t)i*48+28,&selector,4)?selector:0;
}
#endif
static int h1_stock(uint32_t actor,uint32_t* support,uint32_t* held)
{
 Reader r={0};uintptr_t inv,wield,rows;uint32_t i,j;
 r.api=cand_api;r.slot=-1;
 return valid_id(actor)&&get_ptr(&r,h1_game+0x3326738,&inv)&&get_ptr(&r,h1_game+0x3326420,&wield)&&
  lookup(&r,inv+40,actor,&i)&&i<=4096&&get_ptr(&r,inv+80,&rows)&&get(&r,rows+(uintptr_t)i*48+8,support,4)&&
  lookup(&r,wield+0x30,actor,&j)&&j<16384&&get_ptr(&r,wield+0x60,&rows)&&get(&r,rows+(uintptr_t)j*0x1d0,held,4);
}
static uint32_t h1_compact(uint32_t entity)
{
 typedef const uint32_t* (*Record)(uint32_t);
 uint32_t compact=0x7fffu;
 const uint32_t* value=((Record)(h1_game+0xfd9a40))(entity);
 if(!value||cand_api->read((uintptr_t)value,&compact,4)||compact>=0x7fffu)return 0x7fffu;
 return compact;
}
static void h1_send(uint32_t key,uint64_t to,const H1RpcArg* args,uint32_t count)
{
 uint32_t ids[3]={0x7fff,0x7fff,0x7fff};
 const int parsed=InterlockedCompareExchange(&h1_ready,0,0)&&h1_fields(key,args,count,ids);
 if(parsed&&key==0xfe5bf7a3u&&ids[1]>=9u)                     /* the game's own drop of an extra slot */
  cand_log("EIF23 TX drop actor=%u selector=%u by=game",ids[0],ids[1]);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 /* The game is telling one joining player which slot a character has selected (9B02C0, returning to 9B03B8). Its
  * stock slots went just before. Ours go here, so the item is on the body when the switch arrives. */
 if(parsed&&key==0xa4617570u&&to&&to!=UINT64_MAX&&to!=UINT64_MAX-1&&
    InterlockedCompareExchange(&h1_join_ready,0,0)&&!cand.stopped&&(uintptr_t)_ReturnAddress()==h1_game+0x9b03b8)
  h1_join_items(to,ids[0]);
#endif
 h1_send_original(key,to,args,count);
 if(h2_wield_send&&parsed&&key==0xa4617570u)h2_note_mode(ids[0],ids[1]);
}

/* The committed Manual Drop funnel already allowed the native selection.
 * Publish the live lane rather than asking the departed claim to stay bound. */
void h14_publish_survivor(uint32_t actor,uint32_t departed)
{
 HfSession before={0},after={0};
 uint32_t stock,held,stock_after,held_after,actor_net,held_net;
 if(!h2_wield_send||cand.stopped||cand_api->game_state(cand_mod)!=HF_STATE_MISSION)return;
 cand_api->session(cand_mod,&before);
 if(before.role!=HF_SESSION_HOST&&before.role!=HF_SESSION_JOINER)return;
 if(h2_draw.actor==actor)h2_draw.remaining=h2_draw.extra=0; /* this message is the return */
 if(!h1_stock(actor,&stock,&held)||!valid_id(held)||held==departed)return;
 actor_net=h1_compact(actor);
 held_net=h1_compact(held);
 if(actor_net>=0x7fffu||held_net>=0x7fffu||actor_net==held_net||
    cand_api->entity_of_network(cand_mod,actor_net)!=actor||
    cand_api->entity_of_network(cand_mod,held_net)!=held||
    !h1_stock(actor,&stock_after,&held_after)||stock_after!=stock||held_after!=held)return;
 cand_api->session(cand_mod,&after);
 if(memcmp(&before,&after,sizeof before)||cand_api->game_state(cand_mod)!=HF_STATE_MISSION)return;
 cand_log("HOST14 SURVIVOR avatar-net=%u member-net=%u departed=%x stock=%x",
  actor_net,held_net,departed,stock);
 h2_wield_send(-2,actor,0,held);
}

/* Private comparison only. Sample the exact resolved member around the
 * existing dispatcher; never perform an attachment or replay an apply. */
#include "host1_visual_compare.h"
static uintptr_t h3_exe;

static int h3_read(void* user,uint64_t at,void* out,unsigned size)
{
 Reader* reader=user;
 return reader->calls<400&&get(reader,(uintptr_t)at,out,size);
}
static int h3_resource(Reader* r,uintptr_t manager,uint32_t member,uint64_t* resource)
{
 uintptr_t units,descriptor;uint32_t count,index;unsigned char value[24];
 return valid_id(member)&&get(r,manager+12,&count,4)&&count&&count<=16384&&
  lookup(r,manager+32,member,&index)&&index<count&&get_ptr(r,manager+56,&units)&&
  get_ptr(r,units+(uintptr_t)index*8,&descriptor)&&get(r,descriptor,value,sizeof value)&&
  u32(value+8)==member&&(*resource=binding_u64(value))!=0;
}
static int h3_holder(Reader* r,uintptr_t manager,uint32_t member,uint32_t value[2])
{
 uintptr_t items,rows,component,again;uint32_t index,check,key,copy[2];
 return lookup(r,manager+0x18,member,&index)&&index<16384&&get_ptr(r,manager+0x30,&items)&&
  get_ptr(r,manager+0x38,&rows)&&get_ptr(r,items+(uintptr_t)index*8,&component)&&
  get(r,component+8,&key,4)&&key==member&&get(r,rows+(uintptr_t)index*0xac,value,8)&&
  lookup(r,manager+0x18,member,&check)&&check==index&&
  get_ptr(r,manager+0x30,&again)&&again==items&&get_ptr(r,manager+0x38,&again)&&again==rows&&
  get_ptr(r,items+(uintptr_t)index*8,&again)&&again==component&&
  get(r,component+8,&key,4)&&key==member&&get(r,rows+(uintptr_t)index*0xac,copy,8)&&
  copy[0]==value[0]&&copy[1]==value[1];
}
static int h3_sample_any(uint64_t session,uint32_t avatar_net,uint32_t actor,
 uint32_t member_net,uint32_t member,H3Sample* sample)
{
 Reader r={0};ExtraMemberObservation m;EntityInstance actor_after,member_after;
 uintptr_t manager,holder,registry,again;uint32_t words[2];H3Sample result={0};
 r.api=cand_api;r.slot=-1;
 if(!h3_exe||!valid_id(actor)||!valid_id(member)||!get_ptr(&r,h3_exe+0x1b135b8,&registry)||
    !get_ptr(&r,h1_game+0x3326dc0,&manager)||!h3_resource(&r,manager,member,&result.resource)||
    !entity_instance_capture(h3_read,&r,session,registry,actor,&result.actor)||
    !entity_instance_capture(h3_read,&r,session,registry,member,&result.member))return 0;
 if(extra_member_capture(h3_read,&r,session,registry,manager,member,result.resource,&m)&&
    entity_instance_equal(&result.member,&m.instance)){result.owner_read=1;result.owner=m.parent;}
 if(get_ptr(&r,h1_game+0x3326698,&holder)&&h3_holder(&r,holder,member,words)&&
    get_ptr(&r,h1_game+0x3326698,&again)&&again==holder){
  result.holder_read=1;result.holder=words[0];result.node=words[1];
 }
 if(!get_ptr(&r,h3_exe+0x1b135b8,&again)||again!=registry||
    !get_ptr(&r,h1_game+0x3326dc0,&again)||again!=manager||
    !entity_instance_capture(h3_read,&r,session,registry,actor,&actor_after)||
    !entity_instance_capture(h3_read,&r,session,registry,member,&member_after)||
    !entity_instance_equal(&result.actor,&actor_after)||!entity_instance_equal(&result.member,&member_after)||
    cand_api->entity_of_network(cand_mod,avatar_net)!=actor||
    cand_api->entity_of_network(cand_mod,member_net)!=member)return 0;
 *sample=result;return 1;
}
static void h3_startup(const StartupReader* reader)
{
 static const uint8_t owner[]={0x48,0x8b,0x3d,0x01,0x3d,0x26,0x03,0x4c,0x89,0x74,0x24,0x38,0x44,0x8b,0x4f,0x28};
 static const uint8_t store[]={0x41,0x89,0x1c,0x24,0x41,0x89,0x44,0x24,0x04};
 static const StartupPin owner_pin={0xc30b8,sizeof owner,owner,1},holder_pin={0x812f8f,sizeof store,store,1};
 size_t size=0;uintptr_t exe=cand_api->module_base("helldivers2.exe",&size);
 if(exe&&size>=0x1b135c0&&startup_pin_matches(reader,&owner_pin)&&startup_pin_matches(reader,&holder_pin))h3_exe=exe;
 cand_log("HOST3 visual comparison %s",h3_exe?"ready":"dormant");
}

#ifdef EIF_HOST1_ACQUISITION_CHANNEL
#include "host1_acquisition_native.inc"
#ifdef EIF_JOIN_HELD
#include "join_held.inc"
#endif
#endif

#ifdef EIF_HOST1_ACQUISITION_CHANNEL
/* The game's messages from another player, as they arrive: what was delivered and in what order is the evidence the
 * native route stands on, so it is logged. Capped for a long mission. */
enum { H1_RX_LINES = 240 };
static int h1_in_mission(HfSession* session)
{
 if(!InterlockedCompareExchange(&h1_ready,0,0)||cand.stopped||cand_api->game_state(cand_mod)!=HF_STATE_MISSION)return 0;
 cand_api->session(cand_mod,session);
 return session->role==HF_SESSION_HOST||session->role==HF_SESSION_JOINER;
}
#endif
static void h1_apply(uint64_t sender,uint32_t key,uint32_t index,const H1RpcArg* args,uint32_t count)
{
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 HfSession session={0};uint32_t ids[3]={0x7fff,0x7fff,0x7fff},picked=0x7fff,slot=0;
 /* A join's pickup that arrives before this PC reports a mission is not recorded. Say so, so it is not mistaken
  * for a message that never came. */
 if(key==0xd5b79752u&&sender&&InterlockedCompareExchange(&h1_ready,0,0)&&!cand.stopped&&
    h1_fields(key,args,count,ids)&&ids[2]>=AC_MIN_SELECTOR&&ids[2]<=AC_MAX_SELECTOR&&!h1_in_mission(&session))
  {
  cand_api->session(cand_mod,&session);
  cand_log("EIF23 RX early avatar=%u a=%u b=%u state=%u role=%u not recorded",ids[0],ids[1],ids[2],
   (unsigned)cand_api->game_state(cand_mod),(unsigned)session.role);
 }
 if((key==0xd5b79752u||key==0xfe5bf7a3u||key==0xa4617570u||key==0x2671dec5u)&&sender&&h1_in_mission(&session)&&
    h1_fields(key,args,count,ids)){
  if(InterlockedIncrement(&h1_rx_sequence)<=H1_RX_LINES)
   cand_log("EIF23 RX n=%ld time=%llu key=%08x avatar=%u a=%u b=%u",h1_rx_sequence,
    (unsigned long long)GetTickCount64(),key,ids[0],ids[1],ids[2]);
  if(key==0xfe5bf7a3u&&ids[1]>=AC_MIN_SELECTOR&&ids[1]<=AC_MAX_SELECTOR)
   ac_native_drop(ids[0],ids[1]);                 /* released before the game's handler, which clears the selection */
  if(key==0xd5b79752u&&ids[2]>=AC_MIN_SELECTOR&&ids[2]<=AC_MAX_SELECTOR){
   (void)ac_scope();       /* a join's pickups can arrive before the first tick has set the mode */
   if(ac_native_pickup(ids[0],ids[1],ids[2]))return;
   picked=ids[0];slot=ids[2];
  }
 }
#endif
 h1_apply_original(sender,key,index,args,count);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 if(picked!=0x7fff)ac_native_picked(picked,slot);
#endif
}

#ifdef EIF_HOST1_ACQUISITION_CHANNEL
/* One drop on the game's message, for a removal the game does not announce itself (drop wheel, death). A drop the
 * game does send (a used-up item, through 9AF090 with publish 1) must not be sent again. */
void eif_send_drop(uint32_t actor,uint32_t selector)
{
 HfSession session={0};uint32_t net,slot=selector;
 if(!h1_in_mission(&session)||selector<AC_MIN_SELECTOR||(net=h1_compact(actor))>=0x7fffu)return;
 const H1RpcArg args[2]={{1,4,&net},{1,4,&slot}};
 cand_log("EIF23 TX drop actor=%u selector=%u by=eif",net,slot);
 h1_send_original(0xfe5bf7a3u,UINT64_MAX-1,args,2);
}
/* The death handler ran here for a character whose extra items this PC only records. */
void eif_death_seen(uint32_t actor,unsigned kind)
{
 const unsigned records=ac_native_count(actor);
 if(records)cand_log("EIF23 death-handler actor=%x kind=%u records=%u",actor,kind,records);
}
static void h1_join_pickup(uint64_t peer,uint32_t actor,uint32_t member,uint32_t slot)
{
 const H1RpcArg args[3]={{1,4,&actor},{1,4,&member},{1,4,&slot}};
 cand_log("EIF23 TX pickup actor=%u member=%u selector=%u by=join-sync",actor,member,slot);
 h1_send_original(0xd5b79752u,peer,args,3);
}
/* Every extra item on one character: this PC's own, then the ones it records for other players. */
static void h1_join_items(uint64_t peer,uint32_t avatar)
{
 AcCarried own[AC_ITEMS];
 const unsigned count=ac_carried(own,AC_ITEMS);
 for(unsigned i=0;i<count;++i){
  const uint32_t actor=h1_compact(own[i].actor),member=h1_compact(own[i].member);
  if(actor==avatar&&member<0x7fffu)h1_join_pickup(peer,actor,member,own[i].selector);
 }
 for(unsigned i=0;i<AC_ITEMS;++i){
  const AcIn* item=&ac_in[i];
  if(!item->wire.serial||item->leaving||item->wire.actor!=avatar||
     (item->native.sample.resource&&ac_gone(item->wire.actor,item->native.sample.actor.entity,
                                            item->wire.member,item->native.sample.member.entity)))continue;
  h1_join_pickup(peer,avatar,item->wire.member,item->wire.selector);
 }
}
#endif

static __declspec(noinline) void h1_give(uint64_t to,uint32_t actor,uint32_t member,uint32_t role)
{
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 PickupFrameContexts* p=hpc_frame_contexts;PickupFrameChoice* c;
 NpsContext context;NpsRecord* record;DpRuntime* runtime;HfSession session={0};
 uintptr_t parent=(uintptr_t)_AddressOfReturnAddress()+sizeof(void*);
 if(InterlockedCompareExchange(&h1_ready,0,0)&&!cand.stopped&&p&&GetCurrentThreadId()==p->thread&&
    to==UINT64_MAX-1&&role==3&&(uintptr_t)_ReturnAddress()==h1_game+0x97cb62&&
    pfc_context(p,&context)&&npa_top.guard==&p->admission&&npa_top.slot<NPA_CAPACITY&&
    (c=pfc_choice(p,p->frames[npa_top.slot].frame))!=NULL&&!c->deferred&&!c->member->callbacks.poisoned&&
    (record=nps_record(&p->scope,c->frame->scope))!=NULL&&record->stage==NPS_VERIFIED){
  runtime=&c->member->runtime;
  cand_api->session(cand_mod,&session);
  if((session.role==HF_SESSION_HOST||session.role==HF_SESSION_JOINER)&&
     eif_host1_omit_give(&p->scope,record,&runtime->adapter.transaction,parent,c->member->callbacks.route,
      c->token,actor,member,role)){
   cand_log("EIF23 TX pickup actor=%x member=%x selector=%u by=pickup role=%u",
    actor,member,c->member->selector,(unsigned)session.role);
   h1_give_original(to,actor,member,c->member->selector);
   return;
  }
 }
#endif
 h1_give_original(to,actor,member,role);
}
static void h1_startup(uintptr_t game)
{
 static const uint8_t give[]={0x44,0x89,0x4c,0x24,0x20,0x53,0x48,0x83,0xec,0x60,0x48,0x8b,0x05,0xaf,0xb6,0xa4,0x01};
 static const uint8_t send[]={0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0x98,0,0,0,0x48,0x8b,0x05,0xc9,0xdb,0xa5,0x01,0x48,0x33,0xc4,0x48,0x89,0x84,0x24,0x80,0,0,0,0x45,0x8b,0xf9};
 static const uint8_t apply[]={0x41,0x8b,0xc0,0x49,0x8b,0xd1,0x4c,0x8d,0x05,0xc3,0x95,0x58,0x01,0x49,0xff,0x24,0xc0};
 static const uint8_t record[]={0x48,0x83,0xec,0x08,0x3b,0x0d,0x22,0xab,0x4a,0x02,0x75,0x0c,0x48,0x8d,0x05,0xf1,0xaa,0x17,0x01,0x48,0x83,0xc4,0x08,0xc3};
 const StartupPin pins[]={{0xbf0950,sizeof give,give,1},{0xbde430,sizeof send,send,1},
   {0xbc2d10,sizeof apply,apply,1},{0xfd9a40,sizeof record,record,1},pickup_pins[1]};
 StartupReader reader={0};size_t i,size=0;
 reader.api=cand_api;reader.mod=cand_mod;reader.game=cand_api->module_base("game.dll",&size);reader.size=size;
 if(reader.game!=game||cand_api->size<offsetof(HfApi,entity_of_network)+sizeof cand_api->entity_of_network||
    !cand_api->entity_of_network)return;
 for(i=0;i<sizeof pins/sizeof *pins;++i)if(!startup_pin_matches(&reader,&pins[i])){
  cand_log("HOST1 publication dormant pin=%x",pins[i].rva);return;
 }
 h1_game=game;
 if(cand_api->hook(cand_mod,game+0xbde430,(void*)h1_send,(void**)&h1_send_original)||!h1_send_original||
    cand_api->hook(cand_mod,game+0xbc2d10,(void*)h1_apply,(void**)&h1_apply_original)||!h1_apply_original||
    cand_api->hook(cand_mod,game+0xbf0950,(void*)h1_give,(void**)&h1_give_original)||!h1_give_original){
  cand_log("HOST1 publication dormant hook-refused");return;
 }
 InterlockedExchange(&h1_ready,1);
 /* mov ecx,a4617570 ... call BDE430 in the join sync. Without it only rejoin is affected. */
 static const uint8_t join[]={0xb9,0x70,0x75,0x61,0xa4,0xc7,0x44,0x24,0x50,0x01,0,0,0,0xc7,0x44,0x24,0x54,0x04,0,0,0,0xe8,0x78,0xe0,0x22,0x00};
 const StartupPin join_pin={0x9b039e,sizeof join,join,1};
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 if(startup_pin_matches(&reader,&join_pin))InterlockedExchange(&h1_join_ready,1);
 cand_log("EIF23 join-sync %s",h1_join_ready?"ready":"dormant");
#endif
 static const uint8_t exact[]={0x48,0x89,0x5c,0x24,0x10,0x44,0x89,0x44,0x24,0x18,0x57,0x48,0x83,0xec,0x60,0x48,0x8b,0x5,0xba,0xa9,0xa5,0x1,0x48,0x33,0xc4,0x48,0x89,0x44,0x24,0x50,0x48,0x8b};
 const StartupPin wield_pin={0xbe1640,sizeof exact,exact,1};
 if(startup_pin_matches(&reader,&wield_pin))h2_wield_send=(H2WieldSend)(game+0xbe1640);
 h3_startup(&reader);
#ifdef EIF_JOIN_HELD
 stj_install(game,size);
#endif
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 ac_startup(&reader);
#endif
 cand_log("HOST1 publication ready");
 cand_log("HOST2 exact wield %s",h2_wield_send?"ready":"dormant");
}
