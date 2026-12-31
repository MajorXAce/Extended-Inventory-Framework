/* Candidate-only whole-dispatcher hook. All effects remain in native forwarding;
 * callbacks collect ownership/completion, tick owns diagnostics/retirement. */
#include "hpc_pickup_pins.h"
#ifdef HIC_PICKUP_ACTIVATION_TRACE
#include "pickup_activation_snapshot.h"
#include "pickup_activation_correction.h"
#endif
typedef struct HpcCandidate {
 NativePickupPlatform platform;unsigned attempted,hooked,prepared,outer,routed,inner,complete,abandoned,logged;
 NpsResult last_result;unsigned logged_phase;
#ifdef HIC_PICKUP_ACTIVATION_TRACE
 PickupActivationSnapshot activation;PacCorrection correction;
#endif
} HpcCandidate;
static HpcCandidate hpc;
#include "native_pickup_generation_commit.h"
#include "pickup_member_successor.h"
#ifdef USS_PRESENTATION_LIFECYCLE
static int hpc_associate_bound(const ExtraSlotEvidence* evidence)
{
 if(!hpc.prepared||hpc.platform.runtime!=&cand_session.runtime)return 0;
 return npg_associate(&hpc.platform,cand_registry(),cand_presentation.handle,evidence);
}
#endif

void* npl_native_target;
static int hpc_metadata(uintptr_t game)
{
 unsigned i;DWORD64 base;PRUNTIME_FUNCTION entry;unsigned char bytes[64];
 for(i=0;i<2;++i){
  base=0;entry=RtlLookupFunctionEntry(game+hpc_queries[i],&base,NULL);
  if(!entry||base!=game||entry->BeginAddress!=hpc_functions[i][0]||entry->EndAddress!=hpc_functions[i][1]||entry->UnwindData!=hpc_functions[i][2]||
     cand_api->read(game+entry->UnwindData,bytes,hpc_unwind_sizes[i])||memcmp(bytes,hpc_unwind_bytes[i],hpc_unwind_sizes[i]))return 0;
 }
 return 1;
}
#ifdef EIF_HOST1_PUBLICATION_FIX
static void h1_startup(uintptr_t game);
static void h2_tick(void);
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
static void ac_tick(void);
#endif
#endif
static int hpc_startup(void)
{
 unsigned char code[sizeof hpc_dispatch_pin];uintptr_t game=cand_session.runtime.platform.game;
 if(hpc.attempted)return 0;hpc.attempted=1;
 unsigned char predicate[sizeof hpc_activation_predicate_pin],consumer[sizeof hpc_activation_consumer_pin];
 if(!cand_api->read_code||cand_api->read_code(game+0x97ca3f,predicate,sizeof predicate)||memcmp(predicate,hpc_activation_predicate_pin,sizeof predicate)||cand_api->read_code(game+0x97cb4c,consumer,sizeof consumer)||memcmp(consumer,hpc_activation_consumer_pin,sizeof consumer))return 0;
 if(!cand_api->read_code||!cand_api->hook||cand_api->read_code(game+0x97c2d0,code,sizeof code)||memcmp(code,hpc_dispatch_pin,sizeof code)||!hpc_metadata(game))return 0;
 if(cand_api->hook(cand_mod,game+0x97c2d0,(void*)npl_bridge,&npl_native_target)||!npl_native_target)return 0;
 hpc.hooked=1;
#ifdef EIF_HOST1_PUBLICATION_FIX
 h1_startup(game);
#endif
 return 1;
}
static int hpc_prepare(void)
{
 if(!hpc.hooked||!npl_native_target)return 0;
 if(hpc.prepared)return !hpc.platform.retired&&!hpc.platform.callbacks.poisoned;
 if(!npp_init(&hpc.platform,&cand_session.runtime,1,(uint64_t)(uintptr_t)npl_after_dispatch))return 0;
 hpc.prepared=1;return 1;
}
/* Private source/HOST composition only; no supplied context means the accepted
 * single-context path. This does not allocate contexts or publish native lanes. */
#ifdef EIF_FRAME_CONTEXT_PREPARATION
#include "pickup_frame_context.h"
#ifdef EIF_NATIVE_REPLACEMENT
static void r019_publish(PickupFrameContexts*);
#endif
static PickupFrameContexts* hpc_frame_contexts;
static int hpc_shared_pickup_context(void* user,NpsContext* output)
{
#ifdef USS_PRESENTATION_LIFECYCLE
 InventoryMembershipRegistry* registry;
 if(user!=&hpc.platform||!output||!dpr_owner(&cand_session.runtime)||!hpc.prepared||cand.stopped||cand_session.runtime.retired)return 0;
 registry=cand_registry();if(!registry||registry->retired||registry->thread!=GetCurrentThreadId()||registry->session!=cand_session.epoch_cell)return 0;
 *output=(NpsContext){registry->thread,registry->owner.instance.entity,registry->session,registry->incarnation};return 1;
#else
 (void)user;(void)output;return 0;
#endif
}
static inline int hpc_supply_frame_contexts(PickupFrameContexts* contexts)
{unsigned i;if(
#ifndef EIF_SPLIT_RESIDENT_OWNER
 hpc_frame_contexts||
#endif
 !contexts||contexts->thread!=GetCurrentThreadId()||contexts->busy||!hpc.prepared||
 !dpr_owner(&cand_session.runtime)||contexts->raw.api!=cand_api||contexts->raw.mod!=cand_mod||contexts->raw.epoch!=cand_session.epoch_cell||
 cand_session.runtime.extra.phase!=EXTRA_EMPTY||cand_session.runtime.adapter.transaction.phase!=DP_NONE||
 hpc.platform.admission.closed||hpc.platform.admission.lost||
 contexts->ancestry.ancestry!=npp_ancestry||contexts->ancestry.context!=hpc_shared_pickup_context||contexts->ancestry.user!=&hpc.platform||
 contexts->scope.frame_delta!=0x218||contexts->scope.assignment_return!=cand_session.runtime.expected_return)return 0;
 for(i=0;i<NPA_CAPACITY;++i)if(hpc.platform.admission.borrows[i].used||contexts->admission.borrows[i].used)return 0;
#ifdef USS_PRESENTATION_LIFECYCLE
 if(contexts->registry!=cand_registry())return 0;
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
 if(hpc_frame_contexts&&(hpc_frame_contexts==contexts||!hpc_frame_contexts->registry->retired||
    !hpc_frame_contexts->admission.closed||hpc_frame_contexts->admission.lost||
    hpc_frame_contexts->busy))return 0;
 if(hpc_frame_contexts)for(i=0;i<NPA_CAPACITY;++i)
    if(hpc_frame_contexts->admission.borrows[i].used)return 0;
#endif
 hpc_frame_contexts=contexts;
#ifdef EIF_NATIVE_REPLACEMENT
 r019_publish(contexts);
#endif
 return 1;}
#endif
uint64_t npi_before(const NpiFrame* frame)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){if(!hpc.prepared||cand.stopped||!dpr_owner(&cand_session.runtime)||cand_session.runtime.retired)return 0;return pfc_before(hpc_frame_contexts,frame);}
#endif
 if(!hpc.prepared||cand.stopped||!dpr_owner(&cand_session.runtime))return 0;
 ++hpc.outer;return npp_outer_before(&hpc.platform,frame);
}
void npi_after(const NpiFrame* frame,uint64_t result)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){(void)result;hpc.last_result=pfc_after(hpc_frame_contexts,frame);return;}
#endif
 (void)result;if(!hpc.prepared||!frame->scope||!dpr_owner(&cand_session.runtime))return;
 hpc.last_result=npp_outer_after(&hpc.platform,frame);if(hpc.last_result==NPS_OK)++hpc.complete;
}
void npl_abandoned(const NpiFrame* frame)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){pfc_abandoned(hpc_frame_contexts,frame);return;}
#endif
 if(!hpc.prepared||!dpr_owner(&cand_session.runtime))return;
 ++hpc.abandoned;npp_outer_abandoned(&hpc.platform,frame);
}
#ifdef HIC_PICKUP_ACTIVATION_TRACE
static int hpc_snapshot_read(void* user,uint64_t address,void* output,unsigned size)
{(void)user;return !cand_api->read((uintptr_t)address,output,size);}
static void hpc_snapshot(const DpPickupCallFrame* frame)
{
 unsigned i;NpsRecord* claim=NULL;DpRuntime* r=&cand_session.runtime;
 if(hpc.activation.attempted)return;
 for(i=0;i<NPS_CAPACITY;++i){NpsRecord* p=&hpc.platform.scope.records[i];
  if(p->stage==NPS_CLAIMED&&p->route==hpc.platform.route&&p->token==r->adapter.token&&
     (uint32_t)p->original.args[2]==(uint32_t)frame->member){claim=p;break;}
 }
 __try{(void)pas_take(&hpc.activation,hpc_snapshot_read,NULL,frame,claim,&r->adapter.transaction,&r->observer.last.pickup,r->platform.game+0x3483c4c);}
 __except(EXCEPTION_EXECUTE_HANDLER){hpc.activation.attempted=1;hpc.activation.fault=GetExceptionCode();}
}
#endif
#include "pickup_activation_correction_candidate.inc"
#ifdef EIF_FRAME_CONTEXT_PREPARATION
static void ngr_wield_free(PickupFrameContexts*,const DpPickupCallFrame*);
#endif
static unsigned hpc_inner_before_body(const DpPickupCallFrame* frame)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){if(!hpc.prepared||cand.stopped||!dpr_owner(&cand_session.runtime)||cand_session.runtime.retired)return 0;
  const unsigned claimed=pfc_inner_before(hpc_frame_contexts,frame);
  if(claimed==1)ngr_wield_free(hpc_frame_contexts,frame);
  return claimed;}
#endif
 unsigned route=0;DprEvent event;
 if(!hpc.prepared||!dpr_owner(&cand_session.runtime))return 0;
 if(!cand.stopped)route=npp_inner_before(&hpc.platform,frame);
 if(route){++hpc.routed;
#ifdef HIC_PICKUP_ACTIVATION_TRACE
  hpc_snapshot(frame);hpc_correct(frame);
#endif
 }
 event=dpr_event(&cand_session.runtime,frame,DPR_BEFORE,0);event.route=route;dpr_record(&cand_session.runtime.journal,&event);return route;
}
static void hpc_inner_after_body(const DpPickupCallFrame* frame,uint64_t result)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){pfc_inner_after(hpc_frame_contexts,frame,result);return;}
#endif
 DprEvent event;if(!hpc.prepared||!dpr_owner(&cand_session.runtime))return;
 npp_inner_after(&hpc.platform,frame,result);if(frame->route==1)++hpc.inner;
 event=dpr_event(&cand_session.runtime,frame,DPR_AFTER,result);dpr_record(&cand_session.runtime.journal,&event);
}
static void hpc_tick_body(void)
{
 unsigned sum,phase;DpRuntime* r=&cand_session.runtime;
 if(!hpc.prepared||!dpr_owner(r))return;
 phase=(unsigned)r->adapter.transaction.phase;
 sum=hpc.outer+hpc.routed+hpc.inner+hpc.complete+hpc.abandoned+(unsigned)hpc.platform.callbacks.poisoned;
 if(sum!=hpc.logged||phase!=hpc.logged_phase){
  hpc.logged=sum;hpc.logged_phase=phase;
  cand_log("PICKUP-COMPLETE outer=%u routed=%u inner=%u complete=%u abandoned=%u result=%u unwind=%u receipt=%u phase=%s token=%llu owner=%x member=%x inner_settled=%u poisoned=%u retired=%u",hpc.outer,hpc.routed,hpc.inner,hpc.complete,hpc.abandoned,(unsigned)hpc.last_result,(unsigned)hpc.platform.last_unwind,hpc.platform.completion.full_native_returned,dpr_phase_name(phase),r->adapter.token,hpc.platform.context.owner,r->adapter.transaction.current.member_entity,r->observer.last.pickup.settled,hpc.platform.callbacks.poisoned,hpc.platform.retired);
 }
#ifdef HIC_PICKUP_ACTIVATION_TRACE
 if(hpc.activation.attempted&&!hpc.activation.logged){PickupActivationSnapshot* s=&hpc.activation;s->logged=1;
  cand_log("PICKUP-ACTIVATION mask=%02x reads=%u bytes=%u failed=%u fault=%08x owner=%x member=%x token=%llu saved_role=%u saved_flag=%u preference_byte=%u observed_selector=%u held=%u ordinary=%u temporary=%u native_sentinel=%u pickup_key=%08x parent=%llx native_calls=0 native_writes=0",s->mask,s->reads,s->bytes,s->failed,s->fault,s->actor,s->member,s->token,s->role,s->flag,s->preference,s->selected,s->held,s->ordinary,s->temporary,s->sentinel,s->key,s->parent);
 }
#endif
 hpc_correction_log();
 if(hpc.platform.callbacks.poisoned&&!cand.stopped)cand_stop("PICKUP_COMPLETION_UNCERTAIN");
}

static unsigned hpc_inner_before(const DpPickupCallFrame* frame)
{NpaTicket t={0};unsigned route=0;if(!dpr_owner(&cand_session.runtime)||!hpc.prepared||!npa_enter(
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 hpc_frame_contexts?&hpc_frame_contexts->admission:
#endif
 &hpc.platform.admission,&t,NPA_CALLBACK))return 0;
 __try{route=hpc_inner_before_body(frame);}__finally{(void)npa_leave(&t);}return route;}
static void hpc_inner_after(const DpPickupCallFrame* frame,uint64_t result)
{NpaTicket t={0};if(!dpr_owner(&cand_session.runtime)||!hpc.prepared||!npa_enter(
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 hpc_frame_contexts?&hpc_frame_contexts->admission:
#endif
 &hpc.platform.admission,&t,NPA_CONTINUATION))return;
 __try{hpc_inner_after_body(frame,result);}__finally{(void)npa_leave(&t);}}
static void hpc_tick(void)
{
#ifdef EIF_HOST1_PUBLICATION_FIX
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
 ac_tick();
#endif
 h2_tick();
#endif
 NpaTicket t={0};if(!dpr_owner(&cand_session.runtime)||!hpc.prepared||!npa_enter(&hpc.platform.admission,&t,NPA_CALLBACK))return;
 __try{hpc_tick_body();}__finally{(void)npa_leave(&t);}}

/* Called by the owned C wrapper before npi_before and after structured exit. */
#ifdef EIF_FRAME_CONTEXT_PREPARATION
static void ngr_frame_note(PickupFrameContexts*,const NpiFrame*);static void ngr_frame_leave(PickupFrameContexts*,unsigned);
#endif
int npl_frame_enter(const NpiFrame* frame,NpaTicket* ticket)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts){if(!hpc.prepared||cand.stopped||!dpr_owner(&cand_session.runtime)||cand_session.runtime.retired)return 0;
#ifdef EIF_SPLIT_RESIDENT_OWNER
 if(eif_resident_owner_unavailable)return 0;
#endif
 ngr_frame_note(hpc_frame_contexts,frame);return pfc_frame_enter(hpc_frame_contexts,frame,ticket);}
#endif
if(!dpr_owner(&cand_session.runtime)||!hpc.prepared)return 0;
 return npa_frame_enter(&hpc.platform.admission,frame,ticket);}
void npl_frame_leave(const NpiFrame* frame,NpaTicket* ticket,unsigned completed)
{
#ifdef EIF_FRAME_CONTEXT_PREPARATION
 if(hpc_frame_contexts&&ticket&&ticket->guard==&hpc_frame_contexts->admission){(void)pfc_frame_leave(hpc_frame_contexts,frame,ticket,completed);ngr_frame_leave(hpc_frame_contexts,completed);return;}
#endif
(void)npa_frame_leave(frame,ticket,completed);}

#include "hpc_owner_api.inc"

#ifdef EIF_HOST1_PUBLICATION_FIX
#include "host1_publication.inc"
#endif
