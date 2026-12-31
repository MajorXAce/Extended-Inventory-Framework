/* Native role-3 group replacement. Native keeps admission, release, attach and cleanup; EIF names the victim,
 * observes what the release did and keeps the support cell. Dormant unless frames.native_replacement is set.
 * Seams, in the order one pickup reaches them (the emitted patches for the last three are NOT installed here):
 *   ngr_frame_note    before the pickup frame goes busy: departure note on the victim, reads only
 *   ngr_victim        9AE0F9, stock "mov edi,[r9+8]": the operand native will look up and release
 *   ngr_released      entry of 9AA290 from 9AE215: departure receipt, successor, claim for the incoming item
 *   ngr_keep_support  9AA491, stock "mov [rcx+8],esi": 1 means skip that store
 * No seam refuses a pickup, retries a release or records a departure that was not observed. */
static inline PickupFrameChoice* ngr_frame(PickupFrameContexts* p)
{
 if(!p||!p->native_replacement||GetCurrentThreadId()!=p->thread||npa_top.guard!=&p->admission||
    npa_top.slot>=NPA_CAPACITY||!p->frames[npa_top.slot].used||!p->frames[npa_top.slot].bridge)return NULL;
 return &p->frames[npa_top.slot];
}
/* Deferred switch. Stock puts a swapped item in the hands from the pickup handler: 97CA3F decides (local player,
 * and the switch preference, or nothing selected, or the selected slot is the picked one) and stores a flag that
 * only 97CB62 reads. With the flag set the handler calls A93E90 with the picked role, 3, then A951D0, then places
 * the item on the player (97CC33). A claimed utility goes to its own selector, which EIF can register only after
 * the whole handler returns, so none of that can run for it: the support weapon would come out and the item would
 * be placed without a switch to it. EIF never sets the flag. It clears it, which is the game's own path with the
 * preference off, and afterwards makes the same decision for the utility's selector and draws it once when the new
 * member is registered. If the member is registered but that draw cannot happen (too late, or refused), the role 3
 * switch the game skipped is made once. Without a registered member it is not: leaving a slot whose new item EIF
 * does not hold refuses the helper and stops the provider.
 * The frame's role stays 3: BF0950 sends it to peers.
 * Releasing a held item does not leave the hands reading empty (live 037). What they hold is read after the handler
 * returns, and only that value or an empty hand lets the draw run. */
enum {NGR_WIELD_MS=1000};
static struct {
 uint32_t selector,incoming,selection,held,empty;int armed,noted,native_would_switch;
 uint64_t record,epoch,deadline;EntityInstance owner;DWORD thread;const AsrConfig* actor;
} ngr_wield;
static uint32_t ngr_reselect; /* set only around that one draw: its selector is already current and the hands are empty */

/* The local actor's hands now, through the same guarded reader as the pickup. Returns 0 if it cannot be read. */
static int ngr_hands(uint32_t* held,uint32_t* recent,uint32_t* weapon)
{
 AsrConfig config;AsrCapture now={0};AsrAccounting used={0};
 *held=0;if(recent)*recent=0;if(weapon)*weapon=0;
 if(!ngr_wield.actor)return 0;
 config=*ngr_wield.actor;config.requested=0;
 if(!asr_capture(&config,&now,&used))return 0;
 /* The game's own return history (record +8 recent, +C weapon), for the log only. */
 if(recent)*recent=u32at(now.action.row+8);if(weapon)*weapon=u32at(now.action.row+12);
 *held=now.inventory.held;return 1;
}
/* Hands that have not moved since the handler: the same item, or nothing (the value the game's release writes). */
static int ngr_wield_same(uint32_t held)
{return !held||held==UINT32_MAX||held==ngr_wield.empty||held==ngr_wield.held;}

static void ngr_wield_drop(const char* reason)
{
 if(ngr_wield.noted){uint32_t held=0,recent=0,weapon=0;const int read=ngr_hands(&held,&recent,&weapon);
  cand_log("NATIVE-REPLACE wield dropped selector=%u reason=%s noted_held=%u held=%u read=%d recent=%u weapon=%u",
   ngr_wield.selector,reason,ngr_wield.held,held,read,recent,weapon);}
 ngr_wield.armed=ngr_wield.noted=0;
}

static void ngr_wield_arm(PickupFrameContexts* p,const PickupFrameChoice* c,const DpPickupCallFrame* bridge,uint32_t selector)
{
 const uint64_t parent=nps_owned_assignment_parent(bridge); /* the handler's frame at its 9AE030 call */
 unsigned char code[sizeof r019_after_pickup];unsigned flag=0,preference=0,armed=0,cleared=0;uint32_t role=0,place=0;
 ngr_wield_drop("superseded");
 if(!parent||!cand_api->read_code||
    cand_api->read_code(cand_session.runtime.platform.game+0x97cb62,code,sizeof code)||
    memcmp(code,r019_after_pickup,sizeof code)){
  cand_log("NATIVE-REPLACE wield unavailable selector=%u",selector);return;
 }
 __try{
  const uint64_t user=*(const uint64_t*)(uintptr_t)(parent+0x80);
  const uint64_t options=*(const uint64_t*)(uintptr_t)(user+0x14028);
  preference=*(const unsigned char*)(uintptr_t)(options+0xf7);
  role=*(const uint32_t*)(uintptr_t)(parent+0x50);
  flag=*(volatile const unsigned char*)(uintptr_t)(parent+0x54);
  if(role==3&&flag<=1){
   /* With the preference on or nothing selected the game's own flag must agree (it also tests for the local
    * player). With the preference off the utility's selector itself has to be the selected one. */
   armed=(preference||!c->raw.selected)?flag==1:c->raw.selected==selector;
   /* Also with the support weapon out: its role 3 switch changes nothing, but the placement would still run. */
   if(flag){*(volatile unsigned char*)(uintptr_t)(parent+0x54)=0;cleared=1;}
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){cand_log("NATIVE-REPLACE wield fault=handler_frame");return;}
 __try{ /* log only: the offset the placement step tests on the pickup component ([rbp-78h]) */
  const uint64_t component=*(const uint64_t*)(uintptr_t)(parent+0x88);
  place=*(const uint32_t*)(uintptr_t)(component+0xe4);
 }__except(EXCEPTION_EXECUTE_HANDLER){place=UINT32_MAX;}
 if(armed){
  ngr_wield.selector=selector;ngr_wield.incoming=(uint32_t)bridge->member;ngr_wield.thread=GetCurrentThreadId();
  ngr_wield.actor=&p->raw;
  ngr_wield.native_would_switch=preference||!c->raw.selected;
  ngr_wield.armed=1;
 }
 cand_log("NATIVE-REPLACE wield selector=%u selected=%u role=%u flag=%u preference=%u switch=%u cleared=%u place=%u",
  selector,c->raw.selected,role,flag,preference,armed,cleared,place);
}

/* A pickup EIF has just claimed into a free position. Native receives role 0, but the handler still holds 3. */
static void ngr_wield_free(PickupFrameContexts* p,const DpPickupCallFrame* bridge)
{
 const PickupFrameChoice* c;
 if(!p||!p->native_replacement)return;
 c=pfc_inner_choice(p,bridge);
 if(c&&!c->deferred)ngr_wield_arm(p,c,bridge,c->member->selector);
}

/* The handler has returned: the release and everything it does after the flag test is over. */
static void ngr_wield_note(void)
{
 uint32_t recent=0,weapon=0;int read;
 if(!ngr_wield.armed||ngr_wield.thread!=GetCurrentThreadId())return;
 ngr_wield.armed=0;
 if(!cand_read_selector(NULL,cand_registry()->owner.binding.row,&ngr_wield.selection)){
  /* Without the selection there is no safe draw. The item stays stowed, as with the preference off. */
  cand_log("NATIVE-REPLACE wield dropped selector=%u reason=selection_unreadable",ngr_wield.selector);return;
 }
 ngr_wield.record=pair_selection.record;ngr_wield.epoch=pair_selection.epoch;
 ngr_wield.owner=cand_registry()->owner.instance;
 ngr_wield.deadline=CAND_NOW()+NGR_WIELD_MS;ngr_wield.noted=1;
 read=ngr_hands(&ngr_wield.held,&recent,&weapon); /* unread means only empty hands will do */
 if(cand_api->read(cand_session.runtime.platform.game+0x3483c34,&ngr_wield.empty,4))ngr_wield.empty=0; /* "no entity" */
 cand_log("NATIVE-REPLACE wield noted selector=%u incoming=%u selection=%u held=%u read=%d empty=%u recent=%u weapon=%u",
  ngr_wield.selector,ngr_wield.incoming,ngr_wield.selection,ngr_wield.held,read,ngr_wield.empty,recent,weapon);
}

/* Read by the draw preflight. */
static int ngr_wield_reselect(uint32_t selector,uint32_t held)
{return selector==ngr_reselect&&ngr_wield_same(held);}

/* The call the handler would have made. Only for a pickup that would have switched before this feature too. */
static void ngr_wield_fallback(const char* reason)
{
 const uintptr_t record=(uintptr_t)ngr_wield.record;
 ngr_wield.noted=0;
 if(!ngr_wield.native_would_switch||
    !cand_native_pin(cand_session.runtime.platform.game+0xa93e90,extra_state_pin,sizeof extra_state_pin)){
  cand_log("NATIVE-REPLACE wield ended selector=%u reason=%s native_switch=0",ngr_wield.selector,reason);return;
 }
 cand_log("NATIVE-REPLACE wield ended selector=%u reason=%s native_switch=1",ngr_wield.selector,reason);
 pair_enter_equip((void*)record,3);
}

/* Owner tick, after registration. At most one draw; nothing here is repeated. */
static void ngr_wield_tick(void)
{
 PairSelectionMember* member;ExtraPlatformCapture cap={0};uint32_t selected=0;int drawn;
 if(!ngr_wield.noted||ngr_wield.thread!=GetCurrentThreadId())return;
 if(cand.stopped||!pair_identity()||!pair_session_current()||pair_selection.record!=ngr_wield.record||
    pair_selection.epoch!=ngr_wield.epoch||
    !entity_instance_same_lifetime(&cand_registry()->owner.instance,&ngr_wield.owner)){ngr_wield_drop("session");return;}
 if(!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selected)||selected!=ngr_wield.selection){
  ngr_wield_drop("selection");return;
 }
 member=pair_selector(ngr_wield.selector);
 if(member&&member->pickup->operation.evidence.member.entity!=ngr_wield.incoming){ngr_wield_drop("item");return;}
 if(!member||!pair_capture(member,&cap)){
  if(CAND_NOW()>=ngr_wield.deadline)ngr_wield_drop("not_registered"); /* no native call: see above */
  return;
 }
 if(!ngr_wield_same(cap.inventory.held)){ngr_wield_drop("hands");return;}
 if(CAND_NOW()>=ngr_wield.deadline){ngr_wield_fallback("late");return;}
 /* With no utility carried before this pickup, selection support is off until nsx_tick sees the new member, which
  * runs later in this same tick. The draw would be refused, so wait for the next tick; the deadline above still ends it. */
 if((!nsx.bound||!InterlockedCompareExchange(&nsx.enabled,0,0))&&!InterlockedCompareExchange(&nsx.blocked,0,0))return;
 ngr_reselect=ngr_wield.selector;
 __try{drawn=pair_equip_current(ngr_wield.selector);}__finally{ngr_reselect=0;}
 if(!drawn){ngr_wield_fallback("draw_refused");return;}
 ngr_wield.noted=0;
 cand_log("NATIVE-REPLACE wield drawn selector=%u incoming=%u held=%u",ngr_wield.selector,ngr_wield.incoming,cap.inventory.held);
}

/* The departure capture is refused once the frame is busy, so it has to be taken here. */
static void ngr_frame_note(PickupFrameContexts* p,const NpiFrame* frame)
{
 PickupMemberContext* victim;
 uint32_t set;
 if(!p||!p->native_replacement||!p->policy||p->busy||GetCurrentThreadId()!=p->thread)return;
 psh_replacement.used=0;ngr_wield.armed=0;
 set=pfq_all(p->policy);
 if(p->policy->slots){
  /* Slots can form separate sets, so the victim depends on what is being picked up. Nothing to read while all are free. */
  PickupRawObservation raw;AsrAccounting accounting;unsigned i,occupied=0;
  for(i=0;i<p->policy->positions;++i)occupied|=p->members[i].runtime.extra.phase!=EXTRA_EMPTY;
  if(!occupied||!pickup_raw_observe(&p->raw,frame,&raw,&accounting))return;
  set=pfq_set(p->policy,raw.resource,raw.family);
 }
 if(!set||pfq_free_in(p,set)||!(victim=pfq_full_victim_in(p,set)))return;
 (void)psh_replacement_note(&pair_selection.members[victim-p->members]);
}
static void ngr_frame_leave(PickupFrameContexts* p,unsigned completed)
{
 if(!p||!p->native_replacement||p->busy||GetCurrentThreadId()!=p->thread)return;
 if(completed&&!cand.stopped)ngr_wield_note();
 psh_replacement.used=0;ngr_wield.armed=0;
}

/* Returns the operand for the stock lookup. Anything unqualified returns the stock support key. */
static uint32_t ngr_victim(PickupFrameContexts* p,uint64_t manager,uint64_t row,uint32_t owner,uint32_t role,
                           uint32_t incoming,uint32_t stock)
{
 PickupFrameChoice* c=ngr_frame(p);InventoryNativeSelectedRow native={0};InventoryMemberResult found={0};
 PickupMemberContext* slot;
 if(!c||!pfc_choice(p,c->frame)||!c->deferred||c->native_victim||role!=3||c->bridge->original_role!=role||
    c->bridge->manager!=manager||c->bridge->actor!=owner||c->bridge->member!=incoming)return stock;
 slot=c->member;
 native.session=p->registry->session;native.manager=manager;native.row=row;native.owner=owner;
 native.selector=slot->selector;native.thread=p->thread;
 if(!psh_replacement.used||psh_replacement.member!=&pair_selection.members[slot-p->members]||
    !imr_handle_equal(psh_replacement.handle,slot->registered)||pfc_target(p,slot->registered)!=slot||
    inventory_native_selected_lookup(p->registry,&native,&slot->registered,&found)!=IMR_MEMBER||
    found.member!=psh_replacement.entity||found.member==incoming){
  cand_log("NATIVE-REPLACE stock_operand selector=%u incoming=%u support=%u",slot->selector,incoming,stock);
  return stock;
 }
 c->native_victim=found.member;
 cand_log("NATIVE-REPLACE victim=%u selector=%u incoming=%u support=%u",found.member,slot->selector,incoming,stock);
 return found.member;
}

/* Native has returned from its release (or skipped it) and has not attached yet. proved is the caller's
 * qualification that this is the assignment call of the recorded bridge frame. */
static void ngr_released(PickupFrameContexts* p,uint32_t owner,uint32_t incoming,uint32_t role,unsigned proved)
{
 PickupFrameChoice* c=ngr_frame(p);PshDeparture victim;unsigned index,retired=0,route=0;int prepared=0;
 if(!c||!c->native_victim||c->native_released||role!=3||c->bridge->actor!=owner||c->bridge->member!=incoming)return;
 c->native_released=1;
 victim=psh_replacement;index=(unsigned)(c->member-p->members);
 if(proved&&psh_replacement_retire()){
  retired=1;
  prepared=pfc_successor_current(p);
  if(prepared){NpaTicket t={0};
   if(npa_enter(&p->admission,&t,NPA_CALLBACK)){
    __try{route=pfc_inner_before(p,c->bridge);}__finally{(void)npa_leave(&t);}
   }
   /* The role already went to native as 3. route only tells the matching inner_after that EIF claimed it. */
   if(route==1){((DpPickupCallFrame*)c->bridge)->route=1;ngr_wield_arm(p,c,c->bridge,c->member->selector);}
  }
 }else if(victim.used&&index<IMR_CAPACITY&&!psh_departures[index].used){
  /* No receipt now. The ordinary owner tick reads again: an attached member keeps its registration,
   * a departed one (switch pending, late detach) is retired there. */
  psh_replacement.used=0;psh_departures[index]=victim;
 }
 cand_log("NATIVE-REPLACE released victim=%u proved=%u retired=%u prepared=%d claimed=%u",
  c->native_victim,proved,retired,prepared,route);
}

/* Tied to the substitution, not to the outcome: once native was given the victim, row+8 still holds the
 * support weapon and writing the incoming key there would orphan it. Uses the frozen frame on purpose. */
static int ngr_keep_support(PickupFrameContexts* p,uint64_t manager,uint32_t incoming)
{
 PickupFrameChoice* c=ngr_frame(p);
 return c&&c->native_victim&&c->bridge->manager==manager&&c->bridge->member==incoming;
}
