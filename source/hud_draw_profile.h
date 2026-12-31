/* R431 HUD_DRAW observation profile (OFFLINE SOURCE/HOST qualification; not a production build, not installed, not a runnable live observer).
 *
 * Compile-time, default OFF. The profile exists only when BOTH EIF_UPSTREAM_READOUT=1 and EIF_HUD_DRAW=1 are defined. Defining EIF_HUD_DRAW without the readout, or neither, leaves every macro below
 * as plain C with no extra code: the normal Resupply arm/cancel profile (readout ON, no EIF_HUD_DRAW) and the default-OFF build compile to the same code as before this file existed.
 *
 * What it observes (copy only, no new target read, clock, SDK/native call, store, per-frame stream, guard, freshness change or gameplay effect):
 *   BIND      once, at the successfully prepared ordinary3 -> registered Silo draw, before the original state call (values already evaluated by pair_start / nsc_request);
 *   DEFER     first owner tick that still finds the draw pending (publication not reached);
 *   PRODUCER  first evaluated pair_publish outcome after the bind (which existing gates were evaluated/passed; the actual mp_publish return and the revision words);
 *   CONSUMER  first current-HUD decision after that producer row (which existing gates were evaluated/passed; the revision/captured/now/max_age words prp_consume itself read; target and commit result).
 * The thread-local words below are written by prp_consume/mp_consume from values those functions ALREADY loaded; nothing is read again. They are not read by any gameplay decision. */
#ifndef EIF_HUD_DRAW_PROFILE_H
#define EIF_HUD_DRAW_PROFILE_H
#include <stdint.h>
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT && defined(EIF_HUD_DRAW) && EIF_HUD_DRAW
#define UPR_HUD_DRAW 1
/* consume decision codes (0 = accepted, or not reached when the consumer was not entered): 1 mp-level refusal (not ready/blocked/retired/shutdown/mode), 10 prp argument refusal,
 * 11 no stable payload (writer in progress or two unstable reads), 12 payload names a different handle/selector, 13 payload policy refusal (valid/poison/epoch/registration/owner/member/age). */
static __declspec(thread) uint64_t prp_obs_seq,prp_obs_captured,prp_obs_now,prp_obs_max;
static __declspec(thread) unsigned prp_obs_code;
#define PRP_OBS_RET0(c) do{prp_obs_code=(c);return 0;}while(0)
#define PRP_OBS_V(last,values,now) (prp_obs_seq=(last),prp_obs_captured=(values)[PRP_CAPTURED],prp_obs_now=(now),prp_obs_max=(values)[PRP_MAX_AGE],0)||
typedef struct UprHudSnap {unsigned consumed,result,code,post_called,post_result,post_code;uint64_t seq,captured,now,max,post_seq;} UprHudSnap;
static void upr_hud_reset(void){prp_obs_code=0;prp_obs_seq=prp_obs_captured=prp_obs_now=prp_obs_max=0;}
static void upr_hud_snap(UprHudSnap* s){s->code=prp_obs_code;s->seq=prp_obs_seq;s->captured=prp_obs_captured;s->now=prp_obs_now;s->max=prp_obs_max;}
/* R433: the commit post-check's own prp_consume words (revision it read, refusal code), copied exactly like the first consume's. Nothing is read again. */
static void upr_hud_snap_post(UprHudSnap* s){s->post_code=prp_obs_code;s->post_seq=prp_obs_seq;}
/* UPR_HG evaluates `expr` exactly once and only records evaluated/passed bits for the producer/consumer rows. UPR_PG does the same for a REFUSAL condition (true = refuse). */
/* upr_hph: how far the consumer callback got (0 none, 1 consume stage done, 2 original called, 3 original returned, 4 post-check entered, 5 post-check done); written by plain statements. */
#define UPR_HUD_DECL unsigned upr_hev=0,upr_hps=0;volatile unsigned upr_hph=0;UprHudSnap upr_hs={0};
#define UPR_HG(bit,expr) (((void)(upr_hev|=(bit)),(expr))?((void)(upr_hps|=(bit)),1):0)
#define UPR_PG(bit,cond) (((void)(upr_hev|=(bit)),(cond))?1:((void)(upr_hps|=(bit)),0))
#define UPR_HC(call) (upr_hud_reset(),upr_hs.consumed=1,upr_hs.result=(unsigned)(call),upr_hud_snap(&upr_hs),upr_hs.result)
#define UPR_HC2(call) (upr_hud_reset(),upr_hs.post_called=1,upr_hs.post_result=(unsigned)(call),upr_hud_snap_post(&upr_hs),upr_hs.post_result)
#define UPR_HPH(n) upr_hph=(n);
#define UPR_PROD_DECL unsigned upr_hev=0,upr_hps=0;int upr_mp=-1;
#define UPR_MP(call) (upr_mp=(call))
#define UPR_HUD_BIND_SEAM(member,request,draw) upr_hud_bind_seam((member),(request),(draw));
#define UPR_HUD_DEFER_ROW() if(pair_selection.pending&&pair_selection.pending==upr_hud_member)upr_hud_defer(pair_selection.pending->pickup->selector,pair_selection.pending->selection.token,(unsigned)pair_selection.pending->selection.state);
#define UPR_HUD_PRODUCER_ROW(outcome,mp_called,fin) if(upr_hud_member==member)upr_hud_producer(selector,member->handle.incarnation,member->handle.serial,member->handle.owner,(outcome),(mp_called)?(upr_mp?1:0):-1,sample.revision,prp_sample(&member->presentation.publication).revision,started,(fin),CAND_PRESENTATION_AGE_MS,member->presentation.registration,upr_hev,upr_hps UPR_LEASE_PARG);
#define UPR_HUD_CONSUMER_ROW() upr_hud_consumer((uint32_t)frame->mode,(uint32_t)frame->owner,upr_hev,upr_hps,&upr_hs,selected,frame->record!=NULL,frame->commit,AbnormalTermination(),upr_hph,confirmed UPR_LEASE_CARG);
#else
#define UPR_HUD_DRAW 0
#define UPR_HUD_BIND_SEAM(member,request,draw)
#define UPR_HUD_DEFER_ROW()
#define UPR_HUD_PRODUCER_ROW(outcome,mp_called,fin)
#define UPR_HUD_CONSUMER_ROW()
#define PRP_OBS_RET0(c) return 0
#define PRP_OBS_V(last,values,now)
#define UPR_HUD_DECL
#define UPR_HG(bit,expr) (expr)
#define UPR_PG(bit,cond) (cond)
#define UPR_HC(call) (call)
#define UPR_HC2(call) (call)
#define UPR_HPH(n)
#define UPR_PROD_DECL
#define UPR_MP(call) (call)
#endif
#include "hud_lease_profile.h"
#endif
