/* Death drop, own character only (USS-EIF-DEATH-DROP-024). Built with EIF_DEATH_DROP.
 *
 * The game takes a character's inventory apart with one of two functions, both over its fixed five slots:
 *   9AE280  drop everything: each item through the exact drop 9A8840, so it can be picked up again
 *   9AE530  destroy everything: each entity through the entity manager
 * A utility EIF carries is attached to the body but is in none of the five slots, so both pass it by and it is lost.
 * EIF does the same thing for its own items just before the original, which then runs once, always.
 *
 * Every PC runs these for its own copy of a character. Nothing here asks who is host or counts players.
 * An item that no longer exists, or is no longer on that body, is left alone and logged.
 * The Samples prop is not a carried item and is never touched. */
#ifndef EIF_DEATH_DROP_INC
#define EIF_DEATH_DROP_INC

/* 9AE280/9AE530 take (inventory manager, unused, character, flag). All four are passed on unchanged. */
typedef uint64_t (*DdrWhole)(uint64_t,uint64_t,uint64_t,uint64_t);
typedef void (*DdrRelease)(void*,uint32_t,uint32_t,uint8_t,uint64_t,uint8_t);
typedef uint64_t (*DdrDescriptor)(uint32_t);
typedef void (*DdrDestroy)(uint64_t,uint32_t);
enum {DDR_DROP=0,DDR_DESTROY=1,DDR_RELEASE=0x9a8840,DDR_DESCRIPTOR=0xfd9d40,DDR_ENTITY_DESTROY=0xfdc310,
      DDR_ENTITY_MANAGER=0x346bf98,DDR_WIELDABLES=0x3326dc0};
static const unsigned char ddr_drop_entry[32]={0x45,0x85,0xc0,0x0f,0x84,0x8d,0x02,0x00,0x00,0x57,0x41,0x54,0x41,0x56,0x48,0x83,0xec,0x40,0x48,0x89,0x5c,0x24,0x60,0x45,0x0f,0xb6,0xe1,0x48,0x89,0x6c,0x24,0x68};
static const unsigned char ddr_drop_call[48]={0x44,0x8b,0xc1,0xc7,0x44,0x24,0x30,0x00,0x00,0x00,0x00,0xc7,0x44,0x24,0x34,0x00,0x00,0x40,0x40,0x45,0x0f,0xb6,0xcc,0x48,0x8b,0x44,0x24,0x30,0x8b,0xd7,0xc6,0x44,0x24,0x28,0x01,0x49,0x8b,0xce,0x48,0x89,0x44,0x24,0x20,0xe8,0xcf,0xa4,0xff,0xff};
static const unsigned char ddr_destroy_entry[32]={0x48,0x83,0xec,0x28,0x4c,0x8b,0xd9,0x45,0x85,0xc0,0x0f,0x84,0x7d,0x01,0x00,0x00,0x44,0x3b,0x05,0xd9,0x56,0xad,0x02,0x48,0x89,0x5c,0x24,0x30,0x48,0x89,0x74,0x24};
static const unsigned char ddr_destroy_call[38]={0x8b,0x3e,0x3b,0xfb,0x74,0x28,0x8b,0xcf,0xe8,0x6d,0xb7,0x62,0x00,0x48,0x85,0xc0,0x74,0x14,0x48,0x8b,0x0d,0xb9,0xd9,0xab,0x02,0x8b,0xd7,0xe8,0x2a,0xdd,0x62,0x00,0x8b,0x1d,0x60,0x56,0xad,0x02};
static const unsigned char ddr_release[16]={0x40,0x53,0x56,0x41,0x56,0x48,0x81,0xec,0xa0,0x00,0x00,0x00,0x48,0x8b,0x05,0xbd};
static DdrWhole ddr_original[2];
static uintptr_t ddr_game;
static unsigned ddr_installed;
/* Test seams: the game's own functions unless the harness replaces them. */
static DdrRelease ddr_release_call;static DdrDescriptor ddr_descriptor_call;static DdrDestroy ddr_destroy_call_fn;

/* The one place that answers "which EIF items does this character carry". Only this PC's own character has any
 * for now. Teammates would add a second source here. */
static unsigned ddr_items_of(uint32_t character,uint64_t manager,PairSelectionMember** items)
{
 const InventoryMembershipRegistry* registry=cand_registry();unsigned count=0;
 if(!pair_owner()||cand.stopped||!registry||registry->retired||registry->owner.binding.owner!=character||
    registry->owner.binding.manager!=manager)return 0;
 for(unsigned i=0;i<eif_pair_actor.count&&i<IMR_CAPACITY;++i){
  PairSelectionMember* member=&pair_selection.members[i];PickupMemberContext* p=member->pickup;
  if(p&&p->runtime.extra.phase==EXTRA_BOUND&&pfc_target(&eif_pair_actor.frames,p->registered)==p)items[count++]=member;
 }
 return count;
}

/* The game's own release asks only whether the item still exists. EIF adds one question, because its list can lag a
 * departure: is the item still on this body? Do not add identity comparisons here. Comparing with the pickup-time
 * identity refused both utilities in play (combined 044). */
static const char* ddr_confirm(const PairSelectionMember* member,uint32_t body,ExtraMemberObservation* seen)
{
 const PickupMemberContext* p=member->pickup;const ExtraSlotEvidence* bound=&p->runtime.extra.evidence;
 Reader reader={0};uintptr_t wieldables=0;
 reader.api=p->runtime.api;reader.slot=-1;
 if(!ddr_descriptor_call(bound->member.entity))return "gone";
 if(!get_ptr(&reader,ddr_game+DDR_WIELDABLES,&wieldables))return "wieldables";
 if(!extra_member_capture(extra_platform_read,&reader,bound->member.session,bound->member.registry,wieldables,
     bound->member.entity,p->runtime.platform.resource,seen))return "item_unreadable";
 if(seen->parent!=body)return "not_attached";
 return NULL;
}

/* One item. What EIF needs to free its own slot is read first but never decides the drop: without it the item still
 * leaves the body, and the next body's handover rebuilds the slots. The departure is recorded as the manual drop does,
 * so the ordinary owner tick frees the slot from what it then observes; nothing here touches the registration. */
/* The departure the owner tick later consumes, read while the item is still on the body. NULL = confirmed; used = 0
 * means the character could not be read, so the tick would have nothing to compare. */
static const char* ddr_departure(PairSelectionMember* member,uint32_t body,uint64_t manager,PshDeparture* departure)
{
 const ExtraSlotEvidence* bound=&member->pickup->runtime.extra.evidence;Reader reader={0};
 const char* why;
 reader.api=member->pickup->runtime.api;reader.slot=-1;
 memset(departure,0,sizeof *departure);
 why=ddr_confirm(member,body,&departure->expected);
 if(why)return why;
 departure->used=bound_snapshot_capture(extra_platform_read,&reader,bound->member.session,bound->member.registry,
   manager,body,&departure->before)?1u:0u;
 departure->member=member;departure->handle=member->pickup->registered;
 departure->registration=member->pickup->runtime.extra.registration;departure->owner=body;
 departure->entity=bound->member.entity;
 departure->inventory_manager=(uintptr_t)manager;departure->record=pair_selection.record;
 return NULL;
}

#ifdef EIF_HOST1_ACQUISITION_CHANNEL
void eif_send_drop(uint32_t actor,uint32_t selector);
void eif_death_seen(uint32_t actor,unsigned kind);
#endif
static const char* ddr_item(unsigned kind,PairSelectionMember* member,uint32_t body,uint64_t manager,uint8_t flag,
                            unsigned place,uint32_t* entity)
{
 /* Apart from each other and from the five stock directions, about three units out. */
 static const float way[2][2]={{2.1f,2.1f},{-2.1f,-2.1f}};
 const unsigned index=(unsigned)(member-pair_selection.members);
 const ExtraSlotEvidence* bound=&member->pickup->runtime.extra.evidence;
 PshDeparture departure={0};const char* why;uint64_t direction=0;uintptr_t entities=0;Reader reader={0};
 reader.api=member->pickup->runtime.api;reader.slot=-1;
 *entity=bound->member.entity;
 why=ddr_departure(member,body,manager,&departure);
 if(why)return why;
 if(kind==DDR_DESTROY&&!get_ptr(&reader,ddr_game+DDR_ENTITY_MANAGER,&entities))return "entity_manager";
 if(departure.used)psh_departures[index]=departure; /* the entered effect owns this observation, including an unwind */
 pair_native_before_effect();
 if(kind==DDR_DROP){
  memcpy(&direction,way[place&1],sizeof direction);
  ddr_release_call((void*)(uintptr_t)manager,body,*entity,flag,direction,1);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
  eif_send_drop(body,member->pickup->selector);
#endif
 }else ddr_destroy_call_fn(entities,*entity);
 return departure.used?NULL:"done_slot_not_freed";
}

static void ddr_before(unsigned kind,uint64_t manager,uint32_t character,uint8_t flag,uintptr_t caller)
{
 static const char* const names[2]={"drop","destroy"};
 PairSelectionMember* items[IMR_CAPACITY];const unsigned count=ddr_items_of(character,manager,items);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 eif_death_seen(character,kind);
#endif
 /* Say why when this is our own character and nothing is found: silence would look like the hook never ran. */
 {const InventoryMembershipRegistry* own=cand_registry();
  if(!count&&own&&own->owner.binding.owner==character)
   cand_log("DEATH-DROP %s caller=%llx flag=%u own=1 items=0 owner_thread=%d manager_match=%d retired=%u",names[kind],
    (unsigned long long)(caller-ddr_game),flag,pair_owner()?1:0,own->owner.binding.manager==manager,own->retired);}
 for(unsigned i=0;i<count;++i){uint32_t entity=0;
  const char* why=ddr_item(kind,items[i],character,manager,flag,i,&entity);
#ifdef EIF_UTILITY_POPUPS
  if(!why||!strcmp(why,"done_slot_not_freed"))up_note_death(entity,character);
#endif
  cand_log("DEATH-DROP %s caller=%llx flag=%u own=1 selector=%u item=%u result=%s",names[kind],
   (unsigned long long)(caller-ddr_game),flag,items[i]->pickup->selector,entity,why?why:"done");
 }
}

static uint64_t ddr_run(unsigned kind,uint64_t manager,uint64_t unused,uint64_t character,uint64_t flag,uintptr_t caller)
{
 if(ddr_installed&&(uint32_t)character){
  __try{ddr_before(kind,manager,(uint32_t)character,(uint8_t)flag,caller);}
  __except(EXCEPTION_EXECUTE_HANDLER){cand_log("DEATH-DROP fault=%08lx original_still_runs=1",GetExceptionCode());}
 }
 return ddr_original[kind](manager,unused,character,flag);
}
static uint64_t ddr_drop_detour(uint64_t a,uint64_t b,uint64_t c,uint64_t d)
{return ddr_run(DDR_DROP,a,b,c,d,(uintptr_t)_ReturnAddress());}
static uint64_t ddr_destroy_detour(uint64_t a,uint64_t b,uint64_t c,uint64_t d)
{return ddr_run(DDR_DESTROY,a,b,c,d,(uintptr_t)_ReturnAddress());}

/* From GAME_LOADED. Both hooks or neither does anything: a single hook that stays behaves as the original. */
static void death_drop_install(uintptr_t game,size_t size)
{
 static const struct {uint32_t rva;unsigned bytes;const unsigned char* expected;} pins[]={
  {0x9ae280,sizeof ddr_drop_entry,ddr_drop_entry},{0x9ae341,sizeof ddr_drop_call,ddr_drop_call},
  {0x9ae530,sizeof ddr_destroy_entry,ddr_destroy_entry},{0x9ae5c6,sizeof ddr_destroy_call,ddr_destroy_call},
  {DDR_RELEASE,sizeof ddr_release,ddr_release}};
 unsigned char live[64];unsigned i;
 if(ddr_installed||!game||size<DDR_ENTITY_MANAGER+8||!cand_api->hook||!cand_api->read_code)return;
 for(i=0;i<sizeof pins/sizeof pins[0];++i)
  if(cand_api->read_code(game+pins[i].rva,live,pins[i].bytes)||memcmp(live,pins[i].expected,pins[i].bytes)){
   cand_log("DEATH-DROP install=REFUSED site=%x stock_loss_unchanged=1",pins[i].rva);return;}
 ddr_game=game;
 ddr_release_call=(DdrRelease)(game+DDR_RELEASE);ddr_descriptor_call=(DdrDescriptor)(game+DDR_DESCRIPTOR);
 ddr_destroy_call_fn=(DdrDestroy)(game+DDR_ENTITY_DESTROY);
 if(cand_api->hook(cand_mod,game+0x9ae280,(void*)ddr_drop_detour,(void**)&ddr_original[DDR_DROP])||!ddr_original[DDR_DROP]||
    cand_api->hook(cand_mod,game+0x9ae530,(void*)ddr_destroy_detour,(void**)&ddr_original[DDR_DESTROY])||!ddr_original[DDR_DESTROY]){
  cand_log("DEATH-DROP install=REFUSED site=hook stock_loss_unchanged=1");return;}
 ddr_installed=1;
 cand_log("DEATH-DROP install=HOOKED");
}
#endif
