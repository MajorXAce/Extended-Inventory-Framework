/* Empty hands after a held item leaves: the game's empty-slot rule, for EIF's added slots. Built with EIF_EMPTY_SLOT_RETURN.
 *
 * A93E90 with an empty support slot makes the primary current instead. EIF used to discard a request for an added slot
 * that holds nothing, so the character update's retry (A93418: it asks for the CURRENT slot again when the hands do not
 * match it) never got anywhere. Now such a request is passed on as a request for the primary, whoever asked.
 * "Cannot tell" is not "empty": anything unreadable or in progress keeps the request as it was.
 * No second hook on A93E90: this runs in EIF's own handler. The DISCARD-RETURN lines stay, to show what arrived. */
#ifndef EIF_EMPTY_SLOT_RETURN_INC
#define EIF_EMPTY_SLOT_RETURN_INC
enum {ERR_REQUEST=0xa93e90,ERR_FROM_DISCARD=0xa96224,ERR_PRIMARY=1,ERR_LOG_MS=2000,ERR_LOG_LINES=200,ERR_PRIMARY_LINES=200};
static const unsigned char err_entry[32]={0x4c,0x8b,0xdc,0x55,0x57,0x48,0x8b,0xec,0x48,0x83,0xec,0x78,0x48,0x8b,0x05,0x6d,0x81,0xba,0x01,0x48,0x33,0xc4,0x48,0x89,0x45,0xe0,0x8b,0x01,0x48,0x8b,0xf9,0x49};
static const unsigned char err_call[147]={0x83,0xf9,0x05,0x44,0x0f,0x45,0xf1,0x44,0x8b,0x8d,0x08,0x01,0x00,0x00,0x45,0x8d,0x78,0xff,0x44,0x0f,0xaf,0xcb,0x45,0x85,0xc0,0x74,0x58,0x4c,0x8b,0x95,0xf8,0x00,0x00,0x00,0x44,0x8b,0x9d,0x04,0x01,0x00,0x00,0x90,0x41,0x8b,0xc7,0x42,0x8d,0x0c,0x0e,0x48,0x23,0xc8,0x41,0x8b,0x04,0xca,0x49,0x8d,0x14,0xca,0x41,0x3b,0xc3,0x74,0x2b,0x3b,0xc3,0x74,0x2b,0xff,0xc6,0x41,0x3b,0xf0,0x72,0xde,0xeb,0x25,0x3b,0xc3,0x0f,0x85,0x1e,0xff,0xff,0xff,0x41,0x8b,0x41,0x04,0xe9,0x17,0xff,0xff,0xff,0x3b,0xc3,0x75,0x81,0x41,0x8b,0x41,0x04,0xe9,0x7a,0xff,0xff,0xff,0x3b,0xc3,0x75,0x03,0x8b,0x7a,0x04,0x8b,0xc7,0x41,0x8b,0xd6,0x48,0x69,0xc8,0x38,0x12,0x00,0x00,0x48,0x81,0xc1,0xd0,0xdc,0x53,0x00,0x48,0x03,0xcd,0xe8,0x6c,0xdc,0xff,0xff,0xe9,0x4a,0xfe,0xff,0xff};
static uintptr_t err_game;
static unsigned err_installed,err_lines,err_primary_lines;
static uint64_t err_until;      /* every request is logged until this time, after the game compared a held item that left */

/* Does this added slot certainly hold nothing? A released item counts as gone before its slot is freed. */
static unsigned err_slot_empty(uint32_t selector)
{
 unsigned found=0;
 if(pair_selection.pending||eif_pair_actor.frames.busy||!pair_identity())return 0;
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 /* A replacement in the held slot: its new item is drawn once it is registered. */
 if((ngr_wield.armed||ngr_wield.noted)&&ngr_wield.selector==selector)return 0;
#endif
 for(unsigned i=0;i<eif_pair_actor.count&&i<IMR_CAPACITY;++i){
  const PickupMemberContext* p=pair_selection.members[i].pickup;
  if(!p||p->selector!=selector)continue;
  ++found;
  if(p->entry.active||psh_in_pickup==i+1||(psh_replacement.used&&psh_replacement.member==&pair_selection.members[i]))return 0;
  if(!psh_departures[i].used&&p->runtime.extra.phase!=EXTRA_EMPTY)return 0;
 }
 return found==1; /* a temporary item's selector (Samples) is no member: never "empty" here */
}

/* A departed desired item is unavailable before its release receipt retires.
 * Match the current member and native record before scoping that refusal. */
static unsigned err_released(unsigned index,const ExtraRegisterFrame* frame)
{
 const PshDeparture* departure=&psh_departures[index];
 const PairSelectionMember* member=&pair_selection.members[index];
 const PickupMemberContext* pickup=member->pickup;
 return departure->used&&pickup&&departure->member==member&&
    departure->owner==cand_registry()->owner.binding.owner&&
    departure->record==pair_selection.record&&frame->gpr[XR_R15]==departure->record&&
    imr_handle_equal(departure->handle,pickup->registered)&&
    departure->registration==pickup->runtime.extra.registration&&
    err_slot_empty(pickup->selector);
}

#ifdef EIF_EMPTY_OUTGOING_RETURN
/* Current empty slot is a different question from an empty destination.
 * Require completed retirement, a known row and an independently empty hand. */
static int pair_empty_outgoing(uint32_t selector)
{
 const InventoryMembershipRegistry* registry=cand_registry();
 Reader reader={0};
 SnapshotBinding binding;
 uintptr_t manager=0;
 uint32_t selected=0,held=0;
 if(!registry||!pair_session_current()||!err_slot_empty(selector)||
    ct_table.session!=pair_selection.epoch||ct_find(&ct_table,registry->owner.binding.owner,selector))return 0;
 for(unsigned i=0;i<eif_pair_actor.count;++i){
  const PickupMemberContext* p=pair_selection.members[i].pickup;
  if(p&&p->selector==selector&&(psh_departures[i].used||p->runtime.extra.phase!=EXTRA_EMPTY))return 0;
 }
 reader.api=cand_api;reader.slot=-1;
 if(!snapshot_binding_resolve(extra_platform_read,&reader,registry->owner.binding.manager,
                              registry->owner.binding.owner,&binding)||
    binding.row!=registry->owner.binding.row||
    memcmp(binding.identity,registry->owner.binding.identity,sizeof binding.identity)||
    !cand_read_selector(NULL,binding.row,&selected)||selected!=selector||
    !get_ptr(&reader,cand_session.runtime.platform.game+0x3326420,&manager)||
    !eif_tmprd_held_member(extra_platform_read,&reader,manager,registry->owner.binding.owner,&held)||valid_id(held))return 0;
 return pair_identity()&&registry==cand_registry()&&err_slot_empty(selector)&&
        ct_table.session==pair_selection.epoch&&!ct_find(&ct_table,registry->owner.binding.owner,selector)&&
        cand_read_selector(NULL,binding.row,&selected)&&selected==selector;
}

static unsigned pair_empty_outgoing_bridge(unsigned kind,const ExtraRegisterFrame* frame,uint32_t selector)
{
 const SnapshotBinding* binding=&cand_registry()->owner.binding;
 unsigned frame_matches=frame->gpr[XR_R15]==pair_selection.record;
 if(kind==XR_APPLY_CURRENT){
  const uint64_t rows=frame->gpr[XR_R12],offset=frame->gpr[XR_R8];
  frame_matches=frame->gpr[XR_R13]==binding->manager&&(uint32_t)frame->gpr[XR_RBX]==binding->owner&&
                offset<=UINT64_MAX-rows&&rows+offset==binding->row;
 }
 const unsigned empty=frame_matches&&pair_empty_outgoing(selector);
 if(empty){
  static unsigned lines[2];
  unsigned* count=&lines[kind==XR_APPLY_CURRENT];
  if(*count<24){
   ++*count;
   cand_log("EMPTY-OUTGOING kind=%u selector=%u known_empty=1 route=native",kind,selector);
  }
 }
 return empty;
}
#endif

/* The request to make for our own character: the primary instead of an added slot that holds nothing. */
static uint32_t err_choose(uint32_t character,uint32_t selector)
{
 const InventoryMembershipRegistry* registry=cand_registry();
 if(selector<IMR_FIRST_EXTRA_SELECTOR||selector>EIF_LAST_EXTRA_SELECTOR)return selector;
 if(!pair_owner()||cand.stopped||!registry||registry->retired||registry->owner.binding.owner!=character)return selector;
 return err_slot_empty(selector)?ERR_PRIMARY:selector;
}

/* Every request for our own character: from EIF's handler. Returns the request to carry out. */
static uint32_t err_request(const void* record,uint32_t requested,uint64_t caller)
{
 uint32_t given=requested,character=0;
 if(!err_installed)return requested;
 __try{
  const uint64_t from=caller>err_game?caller-err_game:0;
  if(!cand_api->read((uintptr_t)record,&character,4))given=err_choose(character,requested); /* first word: whose state */
  if(given!=requested&&err_primary_lines<ERR_PRIMARY_LINES){
   ++err_primary_lines;
   cand_log("EMPTY-SLOT primary requested=%u caller=%llx",requested,(unsigned long long)from);
  }
  if((caller==err_game+ERR_FROM_DISCARD||CAND_NOW()<err_until)&&err_lines<ERR_LOG_LINES){
   ++err_lines;
   cand_log("DISCARD-RETURN entry requested=%u would_give=%u caller=%llx",requested,given,(unsigned long long)from);
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){cand_log("DISCARD-RETURN fault=%08lx",GetExceptionCode());return requested;}
 return given;
}

/* At the game's own compare after it released a held item (A95FE9, the manual-drop site). Read only. It asks for another
 * weapon only if `selection` equals `selector` and the character's `current` slot does too; then it asks for `previous`. */
static void err_compare(uint32_t owner,uint32_t selector,uint32_t selection)
{
 if(!err_installed||err_lines>=ERR_LOG_LINES)return;
 __try{
  Reader reader={0};uintptr_t manager=0;uint32_t index=0,current=0,previous=0;unsigned read=0;
  reader.api=cand_api;reader.slot=-1;
  if(get_ptr(&reader,err_game+0x3326d20,&manager)&&lookup(&reader,manager+0xf8,owner,&index)&&index<16u)
   read=get(&reader,manager+0x53dcd4+(uintptr_t)index*0x1238,&current,4)&&get(&reader,manager+0x53dcd8+(uintptr_t)index*0x1238,&previous,4);
  err_until=CAND_NOW()+ERR_LOG_MS;++err_lines;
  cand_log("DISCARD-RETURN compare owner=%u selector=%u selection=%u read=%u current=%u previous=%u",owner,selector,selection,read,current,previous);
 }__except(EXCEPTION_EXECUTE_HANDLER){cand_log("DISCARD-RETURN compare fault=%08lx",GetExceptionCode());}
}

/* From GAME_LOADED. */
static void empty_slot_return_install(uintptr_t game,size_t size)
{
 unsigned char live[160];
 if(err_installed||!game||size<0xa96229||!cand_api->read_code)return;
 if(cand_api->read_code(game+ERR_REQUEST,live,sizeof err_entry)||memcmp(live,err_entry,sizeof err_entry)||
    cand_api->read_code(game+0xa96196,live,sizeof err_call)||memcmp(live,err_call,sizeof err_call)){
  cand_log("DISCARD-RETURN install=REFUSED site=pins stock_request_unchanged=1");return;}
 err_game=game;
 err_installed=1;
 cand_log("DISCARD-RETURN install=CHECKED");
}
#endif
