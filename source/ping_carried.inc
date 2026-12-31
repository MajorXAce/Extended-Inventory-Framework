/* Pings must not mark a utility you are carrying (EIF-PING-CARRIED-027). Built with EIF_PING_CARRIED.
 *
 * The game asks 9A8050 "is this candidate carried by this character?" at A49091, reading only its five fixed slots.
 * EIF answers yes for its own two as well. It runs only after the game has answered no.
 * Keep it to that question: my utility, still existing, still on that body. No identity or record comparisons
 * beyond those (native extension review; the same over-check broke the death drop, combined 044). */
unsigned ping_current_extra(uintptr_t manager,uint32_t owner,uint32_t candidate)
{
 static unsigned logged;
 __try{
  const InventoryMembershipRegistry* registry=cand_registry();
  if(!candidate||candidate==UINT32_MAX||!pair_owner()||cand.stopped||!registry||registry->retired||
     registry->owner.binding.owner!=owner||registry->owner.binding.manager!=manager)return 0;
  for(unsigned i=0;i<eif_pair_actor.count&&i<IMR_CAPACITY;++i){
   const PickupMemberContext* p=pair_selection.members[i].pickup;const ExtraSlotEvidence* bound;
   Reader reader={0};ExtraMemberObservation seen={0};uintptr_t wieldables=0;
   if(!p||p->runtime.extra.phase!=EXTRA_BOUND)continue;
   bound=&p->runtime.extra.evidence;
   if(bound->member.entity!=candidate)continue;
   reader.api=p->runtime.api;reader.slot=-1;
   /* The read succeeds only for the current lifetime of that entity. */
   if(!get_ptr(&reader,p->runtime.platform.game+0x3326dc0,&wieldables)||
      !extra_member_capture(extra_platform_read,&reader,bound->member.session,bound->member.registry,wieldables,
        candidate,p->runtime.platform.resource,&seen)||seen.parent!=owner)return 0;
   if(logged<8){++logged;cand_log("PING CARRIED excluded item=%u selector=%u",candidate,p->selector);}
   return 1;
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){return 0;} /* the game's own answer stands */
 return 0;
}
