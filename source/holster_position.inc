/* Holster positions (EIF-HOLSTER-POSITIONS-029). Built with EIF_HOLSTER_POSITIONS.
 *
 * The game asks each weapon for one holster node, so two carried utilities of the same kind of weapon would share a
 * spot. EIF answers that question by the utility's position, which the provider already keeps one item per:
 *   position 0 (first, lowest free)  the PDA hip node
 *   position 1                        the weapon's own stock spot
 * A replacement takes its victim's position, and a survivor keeps its own, so nothing moves between spots. Nothing is
 * remembered here: every attach derives the answer from current positions.
 *
 * Two native attach paths exist. At pickup the incoming item is not registered yet, so its position comes from the
 * pickup in progress. Afterwards it comes from the registry. Anything else keeps the stock key.
 *
 * Ported from R845 (live solo, December 17). The one change in approach: R845 recognised its pickup by walking the
 * stack and expecting a return to 9AE21A. Native replacement now redirects the call at 9AE215, so the walk cannot
 * match. EIF instead notes the pickup frame it already receives (dp_pickup_before). */
#ifndef EIF_HOLSTER_POSITION_INC
#define EIF_HOLSTER_POSITION_INC
#include "fixed_jmp_install.h"
#include "holster_site_pins.h"

#define HSP_HIP_KEY UINT32_C(0x8464FB0E)
#define HSP_POSE_FLAG (UINT64_C(1)<<32)
enum {HSP_HIP_POSITION=0,HSP_LINES=64,HSP_WORLD_CELL=0x3326698};
typedef unsigned char (*HspHasNode)(uint32_t holder,uint32_t key);

/* The hip angle and offset for Silo, C4 and their copies: the maintainer's live tuning of December 25, starting
 * from the R834 Silo values. */
float hsp_pose_rotation[3]={-70.0f,183.0f,86.0f};
float hsp_pose_position[3]={0.015f,-0.030f,0.010f};
static unsigned hsp_pose_native;
uintptr_t hsp_pose_world_cell;
extern void hsp_has_key_bridge(void),hsp_node_key_bridge(void),hsp_angles_bridge(void),hsp_position_bridge(void);
extern void hsp_stow_key_bridge(void),hsp_stow_rotation_bridge(void),hsp_stow_position_bridge(void);

static Fji hsp_sites;
static uintptr_t hsp_game;
static unsigned hsp_lines;
static __declspec(thread) struct {const DpPickupCallFrame* frame;uint64_t serial;} hsp_pickup;

/* The pickup in progress on this thread. The serial ties the pointer to the admission it was noted under. */
static void hsp_pickup_begin(const DpPickupCallFrame* frame)
{hsp_pickup.frame=frame;hsp_pickup.serial=npa_top.serial;}
static void hsp_pickup_end(const DpPickupCallFrame* frame)
{if(hsp_pickup.frame==frame)hsp_pickup.frame=NULL;}

/* Incoming item of the live pickup, once EIF has claimed it: its position, else -1. */
static int hsp_incoming_position(uint32_t child,uint32_t parent,uint64_t* resource)
{
 PickupFrameContexts* contexts=hpc_frame_contexts;const DpPickupCallFrame* frame=hsp_pickup.frame;
 PickupFrameChoice* choice;PickupMemberContext* member;int claimed=0;
 if(!frame||!contexts||hsp_pickup.serial!=npa_top.serial||(uint32_t)frame->member!=child||(uint32_t)frame->actor!=parent)
  return -1;
 choice=pfc_inner_choice(contexts,frame);
 if(!choice||choice->deferred||choice->raw.member.instance.entity!=child)return -1;
 member=choice->member;
 if(member->callbacks.poisoned||!pfc_sample_matches(choice,&member->runtime.observer.last))return -1;
 /* A free position is claimed by the role-0 route. A replacement keeps role 3 and records the released victim. */
 if(frame->route==1)claimed=npc_claimed_scope(&member->callbacks,contexts->context,frame)!=0;
 if(!claimed&&choice->native_victim&&choice->native_released&&choice->bridge==frame)claimed=1;
 if(!claimed)return -1;
 *resource=choice->raw.resource;
 return (int)(member-contexts->members);
}

/* A registered utility on the local character: its position, else -1. */
static int hsp_member_position(uint32_t child,uint32_t parent,uint64_t* resource)
{
 const InventoryMembershipRegistry* registry;
 if(!pair_owner()||cand.stopped||!pair_identity())return -1;
 registry=cand_registry();
 if(!registry||registry->retired||registry->owner.binding.owner!=parent)return -1;
 for(unsigned i=0;i<eif_pair_actor.count&&i<IMR_CAPACITY;++i){
  PairSelectionMember* member=&pair_selection.members[i];ExtraPlatformCapture current={0};
  if(!member->pickup||member->pickup->operation.evidence.member.entity!=child)continue;
  if(!pair_capture_role(member,&current,1)||current.evidence.member.entity!=child||current.evidence.parent!=parent)return -1;
  *resource=binding_u64(current.evidence.descriptor);
  return (int)i;
 }
 return -1;
}

/* The position of an added slot's number, as this PC's own items have it: its place among the carried slots, else -1.
 * Numbers depend on which mods registered, so they are never assumed. A joined PC never closes the slot table; a copy
 * is numbered the way the close would number it, which changes nothing. */
static int hsp_position_of(uint32_t selector)
{
#ifdef EIF_SPLIT_PROVIDER
 EstTable table;
 AcquireSRWLockShared(&eif_slots_lock);table=eif_slots;ReleaseSRWLockShared(&eif_slots_lock);
#ifdef EIF_UTILITY_WHEEL_TEST_TEMPORARY
 est_close(&table,EIF_SPLIT_PROVIDER_ID,"samples");       /* as eif_slots_close */
#else
 est_close(&table,NULL,NULL);
#endif
 for(uint32_t i=0;i<table.carried;++i){
  const EstSlot* slot=est_position(&table,i);
  if(slot&&slot->number==selector)return (int)i;
 }
 return -1;
#else
 return selector>=9u?(int)(selector-9u):-1;
#endif
}
/* The number of position 0, the hip's. 0 = no slots registered. */
static uint32_t hsp_first_selector(void)
{
 for(uint32_t selector=EIF_FIRST_EXTRA_SELECTOR;selector<=EIF_LAST_EXTRA_SELECTOR;++selector)if(hsp_position_of(selector)==0)return selector;
 return 0;
}

#ifdef EIF_HOST1_ACQUISITION_CHANNEL
/* A teammate's utility, from the list the game's pickup messages fill (EIF-TEAMMATE-HOLSTER-077): its position, else
 * -1. An item still attaching counts, because the game asks for the spot during the attach. That list belongs to the
 * game thread; a question from anywhere else keeps the stock spot. */
static unsigned hsp_off_thread;
static int hsp_team_position(uint32_t child,uint32_t parent,uint64_t* resource)
{
 if(cand.stopped||!cand_session.thread)return -1;
 if(GetCurrentThreadId()!=cand_session.thread){
  if(!hsp_off_thread){hsp_off_thread=1;cand_log("HOLSTER teammate question off the game thread");}
  return -1;
 }
 for(unsigned i=0;i<AC_ITEMS;++i){
  const AcIn* item=&ac_in[i];AcNative now={0};
  if(!item->wire.serial||item->leaving||
     cand_api->entity_of_network(cand_mod,item->wire.member)!=child||
     cand_api->entity_of_network(cand_mod,item->wire.actor)!=parent)continue;
  *resource=item->native.sample.resource;
  if(!*resource){(void)ac_observe(&item->wire,&now);*resource=now.sample.resource;}
  return hsp_position_of(item->wire.selector);
 }
 return -1;
}
#endif

#ifdef EIF_PDA_HIDE
/* Which item was last put on each character's hip, for the PDA (EIF-PDA-HIDE-078). The one before it is kept too:
 * during a replacement the new item is attached before the game lists it. */
static int pda_active(void);
enum {HSP_HIPS=32};
static struct {uint32_t character,item,before;} hsp_hips[HSP_HIPS];
static uint64_t hsp_hips_epoch;

static void hsp_hip_note(uint32_t character,uint32_t item)
{
 unsigned at=HSP_HIPS;
 if(!pda_active()||!cand_session.thread||GetCurrentThreadId()!=cand_session.thread||!character)return;
 if(hsp_hips_epoch!=cand_session.epoch_cell){memset(hsp_hips,0,sizeof hsp_hips);hsp_hips_epoch=cand_session.epoch_cell;}
 for(unsigned i=0;i<HSP_HIPS;++i){
  if(hsp_hips[i].character==character){at=i;break;}
  if(!hsp_hips[i].character&&at==HSP_HIPS)at=i;
 }
 if(at==HSP_HIPS)at=0;
 if(hsp_hips[at].character!=character){hsp_hips[at].character=character;hsp_hips[at].item=0;hsp_hips[at].before=0;}
 if(!item){hsp_hips[at].item=0;hsp_hips[at].before=0;}   /* the stock spot was used: the hip is free */
 else if(hsp_hips[at].item!=item){hsp_hips[at].before=hsp_hips[at].item;hsp_hips[at].item=item;}
}

/* 1 = the utility in this character's first added slot is one that went to the hip. */
static int pda_hip_occupied(uint32_t character)
{
 unsigned i;
 if(hsp_hips_epoch!=cand_session.epoch_cell)return 0;
 for(i=0;i<HSP_HIPS&&hsp_hips[i].character!=character;++i);
 if(i==HSP_HIPS)return 0;
 const uint32_t first=hsp_first_selector();
 if(!first)return 0;
 const CtEntry* entry=ct_table.session==cand_session.epoch_cell?ct_find(&ct_table,character,first):NULL;
 if(entry&&ct_game&&(entry->item==hsp_hips[i].item||entry->item==hsp_hips[i].before)){
  Reader reader={0};
  reader.api=cand_api;reader.slot=-1;
  if(ct_live(&reader,entry))return 1;
 }
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 for(unsigned n=0;n<AC_ITEMS;++n){
  const AcIn* item=&ac_in[n];
  if(!item->wire.serial||item->leaving||item->state!=AC_IN_ATTACHED||item->wire.selector!=first||
     item->native.sample.actor.entity!=character)continue;
  if((item->native.sample.member.entity==hsp_hips[i].item||item->native.sample.member.entity==hsp_hips[i].before)&&
     !ac_gone(item->wire.actor,character,item->wire.member,item->native.sample.member.entity))return 1;
 }
#endif
 return 0;
}
#endif

/* The low half is the native key. The high half is read only inside the same stow invocation. */
static uint64_t hsp_choose(const char* path,const unsigned char* services,uint32_t child,uint32_t holder,
                           uint32_t stock,uint32_t parent,uint64_t caller)
{
 uint64_t answer=stock,resource=0;HspHasNode has_node;int position;
 if(!stock||!holder||holder==UINT32_MAX)return answer;
 __try{
  position=hsp_incoming_position(child,parent,&resource);
  if(position<0)position=hsp_member_position(child,parent,&resource);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
  if(position<0)position=hsp_team_position(child,parent,&resource);
#endif
  if(position>=0){
   const char* spot="stock";
   if(position==HSP_HIP_POSITION){
    memcpy(&has_node,services+0x6d0,sizeof has_node);
    if(has_node&&has_node(holder,HSP_HIP_KEY)){
     unsigned char identity[8];memcpy(identity,&resource,8);
      /* Silo, C4 and their copies share it. */
      answer=HSP_HIP_KEY|(!hsp_pose_native&&uss_utility_family(identity)!=USS_UTILITY_FAMILY_UNKNOWN?HSP_POSE_FLAG:0);spot="hip";
    }else spot="stock_no_node";
#ifdef EIF_PDA_HIDE
    hsp_hip_note(parent,(uint32_t)answer==HSP_HIP_KEY?child:0);
#endif
   }
   if(hsp_lines<HSP_LINES){++hsp_lines;
    cand_log("HOLSTER path=%s item=%u position=%d resource=%llx spot=%s caller=%llx",path,child,position,
     (unsigned long long)resource,spot,(unsigned long long)(caller?caller-hsp_game:0));}
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){answer=stock;cand_log("HOLSTER fault=%08lx path=%s",GetExceptionCode(),path);}
 return answer;
}

/* 8BF9EE. Low half: the hip key, or 0 to leave the stock key. High half: use the corrected pose. */
uint64_t hsp_pickup_key(const unsigned char* services,uint32_t child,uint32_t holder,uint32_t stock,uint32_t parent)
{
 const uint64_t answer=hsp_choose("attach",services,child,holder,stock,parent,0);
 return (uint32_t)answer==HSP_HIP_KEY?answer:0;
}
/* 8C04B7. */
uint64_t hsp_stow_key(const unsigned char* services,uint32_t child,uint32_t holder,uint32_t stock,uint32_t parent,
                      uint64_t caller)
{return hsp_choose("stow",services,child,holder,stock,parent,caller);}

#ifdef EIF_HOLSTER_TUNING
#include "holster_tuning.inc"
#endif

/* From GAME_LOADED, after the replacement sites. All seven sites or none. 0 = a hold or write was left uncertain. */
static int holster_install(uintptr_t game,size_t size)
{
 static const struct {uint32_t rva,len;const unsigned char* expected;} rows[HSP_SITE_COUNT]=HSP_SITE_RVAS;
 static const FjiPin fixed[]=HSP_CONTEXT;
 void* const targets[HSP_SITE_COUNT]={(void*)hsp_has_key_bridge,(void*)hsp_node_key_bridge,(void*)hsp_angles_bridge,
  (void*)hsp_position_bridge,(void*)hsp_stow_key_bridge,(void*)hsp_stow_rotation_bridge,(void*)hsp_stow_position_bridge};
 static FjiSite sites[HSP_SITE_COUNT];static FjiPin context[sizeof fixed/sizeof fixed[0]+1];
 FjiPlan plan;unsigned i,status,count=sizeof fixed/sizeof fixed[0];
 if(!game||size<HSP_WORLD_CELL+8)return 1;
 for(i=0;i<HSP_SITE_COUNT;++i)sites[i]=(FjiSite){rows[i].rva,rows[i].len,rows[i].expected,targets[i],0xe8};
 memcpy(context,fixed,sizeof fixed);
 /* The equip call at 9AE215 is stock, or belongs to our own replacement. Anyone else's redirect refuses. */
#ifdef EIF_NATIVE_REPLACEMENT
 if(!r019_installed)
#endif
  context[count++]=(FjiPin){0x9ae215,sizeof hsp_stock_equip_call,hsp_stock_equip_call,0};
 hsp_game=game;hsp_pose_world_cell=game+HSP_WORLD_CELL;
 plan=(FjiPlan){sites,HSP_SITE_COUNT,context,count,cand_api->read_code};
 status=fji_install(&hsp_sites,game,size,&plan,gp_alloc_near);
 cand_log("HOLSTER SITES status=%u why=%u site=%u written=%u of=%u",status,hsp_sites.why,hsp_sites.site,
  hsp_sites.written,(unsigned)HSP_SITE_COUNT);
 return !(hsp_sites.pause.count||hsp_sites.pause.release_failure||status==FJI_UNCERTAIN);
}
#endif
