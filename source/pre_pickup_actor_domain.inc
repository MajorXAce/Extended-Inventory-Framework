#if defined(EIF_SPLIT_PROVIDER)
/* EIF provider build: claim registry only. No USS header, definitions, policy or key map is compiled here. */
#include "split_owner.h"
#elif defined(EIF_PRIVATE_CLAIM_TRIAL)
#include "eif_claim_trial_profile.h"
#endif
/* Private supplied-storage actor lifetime. No allocator, native lanes or effects.
 * Storage is caller-owned/process-long; closure never reclaims callbacks. */
#if !defined(EIF_FRAME_CONTEXT_PREPARATION) || !defined(USS_PRESENTATION_LIFECYCLE)
#error actor domain requires frame contexts and the canonical membership registry
#endif
enum EifActorObservation {EAO_OK=0,EAO_UNAVAILABLE,EAO_INCOMPLETE,EAO_INVALID,EAO_EXCEPTION,EAO_PARTIAL_INIT
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
,EAO_GRAPH_ABSENT,EAO_JOINED_AVATAR_PENDING
#ifdef EIF_JOINED_DEPARTURE_REATTACH
,EAO_JOINED_AVATAR_DEPARTURE
#endif
#endif
};
enum EifActorObservationStage {EAOS_SOURCE=1,EAOS_ACTION,EAOS_ACTOR,EAOS_FINAL,EAOS_INIT};
#ifdef EIF_163_PAIR_PICKUP
/* Consumer policy, copied at startup. Labels are resident strings owned by the profile. */
typedef struct EifSlotControls { unsigned key; const char* label; } EifSlotControls;
#endif
typedef struct EifActorStorage {
#ifdef EIF_RESIDENT_SELECTION_HANDOFF
 struct ErsService* selection_service;
#endif
 PickupFrameContexts frames;PickupMemberContext* members;unsigned count;
 uint64_t resources[IMR_CAPACITY];uint32_t selectors[IMR_CAPACITY];
#ifdef EIF_163_PAIR_PICKUP
 EifSlotControls controls[IMR_CAPACITY];
#endif
#ifdef EIF_MANUAL_WAIT_DIAGNOSTICS
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
 unsigned graph_first,graph_branch,graph_lookup,graph_samples,graph_pass,graph_local,graph_avatar,graph_key,graph_index;
#endif
 unsigned diagnostic_game_state; /* Last existing actor-owner state sample, not an extra SDK read. */
#endif
 unsigned thread,attempted,published,closed,busy,observations;AsrConfig raw;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 unsigned joined_departure;
#endif
 const HfApi* api;HfMod* mod;HfApi source;HfSession session;uint64_t self_peer;
 unsigned source_witness,last_observation,last_stage,last_read_refusals,last_calls,last_bytes;
 uint64_t witness_epoch;const char* last_failure;
 /* EIF-SAMPLES-029 receipt (never a decision input): the FIRST reason eif_actor_close ran, captured before anything is cleared. close_detail is a bit mask of the
  * failing terms of that reason (see eif_actor_close_note callers); close_observation/stage/failure copy last_* at that moment. */
 unsigned close_reason,close_observation,close_stage,close_detail,close_count,close_game_state;const char* close_failure;
 int (*read_source)(uintptr_t,void*,size_t);
} EifActorStorage;
static EifActorStorage* eif_actor_storage;
#ifdef EIF_SPLIT_PROVIDER
static int eif_slots_close(EifActorStorage* s);
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
static EifActorStorage eif_pair_actor_boot, eif_pair_actor_spare;
static PickupMemberContext eif_pair_spare_members[IMR_CAPACITY];
#define eif_pair_actor (*(eif_actor_storage?eif_actor_storage:&eif_pair_actor_boot))
static int eif_pair_storage_idle(const InventoryMembershipRegistry*);
static int eif_pair_release_owner(const InventoryMembershipRegistry*);
static int eif_pair_retire_readers(const InventoryMembershipRegistry*,const InventoryMembershipRegistry*);
static int split_provider_claims_idle(const InventoryMembershipRegistry*);
static void pair_hud_lease_revoke(void);
#endif
#ifdef EIF_JOINED_DEPARTURE_REATTACH
static int eif_successor_armed(void);
static int eif_old_member_failed(const EifActorStorage* owner)
{
 for(unsigned i=0;i<owner->count;++i){
  const PickupMemberContext* member=&owner->members[i];
  if(member->callbacks.poisoned||member->entry.interrupted||member->ledger.uncertain||
     member->runtime.retired||member->runtime.adapter.transaction.phase==DP_TERMINAL)return 1;
 }
 return 0;
}
#endif

static int eif_actor_requested(void){return eif_actor_storage!=NULL;}
/* Supply only before loader initialization. It is not an allocation/capacity policy. */
static int eif_actor_supply(EifActorStorage* storage,PickupMemberContext* members,unsigned count,
 const uint64_t* resources,const uint32_t* selectors)
{
 unsigned i,j;if(eif_actor_storage||cand_init_attempted||!storage||storage->attempted||storage->thread||storage->members||
 !members||!count||count>IMR_CAPACITY||!resources||!selectors)return 0;
 for(i=0;i<count;++i){if(!resources[i]||selectors[i]<IMR_FIRST_EXTRA_SELECTOR||selectors[i]==UINT32_MAX||members[i].runtime.api)return 0;
  for(j=0;j<i;++j)if(resources[i]==resources[j]||selectors[i]==selectors[j])return 0;}
 storage->members=members;storage->count=count;
 for(i=0;i<count;++i){storage->resources[i]=resources[i];storage->selectors[i]=selectors[i];}
 eif_actor_storage=storage;return 1;
}
static int eif_actor_source_current(const EifActorStorage* s)
{
 size_t bytes;if(!s||s->api!=cand_api||s->mod!=cand_mod||!cand_api)return 0;
 bytes=cand_api->size<sizeof s->source?cand_api->size:sizeof s->source;
 return bytes>=offsetof(HfApi,read_code)+sizeof cand_api->read_code&&!memcmp(&s->source,cand_api,bytes);
}
/* Status-bearing observation. No loop or member mutation. A failed SDK read
 * is unknown, never proof that an actor disappeared. Only the owner decides
 * whether this status precedes all owned initialization. */
static unsigned eif_actor_observe(AsrConfig* config,AsrCapture* packet,HfSession* metadata)
{
 EifActorStorage* s=eif_actor_storage;Reader reads={0};HfSession before={0},after={0};
 UssActionState action;AsrConfig c={0};AsrAccounting accounting={0};unsigned outcome=EAO_INCOMPLETE;
 const ExtraPlatformReader* p=&cand_session.runtime.platform;size_t gs=0,es=0;const char* build;
 s->last_stage=EAOS_SOURCE;s->last_read_refusals=s->last_calls=s->last_bytes=0;s->last_failure="SOURCE";
#if defined(EIF_TYPED_PREOWNERSHIP_GRAPH)&&defined(EIF_MANUAL_WAIT_DIAGNOSTICS)
 s->graph_branch=s->graph_lookup=s->graph_samples=s->graph_pass=s->graph_local=s->graph_avatar=s->graph_key=0;s->graph_index=UINT32_MAX;
#endif
 if(!config||!packet||!metadata||!dpr_owner(&cand_session.runtime)||!cand_api||!uss_sdk_compatible(cand_api)||
 !cand_api->read||!cand_api->session||!cand_api->module_base||!cand_api->build_id||
 p->api!=cand_api||p->mod!=cand_mod||!p->epoch||p->epoch!=cand_session.epoch_cell)return EAO_INVALID;
 /* Cache only the established SDK/session source witness before reading the
  * actor. No actor identity/healthy state or registry is invented here. */
 cand_api->session(cand_mod,&before);
 if(!s->source_witness){
  s->api=cand_api;s->mod=cand_mod;s->session=before;s->witness_epoch=p->epoch;
  memcpy(&s->source,cand_api,cand_api->size<sizeof s->source?cand_api->size:sizeof s->source);s->source_witness=1;
 }
 if(!eif_actor_source_current(s)||s->witness_epoch!=p->epoch)return EAO_INVALID;
 build=cand_api->build_id();if(!build||strcmp(build,"25480438")||
 cand_api->module_base("game.dll",&gs)!=p->game||gs!=p->game_size||
 cand_api->module_base("helldivers2.exe",&es)!=p->exe||es!=p->exe_size)return EAO_INVALID;
 s->last_stage=EAOS_ACTION;
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
 reads.check_joined_avatar=before.role==HF_SESSION_JOINER;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 if(s->published&&s->self_peer&&(s->joined_departure||s->session.role==HF_SESSION_JOINER)&&
    before.role<=HF_SESSION_JOINER&&asr_session_equal(&before,&before)&&eif_successor_armed()){
  reads.check_joined_avatar=1;
  reads.departure_peer=s->self_peer;
  }
#endif
#endif
 action=action_state_sample(cand_api,cand_mod,&reads);
 s->last_calls=reads.calls;s->last_bytes=reads.bytes;s->last_read_refusals=reads.read_refusals;s->last_failure=reads.failure;
#if defined(EIF_TYPED_PREOWNERSHIP_GRAPH)&&defined(EIF_MANUAL_WAIT_DIAGNOSTICS)
 s->graph_branch=reads.graph_branch;s->graph_lookup=reads.graph_lookup;s->graph_samples=reads.graph_samples;s->graph_pass=reads.pass;
 s->graph_local=reads.graph_local;s->graph_avatar=reads.graph_avatar;s->graph_key=reads.graph_key;s->graph_index=reads.graph_index;
 if(!s->graph_first&&reads.graph_branch)s->graph_first=reads.graph_branch;
#endif
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 if(reads.joined_avatar==JOINED_AVATAR_DEPARTURE){
  outcome=EAO_JOINED_AVATAR_DEPARTURE;
  goto done;
 }
 if(s->joined_departure&&(reads.read_refusals||
    (reads.failure&&(!strcmp(reads.failure,"MODULE_PINS")||!strcmp(reads.failure,"AVATAR_RECORD_LAYOUT")||
                    !strcmp(reads.failure,"AVATAR_RECORD_LAYOUT_CHANGED")||!strcmp(reads.failure,"READ_BOUNDS"))))){
  outcome=EAO_INVALID;
  goto done;
 }
#endif
 if(!action.valid){
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
  if(reads.joined_avatar!=JOINED_AVATAR_ORDINARY){
   outcome=reads.joined_avatar==JOINED_AVATAR_PENDING?EAO_JOINED_AVATAR_PENDING:EAO_INVALID;
   goto done;
  }
#endif
  if(reads.read_refusals)outcome=EAO_UNAVAILABLE;
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
  /* A well-formed map's EMPTY bucket is absence, not successful inventory.
   * Only the first graph of the first inventory sample is eligible; later
   * disappearance is incoherence. Owner policy also requires zero init. */
  else if(reads.failure&&!strcmp(reads.failure,"GRAPH_IDENTITY")&&reads.graph_branch==20&&reads.graph_lookup==2&&reads.graph_samples==1&&reads.pass==1)outcome=EAO_GRAPH_ABSENT;
#endif
  else if((reads.pin_cause&&strcmp(reads.pin_cause,"READ"))||
   (reads.failure&&(!strcmp(reads.failure,"API_CONTRACT")||!strcmp(reads.failure,"BUILD_CONTRACT")||
    !strcmp(reads.failure,"ACTION_PIN"))))outcome=EAO_INVALID;
  /* ACTION_CONTEXT_CHANGED and SESSION_ROLE (joined to a friend) stay INCOMPLETE: read again next tick. The checks at done: still catch a real module or build change. */
  goto done;
 }
 if(action.game_base!=p->game||action.game_size!=p->game_size){outcome=EAO_INVALID;goto done;}
 if(reads.calls>=2165||reads.bytes>=20000)goto done;
 c.api=cand_api;c.mod=cand_mod;c.game=p->game;c.game_size=p->game_size;c.exe=p->exe;c.exe_size=p->exe_size;
 c.epoch_cell=&cand_session.epoch_cell;c.epoch=p->epoch;c.actor=action.avatar;
 c.inventory_manager=action.inventory.roots[2];c.record=action.record;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 if(s->joined_departure){c.reattach_peer=s->self_peer;c.reattach_key=action.inventory.local_unit;}
#endif
 c.max_calls=2165-reads.calls;c.max_bytes=20000-reads.bytes;s->last_stage=EAOS_ACTOR;
 if(!asr_capture(&c,packet,&accounting)){outcome=accounting.read_refusals?EAO_UNAVAILABLE:EAO_INCOMPLETE;}
 else outcome=EAO_OK;
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 if(c.reattach_peer&&outcome!=EAO_OK&&(accounting.read_refusals||
    (accounting.failure&&(!strcmp(accounting.failure,"REJOIN_ROSTER")||!strcmp(accounting.failure,"REJOIN_SELF")))))
  outcome=EAO_INVALID;
#endif
 s->last_calls+=accounting.calls;s->last_bytes+=accounting.bytes;s->last_read_refusals+=accounting.read_refusals;s->last_failure=accounting.failure;
done:
 cand_api->session(cand_mod,&after);build=cand_api->build_id();
 /* A known source/epoch change takes precedence over unknown reads. */
 if(!eif_actor_source_current(s)||p->epoch!=s->witness_epoch||cand_session.epoch_cell!=s->witness_epoch||
    !build||strcmp(build,"25480438")||
    cand_api->module_base("game.dll",&gs)!=p->game||gs!=p->game_size||
    cand_api->module_base("helldivers2.exe",&es)!=p->exe||es!=p->exe_size){s->last_stage=EAOS_FINAL;return EAO_INVALID;}
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
 if(outcome==EAO_JOINED_AVATAR_PENDING &&
    (!asr_session_equal(&before,&after)||cand_api->game_state(cand_mod)!=HF_STATE_MISSION)){
  s->last_failure="JOINED_AVATAR_CONTEXT";return EAO_INVALID;
 }
#endif
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 if(outcome==EAO_JOINED_AVATAR_DEPARTURE)
  return after.role<=HF_SESSION_JOINER&&asr_session_equal(&after,&after)?outcome:EAO_INVALID;
#endif
 /* HellForge moves solo<->host as friends join and leave. A read that straddles the change is only incomplete. */
 if(outcome!=EAO_INVALID&&!asr_session_equal(&before,&after)){s->last_failure="SESSION_CHANGED";return EAO_INCOMPLETE;}
 if(outcome==EAO_OK){*config=c;*metadata=after;}
 return outcome;
}
static int eif_actor_unstarted(const EifActorStorage* s)
{
 unsigned i;if(!s||s->attempted||s->published||s->thread||s->frames.thread||s->frames.busy||
    cand_inventory_domain.thread||cand_registry()->thread||hpc.prepared)return 0;
 for(i=0;i<s->count;++i)if(s->members[i].runtime.api||s->members[i].owner||s->members[i].operation.state)return 0;
 return 1;
}
static int eif_actor_reuse(const BoundSnapshot* actor)
{
 EifActorStorage* s=eif_actor_storage;InventoryMembershipRegistry* r=cand_registry();
 return s&&s->published&&!s->closed&&!s->busy&&eif_actor_source_current(s)&&s->thread==GetCurrentThreadId()&&actor&&!r->retired&&
 r->thread==s->thread&&r->session==cand_session.epoch_cell&&s->raw.epoch==r->session&&
 entity_instance_same_lifetime(&r->owner.instance,&actor->instance)&&snapshot_binding_equal(&r->owner.binding,&actor->binding);
}
#ifdef EIF_SPLIT_PROVIDER
static inline int split_provider_init_claims(PickupFrameContexts*,const HfApi*,HfMod*,uint64_t);
static inline void split_provider_publish_owner(void);
static inline void split_provider_owner_closed(void);
#if defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
static void ewd_publish(void);
static void ewd_take_request(void);
#endif
#endif
/* 1 stopped/retired  2 game state not MISSION  3 published frames/ancestry mismatch (detail bits)  4 observation or lifetime check false (detail bits)  5 exit without valid (SEH/other). */
static void eif_actor_close_note(EifActorStorage* s,unsigned reason,unsigned detail)
{
 /* EIF-SAMPLES-030: record ONLY when the following eif_actor_close can actually close (same guards). The 029 build recorded every early tick before the actor thread existed,
  * so it retained the startup game state (SPLASH) as if it were the close reason. */
 if(!s||s->closed||!s->thread||s->thread!=GetCurrentThreadId())return;
 ++s->close_count;
 s->close_game_state=cand_api?(unsigned)cand_api->game_state(cand_mod):0u;   /* sampled now, for every reason */
 if(s->close_reason)return;
 s->close_reason=reason;s->close_detail=detail;s->close_observation=s->last_observation;s->close_stage=s->last_stage;s->close_failure=s->last_failure;
}
static void eif_actor_close(void)
{
#ifdef EIF_SPLIT_PROVIDER
 split_provider_owner_closed(); /* first statement: the consumer port stops answering before anything else closes */
#endif
#ifdef EIF_RESIDENT_LIVE_VIEWS
 if(eif_actor_storage&&eif_actor_storage->selection_service)erv_actor_close(eif_actor_storage->selection_service);
#endif
 EifActorStorage* s=eif_actor_storage;if(!s||!s->thread||s->thread!=GetCurrentThreadId())return;
#if defined(EIF_163_PAIR_PICKUP) && !UPR_HUD_DRAW
 __try {utility_wheel_withdraw();}
 __finally {
#endif
 s->closed=1;if(s->frames.admission.thread)(void)npa_close(&s->frames.admission);
 if(hpc.prepared)(void)npa_close(&hpc.platform.admission);
 if(cand_registry()->thread==s->thread)(void)imr_retire(cand_registry(),s->thread);
#if defined(EIF_163_PAIR_PICKUP) && !UPR_HUD_DRAW
 }
#endif
 /* Contexts, handles, ledgers and callback references remain resident. */
}
#ifdef EIF_163_PAIR_PICKUP
static void ael_pickup_registered(const EifActorStorage*,unsigned);
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
static int eif_owner_prepare(EifActorStorage* s,const AsrConfig* raw,InventoryMembershipRegistry* registry)
{
 unsigned i;
 for(i=0;i<s->count;++i){PickupMemberContext* c=&s->members[i];ExtraPlatformReader p=cand_session.runtime.platform;
    p.resource=s->resources[i];p.extra_selector=s->selectors[i];
    if(!dpr_init(&c->runtime,&p,&cand_session.runtime.policy,cand_session.runtime.expected_return,i+1))return 0;
    if(!extra_slot_configure(&c->runtime.extra,s->selectors[i]))return 0;
    dpr_tick(cand_mod,0,&c->runtime);c->entry.thread=s->thread;c->lifetime=i+1;c->selector=s->selectors[i];
   }
   if(i!=s->count||!pfc_init(&s->frames,raw,registry,s->members,s->count,
      (NpcOps){&hpc.platform,hpc_shared_pickup_context,npp_ancestry},0x218,cand_session.runtime.expected_return))return 0;
 for(i=0;i<s->count;++i)if(!dpr_arm(&s->members[i].runtime))return 0;
 return 1;
}
static int eif_owner_same_sample(const AsrConfig* raw,const AsrCapture* actor,const HfSession* session,
 const AsrConfig* after,const AsrCapture* checked,const HfSession* confirmed)
{
 return raw->game==after->game&&raw->game_size==after->game_size&&raw->exe==after->exe&&raw->exe_size==after->exe_size&&
    raw->epoch==after->epoch&&raw->actor==after->actor&&raw->record==after->record&&
    raw->inventory_manager==after->inventory_manager&&actor->self_peer==checked->self_peer&&
    asr_session_equal(session,confirmed)&&entity_instance_same_lifetime(&actor->actor.instance,&checked->actor.instance)&&
    snapshot_binding_equal(&actor->actor.binding,&checked->actor.binding);
}
/* One line per change of reason: without it, a body EIF does not take over looks like stock play in the log. */
static const char* eif_takeover_reason;
static int eif_takeover_refused(int result,const char* reason)
{
 if(reason!=eif_takeover_reason){eif_takeover_reason=reason;
  cand_log("OWNER new body not taken over reason=%s %s history_failed=%u",reason,result<0?"closed":"will_retry",hic.failed);}
 return result;
}
static int eif_owner_replace(EifActorStorage* prior,const AsrConfig* raw,const AsrCapture* actor,const HfSession* session)
{
 EifActorStorage* next=prior==&eif_pair_actor_boot?&eif_pair_actor_spare:&eif_pair_actor_boot;
 PickupMemberContext* members=next==&eif_pair_actor_spare?eif_pair_spare_members:next->members;
 InventoryMembershipRegistry* old=cand_registry();
 InventoryMembershipRegistry* fresh=old==&cand_inventory_registry?&cand_inventory_successor:&cand_inventory_registry;
 AsrConfig after;AsrCapture confirmed;HfSession metadata;
 if(!members||!eif_pair_storage_idle(fresh)||!split_provider_claims_idle(old)||
    !split_provider_claims_idle(fresh)||prior->frames.admission.lost||
    hpc.platform.admission.lost||hpc.platform.callbacks.poisoned)return eif_takeover_refused(0,"pickup_state_busy");
 for(unsigned i=0;i<NPA_CAPACITY;++i)
  if(hpc.platform.admission.borrows[i].used||prior->frames.admission.borrows[i].used)return eif_takeover_refused(0,"pickup_in_flight");
 for(unsigned i=0;i<prior->count;++i)
  if(prior->members[i].callbacks.poisoned||prior->members[i].entry.interrupted||prior->members[i].ledger.uncertain||
     prior->members[i].runtime.retired||prior->members[i].runtime.adapter.transaction.phase==DP_TERMINAL)return eif_takeover_refused(-1,"old_member_failed");
 memset(members,0,sizeof(*members)*prior->count);
 memset(next,0,sizeof(*next));
 next->members=members;next->count=prior->count;next->thread=prior->thread;next->attempted=1;
 memcpy(next->resources,prior->resources,sizeof next->resources);
 memcpy(next->selectors,prior->selectors,sizeof next->selectors);
 memcpy(next->controls,prior->controls,sizeof next->controls);
 next->api=prior->api;next->mod=prior->mod;next->source=prior->source;
 next->source_witness=prior->source_witness;next->witness_epoch=prior->witness_epoch;
 next->read_source=prior->read_source;next->raw=*raw;next->session=*session;next->self_peer=actor->self_peer;
 for(unsigned i=0;i<prior->count;++i)members[i].successor_drained=prior->members[i].successor_drained;
 if(!imr_init(fresh,&cand_inventory_domain,&actor->actor)||!eif_owner_prepare(next,raw,fresh))return eif_takeover_refused(-1,"prepare");
#ifdef EIF_JOINED_DEPARTURE_REATTACH
 const unsigned observed=eif_actor_observe(&after,&confirmed,&metadata);
 if(prior->joined_departure&&(observed==EAO_INVALID||observed==EAO_EXCEPTION))
  return eif_takeover_refused(-1,"reattach_refused");
 if(observed!=EAO_OK||!eif_owner_same_sample(raw,actor,session,&after,&confirmed,&metadata))
  return eif_takeover_refused(0,"body_still_changing");
#else
 if(eif_actor_observe(&after,&confirmed,&metadata)!=EAO_OK||
    !eif_owner_same_sample(raw,actor,session,&after,&confirmed,&metadata))return eif_takeover_refused(0,"body_still_changing");
#endif
 if(!eif_pair_release_owner(fresh)||npa_close(&prior->frames.admission)!=NPA_DRAINED)return eif_takeover_refused(0,"old_owner_in_use");
 if(!imr_retire(old,prior->thread)||!eif_pair_retire_readers(old,fresh))return eif_takeover_refused(-1,"old_readers");
#ifdef EIF_SLOT_TABLE_A_LOCAL
 ct_local_retire_owner(old);
#endif
 prior->closed=1;
 cand_inventory_current=fresh;
 eif_actor_storage=next;
 if(!split_provider_init_claims(&next->frames,cand_api,cand_mod,raw->epoch)||
    !hpc_supply_frame_contexts(&next->frames)){eif_actor_close();return eif_takeover_refused(-1,"claims");}
 eif_takeover_reason=NULL;
 next->published=1;next->observations=1;
 eif_resident_owner_unavailable=0;
 split_provider_publish_owner();
 return 1;
}
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
/* The owner cannot be used this tick. An open wheel belongs to it, so it closes once, on the change. */
static void eif_resident_owner_pause(void)
{
#if !UPR_HUD_DRAW
 if(!eif_resident_owner_unavailable)utility_wheel_withdraw();
#endif
 eif_resident_owner_unavailable=1;split_provider_owner_closed();pair_hud_lease_revoke();
}
#endif
/* A verified transition can be sampled again at the next ordinary owner tick. */
static int eif_transient_refusal(const EifActorStorage* s)
{
 return s->last_observation==EAO_INCOMPLETE&&s->last_failure&&
    (!strcmp(s->last_failure,"SESSION_ROLE")||!strcmp(s->last_failure,"SESSION_CHANGED")||
     !strcmp(s->last_failure,"ACTION_LAYOUT_CHANGED"));
}
static void eif_actor_owner_tick(void)
{
 EifActorStorage* s=eif_actor_storage;AsrConfig raw;AsrCapture actor;HfSession metadata;unsigned i;int valid=0;volatile unsigned deferred=0;
 if(!s||s->closed||s->busy||!dpr_owner(&cand_session.runtime))return;
 if(s->thread&&s->thread!=GetCurrentThreadId())return;
 if(cand.stopped||cand_session.runtime.retired||cand_session.retired){eif_actor_close_note(s,1u,(cand.stopped?1u:0u)|(cand_session.runtime.retired?2u:0u)|(cand_session.retired?4u:0u));eif_actor_close();return;}
 if(
    !dis_startup_ok(&cand_session)||cand_startup_state!=1||!cand.hooks_ok)return;
 if(s->thread&&s->thread!=GetCurrentThreadId())return;
#ifdef EIF_MANUAL_WAIT_DIAGNOSTICS
 s->diagnostic_game_state=cand_api->game_state(cand_mod);
 if(s->diagnostic_game_state!=HF_STATE_MISSION){eif_actor_close_note(s,2u,(unsigned)s->diagnostic_game_state);if(s->thread)eif_actor_close();return;}
#else
 if(cand_api->game_state(cand_mod)!=HF_STATE_MISSION){
#ifdef EIF_SPLIT_RESIDENT_OWNER
  if(!eif_successor_armed()){eif_actor_close_note(s,2u,(unsigned)cand_api->game_state(cand_mod));if(s->thread)eif_actor_close();return;}
  eif_resident_owner_pause();
#else
  eif_actor_close_note(s,2u,(unsigned)cand_api->game_state(cand_mod));if(s->thread)eif_actor_close();
#endif
  return;
 }
#endif
 if(s->published){
  if(s->frames.admission.closed||s->frames.admission.lost||s->frames.registry!=cand_registry()||
     s->frames.members!=s->members||s->frames.count!=s->count||s->frames.ancestry.user!=&hpc.platform||
     s->frames.ancestry.context!=hpc_shared_pickup_context||s->frames.ancestry.ancestry!=npp_ancestry){
   eif_actor_close_note(s,3u,(s->frames.admission.closed?1u:0u)|(s->frames.admission.lost?2u:0u)|(s->frames.registry!=cand_registry()?4u:0u)|(s->frames.members!=s->members?8u:0u)|
    (s->frames.count!=s->count?16u:0u)|(s->frames.ancestry.user!=&hpc.platform?32u:0u)|(s->frames.ancestry.context!=hpc_shared_pickup_context?64u:0u)|(s->frames.ancestry.ancestry!=npp_ancestry?128u:0u));
   eif_actor_close();return;}
  if(s->frames.busy)return; /* This exact owned native frame has not returned. */
  for(i=0;i<NPA_CAPACITY;++i)if(s->frames.admission.borrows[i].used)return;
 }
 s->busy=1;
 __try{__try{
  if(s->published&&!eif_actor_source_current(s)){s->last_observation=EAO_INVALID;s->last_stage=EAOS_SOURCE;s->last_failure="SDK_SOURCE";__leave;}
  s->last_observation=eif_actor_observe(&raw,&actor,&metadata);
  if(s->last_observation!=EAO_OK){
#ifdef EIF_JOINED_DEPARTURE_REATTACH
   if(s->last_observation==EAO_JOINED_AVATAR_DEPARTURE){
    if(eif_old_member_failed(s)||hpc.platform.admission.lost||hpc.platform.callbacks.poisoned){
     s->last_observation=EAO_INVALID;s->last_failure="REJOIN_WORK_FAILED";
    }else{
     s->joined_departure=1;
     eif_resident_owner_pause();
     deferred=1;
    }
    __leave;
   }
#endif
#ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
   if(s->last_observation==EAO_JOINED_AVATAR_PENDING){
    if(eif_actor_unstarted(s) && !s->frames.admission.thread && !s->frames.admission.closed &&
       !s->frames.admission.lost && !cand_registry()->retired
#ifdef EIF_SPLIT_PROVIDER
       && !eif_slots.closed
#endif
      ){
     deferred=1; /* No owner proof has been published. The next tick starts fresh. */
    }else{
     s->last_observation=EAO_INVALID;s->last_failure="JOINED_AVATAR_AFTER_INIT";
    }
    __leave;
   }
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
   if(s->published&&eif_successor_armed()){
    eif_resident_owner_pause();
    if(s->last_observation!=EAO_INVALID&&s->last_observation!=EAO_EXCEPTION)deferred=1;
    __leave;
   }
#endif
   /* Only an actual ordinary SDK refusal before ALL owned initialization may
    * defer. Next normal tick makes a fresh observation; there is no retry loop. */
   #ifdef EIF_TYPED_PREOWNERSHIP_GRAPH
   if((s->last_observation==EAO_UNAVAILABLE||s->last_observation==EAO_GRAPH_ABSENT||eif_transient_refusal(s))&&eif_actor_unstarted(s))deferred=1;
#else
   if((s->last_observation==EAO_UNAVAILABLE||eif_transient_refusal(s))&&eif_actor_unstarted(s))deferred=1;
#endif
   __leave;
  }
  if(s->published){
   if(s->api!=cand_api||s->mod!=cand_mod||s->read_source!=cand_api->read||
      raw.game!=s->raw.game||raw.game_size!=s->raw.game_size||raw.exe!=s->raw.exe||raw.exe_size!=s->raw.exe_size||
      actor.self_peer!=s->self_peer||
      raw.actor!=s->raw.actor||raw.record!=s->raw.record||raw.inventory_manager!=s->raw.inventory_manager||
      raw.epoch!=s->raw.epoch||!entity_instance_same_lifetime(&cand_registry()->owner.instance,&actor.actor.instance)||
      !snapshot_binding_equal(&cand_registry()->owner.binding,&actor.actor.binding)||cand_registry()->retired){
#ifdef EIF_SPLIT_RESIDENT_OWNER
    int result;
#endif
    unsigned owner_change;
    /* one bit per term of the test above, taken from the same values (observation only) */
    {const SnapshotBinding* ob=&cand_registry()->owner.binding;const SnapshotBinding* nb=&actor.actor.binding;
     owner_change=((s->api!=cand_api?1u:0u)|(s->mod!=cand_mod?2u:0u)|(s->read_source!=cand_api->read?4u:0u)|(raw.game!=s->raw.game?8u:0u)|(raw.exe!=s->raw.exe?16u:0u)|
      (!asr_session_equal(&metadata,&s->session)?32u:0u)|(actor.self_peer!=s->self_peer?64u:0u)|(raw.actor!=s->raw.actor?128u:0u)|(raw.record!=s->raw.record?256u:0u)|
      (raw.inventory_manager!=s->raw.inventory_manager?512u:0u)|(raw.epoch!=s->raw.epoch?1024u:0u)|
      (!entity_instance_same_lifetime(&cand_registry()->owner.instance,&actor.actor.instance)?2048u:0u)|(cand_registry()->retired?4096u:0u)|
      /* binding fields: manager/row/descriptor addresses, owner/index, table[20], arrays[24], identity[24] */
      (ob->manager!=nb->manager?0x10000u:0u)|(ob->row!=nb->row?0x20000u:0u)|(ob->descriptor!=nb->descriptor?0x40000u:0u)|(ob->owner!=nb->owner||ob->index!=nb->index?0x80000u:0u)|
      (memcmp(ob->table,nb->table,20)?0x100000u:0u)|(memcmp(ob->arrays,nb->arrays,24)?0x200000u:0u)|(memcmp(ob->identity,nb->identity,24)?0x400000u:0u));}
#ifdef EIF_SPLIT_RESIDENT_OWNER
    if(!eif_successor_armed()){s->last_observation=EAO_INVALID;s->last_failure="ACTOR_LIFETIME";eif_actor_close_note(s,4u,owner_change);__leave;}
    eif_resident_owner_pause();
    if(s->api!=cand_api||s->mod!=cand_mod||s->read_source!=cand_api->read||raw.epoch!=s->raw.epoch||
       raw.game!=s->raw.game||raw.game_size!=s->raw.game_size||raw.exe!=s->raw.exe||raw.exe_size!=s->raw.exe_size||
       actor.self_peer!=s->self_peer||cand_registry()->retired){(void)eif_takeover_refused(-1,"peer_or_module_changed");eif_actor_close_note(s,4u,owner_change);__leave;}
    result=eif_owner_replace(s,&raw,&actor,&metadata);
    if(result>=0)deferred=1;else eif_actor_close_note(s,4u,owner_change);
    __leave;
#else
    s->last_observation=EAO_INVALID;s->last_failure="ACTOR_LIFETIME";eif_actor_close_note(s,4u,owner_change);__leave;
#endif
   }
#ifdef EIF_JOINED_DEPARTURE_REATTACH
   if(s->joined_departure&&(eif_old_member_failed(s)||hpc.platform.admission.lost||hpc.platform.callbacks.poisoned)){
    s->last_observation=EAO_INVALID;s->last_failure="REJOIN_WORK_FAILED";__leave;
   }
   if(s->joined_departure){
    if(!split_provider_claims_idle(cand_registry())){deferred=1;__leave;}
    for(unsigned j=0;j<NPA_CAPACITY;++j)
     if(hpc.platform.admission.borrows[j].used){deferred=1;__leave;}
   }
#endif
   /* Same body, new session (a friend joined or left): pause once, adopt it, resume on the next fresh reading.
    * A handover here would forget the utilities this body is carrying. */
   if(!asr_session_equal(&metadata,&s->session)){
    cand_log("OWNER session changed role=%u->%u same_body=1",s->session.role,metadata.role);
    s->session=metadata;
#ifdef EIF_SPLIT_RESIDENT_OWNER
    eif_resident_owner_pause();deferred=1;__leave;
#endif
   }
   valid=1;
  }else{
   s->last_stage=EAOS_INIT;s->last_observation=EAO_PARTIAL_INIT;
#ifdef EIF_SPLIT_PROVIDER
   if(!s->attempted&&!eif_slots_close(s))__leave;
#endif
   if(s->attempted||cand_inventory_domain.thread||cand_registry()->thread||
      cand_session.runtime.extra.phase!=EXTRA_EMPTY||cand_session.runtime.adapter.transaction.phase!=DP_NONE||!hpc_prepare()||!hpc_owner_admission_idle())__leave;
   s->attempted=1;s->thread=GetCurrentThreadId();s->api=cand_api;s->mod=cand_mod;s->read_source=cand_api->read;s->raw=raw;s->session=metadata;s->self_peer=actor.self_peer;
   memcpy(&s->source,cand_api,cand_api->size<sizeof s->source?cand_api->size:sizeof s->source);
   if(!imr_domain_init(&cand_inventory_domain,s->thread,raw.epoch)||!imr_init(cand_registry(),&cand_inventory_domain,&actor.actor))__leave;
#ifdef EIF_SPLIT_RESIDENT_OWNER
   if(!eif_owner_prepare(s,&raw,cand_registry())||
      !split_provider_init_claims(&s->frames,cand_api,cand_mod,raw.epoch))__leave;
   i=s->count;
#else
   for(i=0;i<s->count;++i){PickupMemberContext* c=&s->members[i];ExtraPlatformReader p=cand_session.runtime.platform;
    p.resource=s->resources[i];p.extra_selector=s->selectors[i];
    if(!dpr_init(&c->runtime,&p,&cand_session.runtime.policy,cand_session.runtime.expected_return,i+1))__leave;
    if(!extra_slot_configure(&c->runtime.extra,s->selectors[i]))__leave;
    dpr_tick(cand_mod,0,&c->runtime);c->entry.thread=s->thread;c->lifetime=i+1;c->selector=s->selectors[i];
   }
   if(i!=s->count||!pfc_init(&s->frames,&raw,cand_registry(),s->members,s->count,
      (NpcOps){&hpc.platform,hpc_shared_pickup_context,npp_ancestry},0x218,cand_session.runtime.expected_return))__leave;
#if defined(EIF_SPLIT_PROVIDER)
   /* After pfc_init and before arm: the copied consumer definitions become claim namespaces. */
   if(!split_provider_init_claims(&s->frames,cand_api,cand_mod,raw.epoch))__leave;
#elif defined(EIF_PRIVATE_CLAIM_TRIAL)
   if(!eif_claim_profile_open(&s->frames,s->resources,s->selectors,s->count,
                                                  cand_api,cand_mod,raw.epoch))__leave;
#endif
   for(i=0;i<s->count;++i)if(!dpr_arm(&s->members[i].runtime))break;
#endif
   if(i!=s->count||(s->last_observation=eif_actor_observe(&raw,&actor,&metadata))!=EAO_OK||
      !entity_instance_same_lifetime(&cand_registry()->owner.instance,&actor.actor.instance)||
      !snapshot_binding_equal(&cand_registry()->owner.binding,&actor.actor.binding)||
      raw.game!=s->raw.game||raw.game_size!=s->raw.game_size||raw.exe!=s->raw.exe||raw.exe_size!=s->raw.exe_size||
      actor.self_peer!=s->self_peer||
      raw.actor!=s->raw.actor||raw.record!=s->raw.record||raw.inventory_manager!=s->raw.inventory_manager||raw.epoch!=s->raw.epoch||
      !eif_actor_source_current(s)||!hpc_supply_frame_contexts(&s->frames)){if(s->last_observation==EAO_OK){s->last_observation=EAO_PARTIAL_INIT;s->last_stage=EAOS_INIT;}__leave;}
   s->published=1;valid=1;
#ifdef EIF_SPLIT_RESIDENT_OWNER
   eif_resident_owner_unavailable=0;
#endif
#ifdef EIF_SPLIT_PROVIDER
   split_provider_publish_owner(); /* only after the existing publication */
#endif
  }
  if(!eif_actor_source_current(s)) {s->last_observation=EAO_INVALID;s->last_stage=EAOS_SOURCE;valid=0;__leave;}
#ifdef EIF_SPLIT_RESIDENT_OWNER
#ifdef EIF_JOINED_DEPARTURE_REATTACH
  s->joined_departure=0;
#endif
  if(eif_resident_owner_unavailable){eif_resident_owner_unavailable=0;split_provider_publish_owner();}
#endif
  ++s->observations;
#if defined(EIF_SPLIT_PROVIDER)&&defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
  ewd_publish();   /* Radial 069: what the stock Drop wheel's utility rows show */
#endif
  /* Bind only after full dispatcher completion; register each resident once. */
  for(i=0;i<s->count;++i){PickupMemberContext* c=&s->members[i];dpr_tick(cand_mod,0,&c->runtime);
   if(c->runtime.extra.phase==EXTRA_BOUND&&!c->operation.state){
    const int stored=pfc_register_bound(&s->frames,c);
    if(stored==PFC_STORE_PENDING)continue; /* completed native bind remains resident for reconciliation */
    if(stored!=PFC_STORE_COMMITTED){valid=0;break;}
#ifdef EIF_UTILITY_POPUPS
    up_note_pickup(c->runtime.extra.evidence.member.entity,cand_registry()->owner.binding.owner);
#endif
    hic_follow_registration(c->selector,c->registered,c->operation.registration);
#ifdef EIF_163_PAIR_PICKUP
    ael_pickup_registered(s,i);
#endif
   }
  }
 }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){s->last_observation=EAO_EXCEPTION;s->last_failure="SEH";valid=0;}}
 __finally{
  s->busy=0;
  if(!valid&&!deferred){
   if(!s->published)cand_log("PICKUP-BIND REFUSED stage=%u observation=%u failure=%s",
                            s->last_stage,s->last_observation,s->last_failure?s->last_failure:"-");
   if(!s->thread)s->thread=GetCurrentThreadId();
   eif_actor_close_note(s,5u,0u);eif_actor_close();
  }
 }
}

#ifdef EIF_163_PAIR_PICKUP
#ifndef EIF_SPLIT_RESIDENT_OWNER
static EifActorStorage eif_pair_actor;
#endif
/* Only this consumer profile selects C4/Silo resources, selectors and keys. */
#ifdef EIF_SPLIT_PROVIDER
static PickupMemberContext eif_pair_members[IMR_CAPACITY];
#else
static PickupMemberContext eif_pair_members[2];
#endif
#if defined(EIF_SPLIT_PROVIDER)
#elif defined(EIF_PRIVATE_CLAIM_TRIAL)
static uint64_t eif_pair_resources[2];
static uint32_t eif_pair_selectors[2];
#else
static const uint64_t eif_pair_resources[2]={UINT64_C(0x51f50d6321f52f3d),UINT64_C(0xfc13460592ca79aa)};
static const uint32_t eif_pair_selectors[2]={9,10};
#endif
#ifndef EIF_SPLIT_PROVIDER
static const EifSlotControls eif_pair_controls[2]={{0x36,"C4"},{0x34,"Silo"}};
#endif

static int pair_pickup_successor_drained(PickupMemberContext*);
static int eif_pair_supply_profile(PickupMemberContext* members,unsigned count,
 const uint64_t* resources,const uint32_t* selectors,const EifSlotControls* controls)
{
 if(!controls||!count||count>IMR_CAPACITY)return 0;
 for(unsigned i=0;i<count;++i){
  if(controls[i].key>0xff||!controls[i].label)return 0;
  for(unsigned j=0;j<i;++j)if(controls[i].key&&controls[i].key==controls[j].key)return 0;
 }
 if(!eif_actor_supply(&eif_pair_actor,members,count,resources,selectors))return 0;
 for(unsigned i=0;i<count;++i){
  eif_pair_actor.controls[i]=controls[i];
  members[i].successor_drained=pair_pickup_successor_drained;
 }
 return 1;
}
#ifdef EIF_SPLIT_PROVIDER
/* At startup the storage is only reserved; no mod has to be loaded yet. */
static int eif_pair_supply(void)
{
 if(eif_actor_storage==&eif_pair_actor)return !cand_init_attempted;
 if(eif_actor_storage||cand_init_attempted)return 0;
 eif_pair_actor.members=eif_pair_members;eif_actor_storage=&eif_pair_actor;
 return 1;
}
/* Once, on the game thread, before the first body is set up: close registration, number the slots, size the storage.
 * 0 while no mod registered a slot; EIF then leaves the body alone. */
static int eif_slots_close(EifActorStorage* s)
{
 if(eif_slots.closed)return s->count!=0;
 AcquireSRWLockExclusive(&eif_slots_lock);
#ifdef EIF_UTILITY_WHEEL_TEST_TEMPORARY
#ifdef EIF_LINKED_MOTION_007
 const int samples=eif_utility_has_samples();
 est_close(&eif_slots,samples?EIF_SPLIT_PROVIDER_ID:NULL,samples?"samples":NULL);
#else
 est_close(&eif_slots,EIF_SPLIT_PROVIDER_ID,"samples");
#endif
#ifdef EIF_EQUIPMENT_WHEEL
 eif_publish_samples_entry();
#endif
#else
 est_close(&eif_slots,NULL,NULL);
#endif
 ReleaseSRWLockExclusive(&eif_slots_lock);
 for(uint32_t i=0;i<eif_slots.count;++i){const EstSlot* slot=&eif_slots.slots[i];
  cand_log("SLOTS number=%u mod=%s slot=%s label=%s",slot->number,slot->mod_id,slot->name,slot->label);}
 for(uint32_t i=0;i<eif_slots.count;++i)for(uint32_t j=0;j<EIF_ACCEPTS&&eif_slots.slots[i].accepts[j];++j){
  unsigned tie=0,before=0;const uint64_t weapon=eif_slots.slots[i].accepts[j];
  for(uint32_t k=0;k<i;++k)for(uint32_t m=0;m<EIF_ACCEPTS&&eif_slots.slots[k].accepts[m];++m)before|=eif_slots.slots[k].accepts[m]==weapon;
  (void)est_positions(&eif_slots,weapon,&tie);
  if(tie&&!before)cand_log("SLOTS conflict weapon=%016llx is listed by more than one mod; no EIF slot takes it",(unsigned long long)weapon);
 }
 if(!eif_slots.carried){cand_log("SLOTS none registered; EIF leaves weapons stock until the game restarts");return 0;}
 eif_wheel_number[0]=est_number(&eif_slots,EIF_UTILITY_LOOKUP_ID,NULL,0);
 eif_wheel_number[1]=est_number(&eif_slots,EIF_UTILITY_LOOKUP_ID,NULL,1);
 eif_single_number=eif_wheel_number[1]?eif_wheel_number[1]:est_position(&eif_slots,eif_slots.carried>1?1:0)->number;
 if(s->members!=eif_pair_members)return 1; /* storage sized by someone else (offline fixtures) */
 for(uint32_t i=0;i<eif_slots.carried;++i){const EstSlot* slot=est_position(&eif_slots,i);
  s->resources[i]=slot->accepts[0];s->selectors[i]=slot->number;s->controls[i]=(EifSlotControls){0,slot->label};
  s->members[i].successor_drained=pair_pickup_successor_drained;}
 s->count=eif_slots.carried;
 return 1;
}
#else
static int eif_pair_supply(void)
{
 if(eif_actor_storage==&eif_pair_actor)return !cand_init_attempted;
#if defined(EIF_PRIVATE_CLAIM_TRIAL)
 for(unsigned i=0;i<2;++i){
    eif_pair_resources[i]=USS_DEFINITIONS[i].resource;
    eif_pair_selectors[i]=USS_DEFINITIONS[i].selector;
 }
#endif
 return eif_pair_supply_profile(eif_pair_members,sizeof eif_pair_members/sizeof *eif_pair_members,
   eif_pair_resources,eif_pair_selectors,eif_pair_controls);
}
#endif

static const uint32_t* eif_pair_configured_selectors(void){return eif_pair_actor.selectors;}
static unsigned ael_resume_pair_slot(unsigned index)
{
 AerRuntime* ads=&ael.runtime;
 const PickupMemberContext* member;
 const PickupOperationAssociation* op;
 AerWithdrawalIdentity next;
 if(!ads->bound||index>=ads->binding.count||index>=eif_pair_actor.count||
    !ads->withdrawn[index]||GetCurrentThreadId()!=ads->thread)return AER_RESUME_REFUSED;
 const InventorySlotHandle handle=eif_pair_actor.members[index].registered;
 member=pfc_target(&eif_pair_actor.frames,handle);
 if(member!=&eif_pair_actor.members[index]||!member->ledger.consumed||
    !imr_handle_equal(member->generation.previous.handle,ads->binding.slots[index].handle))
    return AER_RESUME_REFUSED;
 op=&member->operation;
 next=(AerWithdrawalIdentity){cand_registry(),op->state,handle,op->registration,op->evidence.member.entity,GetCurrentThreadId()};
 return aer_resume_member(ads,&ads->retained[index],&next,&member->ledger,
                          &member->generation.previous.released,&op->evidence);
}
static void ael_pickup_registered(const EifActorStorage* actor,unsigned index)
{if(actor==&eif_pair_actor)(void)ael_resume_pair_slot(index);}
static unsigned eif_pair_pickup_handles(InventorySlotHandle* handles,const HfSession* observed)
{
 EifActorStorage* actor=&eif_pair_actor;
 unsigned i,present=0;
 if(!handles||eif_actor_storage!=actor||!actor->published||actor->closed||actor->busy||actor->frames.busy||
    actor->thread!=GetCurrentThreadId()||actor->frames.registry!=cand_registry()||
    actor->frames.members!=actor->members||!actor->count||actor->count>IMR_CAPACITY||actor->frames.count!=actor->count||!eif_actor_source_current(actor)||
    (observed&&observed->role>HF_SESSION_JOINER))return 0;
 for(i=0;i<actor->count;++i){
  const PickupMemberContext* member=&actor->members[i];
  handles[i]=(InventorySlotHandle){0};
  if(member->selector!=actor->selectors[i]||(!actor->frames.policy&&member->runtime.platform.resource!=actor->resources[i]))return 0;
  if(member->completion.full_native_returned&&cp_receipt(&member->runtime.adapter,&member->completion,actor->thread)&&
     pfc_target(&actor->frames,member->registered)==member){handles[i]=member->registered;++present;}
 }
 return present?actor->count:0;
}
#endif
