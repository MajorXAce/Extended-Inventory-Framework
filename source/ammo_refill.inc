/* Ammo refill for weapons in EIF slots (EIF-AMMO-REFILL-025, slice 1). Built with EIF_AMMO_REFILL.
 *
 * The game refills "the three weapons and the backpack" in three separate functions, none of which looks at EIF's slots:
 *   9AD3B0  ground ammo box and resupply (amount per slot, or one amount for all)
 *   880E20  using your own supply pack
 *   B735B0  a teammate using their pack on you (runs on your PC)
 * and offers ammo only when NeedsAmmo (9AD7D0) finds one of the same weapons short.
 *
 * EIF lets each function finish, then asks the game's own single-weapon refill (757F70) for each extra weapon, with the
 * amount the game gave the support weapon. The amount, caps and ammo type stay the game's. An item without ammunition is
 * left alone by the game's function itself, so EIF keeps no list of which items those are.
 *
 * Only this PC's own character has extras here. A teammate's extras need the multiplayer slot table (slice 2). */
#ifndef EIF_AMMO_REFILL_INC
#define EIF_AMMO_REFILL_INC

typedef uint64_t (*ArfGround)(uint64_t,uint64_t,uint64_t,float,const float*);
typedef uint64_t (*ArfCall)(uint64_t,uint64_t,uint64_t,uint64_t);
typedef void (*ArfRefill)(uint64_t,uint32_t,float);
typedef uint8_t (*ArfLow)(uint64_t,uint32_t);
enum {ARF_GROUND=0,ARF_PACK=1,ARF_GIVEN=2,ARF_NEEDS=3,ARF_PACK_SCALE=0x23c6d70,ARF_EVENTS=0x3326e68,
      ARF_EVENT_COUNT=0x42f0,ARF_EVENT_TYPE=0x4300,ARF_EVENT_REFILL=0x1a};
static const unsigned char arf_ground_entry[32]={0x48,0x83,0xec,0x48,0x3b,0x15,0x66,0x68,0xad,0x02,0x4c,0x8b,0x15,0x77,0x93,0x97,0x02,0x0f,0x29,0x74,0x24,0x20,0x0f,0x28,0xf3,0x0f,0x84,0xa3,0x02,0x00,0x00,0x45};
static const unsigned char arf_ground_support[28]={0x39,0x47,0x08,0x74,0x17,0x48,0x85,0xdb,0x74,0x07,0xf3,0x0f,0x10,0x53,0x08,0xeb,0x03,0x0f,0x28,0xd6,0x8b,0x57,0x08,0xe8,0x3f,0xa9,0xda,0xff};
static const unsigned char arf_pack_entry[32]={0x45,0x85,0xc0,0x0f,0x84,0xd2,0x02,0x00,0x00,0x53,0x48,0x83,0xec,0x40,0x4c,0x8b,0x0d,0x03,0x59,0xaa,0x02,0x41,0x8b,0xd8,0x48,0x89,0x6c,0x24,0x50,0x48,0x89,0x74};
static const unsigned char arf_pack_scale[8]={0xf3,0x0f,0x10,0x35,0xbf,0x5e,0xb4,0x01};
static const unsigned char arf_pack_support[16]={0x39,0x47,0x08,0x74,0x0b,0x8b,0x57,0x08,0x0f,0x28,0xd6,0xe8,0x8e,0x6e,0xed,0xff};
static const unsigned char arf_given_entry[32]={0x40,0x53,0x41,0x54,0x41,0x57,0x48,0x83,0xec,0x30,0x4c,0x8b,0x25,0xa7,0x38,0x7b,0x02,0x45,0x33,0xff,0x8b,0xda,0x45,0x39,0xbc,0x24,0xf0,0x42,0x00,0x00,0x0f,0x86};
static const unsigned char arf_given_scale[8]={0xf3,0x0f,0x10,0x35,0x7b,0x37,0x85,0x01};
static const unsigned char arf_given_loop[23]={0x41,0x8b,0xc7,0x48,0x05,0x30,0x04,0x00,0x00,0x48,0x03,0xc0,0x41,0x83,0x3c,0xc4,0x1a,0x0f,0x85,0x7a,0x02,0x00,0x00};
static const unsigned char arf_given_support[16]={0x39,0x47,0x08,0x74,0x0b,0x8b,0x57,0x08,0x0f,0x28,0xd6,0xe8,0xe9,0x46,0xbe,0xff};
static const unsigned char arf_needs_entry[32]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x83,0xec,0x20,0x4c,0x8b,0x15,0x4d,0x8f,0x97,0x02,0x33,0xff,0x3b,0x15,0x2d};
static const unsigned char arf_needs_support[21]={0x39,0x43,0x08,0x74,0x16,0x8b,0x53,0x08,0xe8,0xf8,0xa1,0xda,0xff,0x84,0xc0,0x0f,0x85,0xb5,0x00,0x00,0x00};
static const unsigned char arf_single_entry[16]={0x48,0x83,0xec,0x28,0x3b,0x15,0xa6,0xbc,0xd2,0x02,0x0f,0x84,0x89,0x01,0x00,0x00};
static const unsigned char arf_short_entry[32]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x57,0x48,0x83,0xec,0x20,0x4c,0x8b,0x3d,0x8b,0xeb,0xbc,0x02,0x8b,0xda,0x4c};
static void* arf_original[4];
static uintptr_t arf_game;
static unsigned arf_installed;
/* Test seams: the game's own functions unless the harness replaces them. */
static ArfRefill arf_refill_call;static ArfLow arf_low_call;

/* The one place that answers "which EIF weapons is this character carrying right now". The registry says which item is
 * in each slot; the last check asks whether it is still on the body, because the registry can lag a departure. */
static unsigned arf_items(uint32_t character,uint32_t items[IMR_CAPACITY])
{
 const InventoryMembershipRegistry* registry=cand_registry();unsigned count=0;
 if(!character||character==UINT32_MAX||!pair_owner()||cand.stopped||!registry||registry->retired||
    registry->owner.binding.owner!=character)return 0;
 for(unsigned i=0;i<eif_pair_actor.count&&i<IMR_CAPACITY;++i){
  const PickupMemberContext* p=pair_selection.members[i].pickup;InventoryMemberQuery query={0};InventoryMemberResult found={0};
  Reader reader={0};ExtraMemberObservation seen={0};uintptr_t wieldables=0;
  if(!p||p->runtime.extra.phase!=EXTRA_BOUND)continue;
  query.use=IMR_OWNED;query.owner=character;query.selector=p->selector;query.thread=GetCurrentThreadId();
  query.session_ready=1;query.session=registry->session;
  if(imr_lookup(registry,&query,&p->registered,&p->runtime.extra.evidence,&found)!=IMR_MEMBER)continue;
  reader.api=p->runtime.api;reader.slot=-1;
  /* The read succeeds only for the current lifetime of that entity, so a reused ID is not refilled. */
  if(!get_ptr(&reader,p->runtime.platform.game+0x3326dc0,&wieldables)||
     !extra_member_capture(extra_platform_read,&reader,p->runtime.extra.evidence.member.session,
       p->runtime.extra.evidence.member.registry,wieldables,found.member,p->runtime.platform.resource,&seen)||
     seen.parent!=character)continue;
  items[count++]=found.member;
 }
 return count;
}

/* After the game's own refill. Each weapon is asked once; a fault ends the pass and nothing is tried again. */
static void arf_refill(const char* route,uint32_t character,float scale)
{
 uint32_t items[IMR_CAPACITY];unsigned count=0,done=0;
 __try{
  count=arf_items(character,items);
  while(done<count){const uint32_t item=items[done++];arf_refill_call(0,item,scale);}
 }__except(EXCEPTION_EXECUTE_HANDLER){cand_log("AMMO-REFILL %s fault=%08lx asked=%u no_retry=1",route,GetExceptionCode(),done);return;}
 if(count)cand_log("AMMO-REFILL %s asked=%u scale=%.3f",route,count,scale);
}

/* 9AD3B0(manager, character, unused, scale, per-slot amounts or NULL). Entry 2 of the list is the support weapon. */
static uint64_t arf_ground_detour(uint64_t a,uint64_t character,uint64_t c,float scale,const float* per_slot)
{
 float amount=scale;
 const uint64_t result=((ArfGround)arf_original[ARF_GROUND])(a,character,c,scale,per_slot);
 if(arf_installed){
  __try{if(per_slot)amount=per_slot[2];}__except(EXCEPTION_EXECUTE_HANDLER){return result;}
  arf_refill("ground",(uint32_t)character,amount);
 }
 return result;
}
/* 880E20(a, b, character). The amount is the constant the function itself loads. */
static uint64_t arf_pack_detour(uint64_t a,uint64_t b,uint64_t character,uint64_t d)
{
 const uint64_t result=((ArfCall)arf_original[ARF_PACK])(a,b,character,d);
 if(arf_installed&&(uint32_t)character)arf_refill("own_pack",(uint32_t)character,*(const float*)(arf_game+ARF_PACK_SCALE));
 return result;
}
/* B735B0(a, character). Its body runs once for each refill entry in a short game list (normally one). The count is read
 * before the call, so the extras get exactly as many refills as the support weapon. */
static uint64_t arf_given_detour(uint64_t a,uint64_t character,uint64_t c,uint64_t d)
{
 unsigned times=0,i;uint64_t result;
 if(arf_installed){
  __try{
   const uintptr_t list=*(const uintptr_t*)(arf_game+ARF_EVENTS);
   const uint32_t count=*(const uint32_t*)(list+ARF_EVENT_COUNT);
   for(i=0;i<count&&i<4;++i)if(*(const uint32_t*)(list+ARF_EVENT_TYPE+i*16)==ARF_EVENT_REFILL)++times;
  }__except(EXCEPTION_EXECUTE_HANDLER){times=0;cand_log("AMMO-REFILL teammate list_unreadable");}
 }
 result=((ArfCall)arf_original[ARF_GIVEN])(a,character,c,d);
 for(i=0;i<times;++i)arf_refill("teammate",(uint32_t)character,*(const float*)(arf_game+ARF_PACK_SCALE));
 return result;
}
/* NeedsAmmo(unused, character). Only turns "no" into "yes", using the game's own per-weapon test. Without this an extra
 * that is the only thing short gets no prompt from a box or from your own pack. */
static uint64_t arf_needs_detour(uint64_t a,uint64_t character,uint64_t c,uint64_t d)
{
 static unsigned logged;
 const uint64_t result=((ArfCall)arf_original[ARF_NEEDS])(a,character,c,d);
 if(!arf_installed||(uint8_t)result)return result;
 __try{
  uint32_t items[IMR_CAPACITY];const unsigned count=arf_items((uint32_t)character,items);
  for(unsigned i=0;i<count;++i)if(arf_low_call(0,items[i])){
   if(logged<8){++logged;cand_log("AMMO-REFILL needs item=%u",items[i]);}
   return (result&~(uint64_t)0xff)|1u;
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){return result;} /* the game's own answer stands */
 return result;
}

/* From GAME_LOADED. All four hooks or none does anything: a hook that stays behaves as the original. */
static void ammo_refill_install(uintptr_t game,size_t size)
{
 static const struct {uint32_t rva;unsigned bytes;const unsigned char* expected;} pins[]={
  {0x9ad3b0,sizeof arf_ground_entry,arf_ground_entry},
  {0x9ad615,sizeof arf_ground_support,arf_ground_support},
  {0x880e20,sizeof arf_pack_entry,arf_pack_entry},
  {0x880ea9,sizeof arf_pack_scale,arf_pack_scale},
  {0x8810d2,sizeof arf_pack_support,arf_pack_support},
  {0xb735b0,sizeof arf_given_entry,arf_given_entry},
  {0xb735ed,sizeof arf_given_scale,arf_given_scale},
  {0xb73600,sizeof arf_given_loop,arf_given_loop},
  {0xb73877,sizeof arf_given_support,arf_given_support},
  {0x9ad7d0,sizeof arf_needs_entry,arf_needs_entry},
  {0x9ad89b,sizeof arf_needs_support,arf_needs_support},
  {0x757f70,sizeof arf_single_entry,arf_single_entry},
  {0x757aa0,sizeof arf_short_entry,arf_short_entry}};
 static const uint32_t site[4]={0x9ad3b0,0x880e20,0xb735b0,0x9ad7d0};
 void* const detour[4]={(void*)arf_ground_detour,(void*)arf_pack_detour,(void*)arf_given_detour,(void*)arf_needs_detour};
 unsigned char live[64];unsigned i;
 if(arf_installed||!game||size<ARF_EVENTS+8||!cand_api->hook||!cand_api->read_code)return;
 for(i=0;i<sizeof pins/sizeof pins[0];++i)
  if(cand_api->read_code(game+pins[i].rva,live,pins[i].bytes)||memcmp(live,pins[i].expected,pins[i].bytes)){
   cand_log("AMMO-REFILL install=REFUSED site=%x stock_refill_unchanged=1",pins[i].rva);return;}
 arf_game=game;arf_refill_call=(ArfRefill)(game+0x757f70);arf_low_call=(ArfLow)(game+0x757aa0);
 for(i=0;i<4;++i)if(cand_api->hook(cand_mod,game+site[i],detour[i],&arf_original[i])||!arf_original[i]){
  cand_log("AMMO-REFILL install=REFUSED site=hook stock_refill_unchanged=1");return;}
 arf_installed=1;
 cand_log("AMMO-REFILL install=HOOKED");
}
#endif
