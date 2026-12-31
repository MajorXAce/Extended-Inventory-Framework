/* One-shot observer setup; unknown/partial provider state never enables capture. */
#include "selection_route_provider.h"
#include "selection_route_pins.generated.h"
void selection_route_bridge(void);void selection_route_bridge_end(void);
static SelectionRouteBinding sro_binding;
static unsigned sro_startup_logged;
static unsigned sro_pending_holds(void)
{return sro_binding.pause.count||sro_binding.pause.lost_holds;}
static int sro_provider_startup(void)
{
 uintptr_t game=cand_session.runtime.platform.game;size_t size=cand_session.runtime.platform.game_size;
 sro.ready=0;
 if(sro_binding.setup.claimed)return 0;
 rcb_init(&sro_binding,cand_api,cand_mod,game,size,sro_pins,SRO_PIN_COUNT,
  (uintptr_t)selection_route_bridge,(uintptr_t)selection_route_bridge_end,cand_pickup.registry,&selection_route_original);
 return rcb_setup(&sro_binding)==STARTUP_APPLIED_DORMANT&&selection_route_provider_ready(&sro_binding,&selection_route_original);
}
static int sro_seal(unsigned prerequisites)
{
 sro.ready=0;
 if(!prerequisites||!selection_route_provider_ready(&sro_binding,&selection_route_original))return 0;
 sro.ready=1;return 1;
}
static void sro_provider_log(void)
{
 if(!sro_binding.setup.claimed||sro_startup_logged||sro_pending_holds())return;
 sro_startup_logged=1;
 cand_log("SELECTION-ROUTE STARTUP phase=%s ready=%u published=%u commits=%u resumes=%u failure=%u release_failure=%u lost=%u forwarding=%u no_retry=1",
  startup_phase_name(sro_binding.setup.phase),sro.ready,sro_binding.published_before_commit,
  sro_binding.commits,sro_binding.resumes,sro_binding.pause.failure,sro_binding.pause.release_failure,
  sro_binding.pause.lost_holds,selection_route_original!=NULL);
#ifdef RO_PAUSE_DIAGNOSTICS
 cand_log("SELECTION-ROUTE PAUSE stage=%u thread=%u enumerated=%u opened=%u suspend=%u context=%u resume=%u enum_call=%u no_retry=1",
  sro_binding.pause.failure_stage,sro_binding.pause.failure_thread,sro_binding.pause.enumerated,sro_binding.pause.opened,
  sro_binding.pause.suspend_calls,sro_binding.pause.context_calls,sro_binding.pause.resume_calls,sro_binding.pause.enumeration_call);
#endif
}
