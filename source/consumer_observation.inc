/* Read-only command6 backend. No exported pointer ABI, activation or effects. */
#include "consumer_snapshot.h"
#include "consumer_diagnostic.inc"
typedef struct EifObservationIdentity {
 const HfApi* api;const HfApi* log_api;HfMod* mod;HfMod* log_mod;uintptr_t game,exe;size_t game_size,exe_size;
 uint64_t epoch,platform_epoch,resource;unsigned thread,platform_member,api_version,api_size;uintptr_t read_fn,module_fn,session_fn,state_fn,log_fn;const InventoryMembershipRegistry* registry;uint64_t registry_session,registry_incarnation,registry_serial;EifRemovalOperation* operation;NativeOwnedSelection* coordinator;
 MemberPresentation* presentation;
} EifObservationIdentity;
static unsigned consumer_last_ticket,consumer_observations,consumer_log_rows,consumer_log_bytes,consumer_observation_busy,consumer_log_truncated;
static EifObservationIdentity consumer_identity(void){
 EifObservationIdentity id={0};id.api=cand_session.runtime.api;id.mod=cand_session.runtime.mod;id.log_api=cand_api;id.log_mod=cand_mod;
 if(id.api){id.api_version=id.api->version;id.api_size=id.api->size;id.read_fn=(uintptr_t)id.api->read;id.module_fn=(uintptr_t)id.api->module_base;id.session_fn=(uintptr_t)id.api->session;id.state_fn=(uintptr_t)id.api->game_state;}if(id.log_api)id.log_fn=(uintptr_t)id.log_api->log;
 id.game=cand_session.runtime.platform.game;id.exe=cand_session.runtime.platform.exe;id.game_size=cand_session.runtime.platform.game_size;id.exe_size=cand_session.runtime.platform.exe_size;
 id.epoch=cand_session.epoch_cell;id.platform_epoch=cand_session.runtime.platform.epoch;id.thread=cand_session.thread;id.resource=cand_session.runtime.platform.resource;id.platform_member=cand_session.runtime.platform.member;
 id.registry=cand_registry();if(id.registry){id.registry_session=id.registry->session;id.registry_incarnation=id.registry->incarnation;id.registry_serial=id.registry->serial;}
 id.operation=eif_current_operation;id.coordinator=cand_current_nsc;id.presentation=mcr_load(&cand_presentation_current);return id;
}
/* Eleven rows, <=767 bytes each. A void log callback proves emission only, not persistence. */
static void consumer_line(unsigned ticket,const char* run,unsigned row,const char* fields){
 char text[768];int n;if(strlen(fields)>=639){consumer_log_truncated=1;return;}
 n=snprintf(text,sizeof text,"EIF CONSUMER schema=1 ticket=%u run=%.32s row=%u %s",ticket,run,row,fields);
 if(n<0||(size_t)n>=sizeof text){consumer_log_truncated=1;return;}
 ++consumer_log_rows;consumer_log_bytes+=(unsigned)n;cand_api->log(cand_mod,"%s",text);
}
unsigned eif_consumer_snapshot(unsigned ticket,const char* run){
 EifConsumerDiagnostic before,after;EifObservationIdentity first,last;ExtraPlatformCapture capture={0};
 const char* failure="NONE";char line[640];unsigned valid=0,result=ECD_REFUSED,fault=0,after_sampled=0;
 if(!ro_owner_thread()||!run||strnlen(run,33)!=32||!ticket||ticket>64||ticket<=consumer_last_ticket||consumer_observation_busy||
    !cand_api||!cand_api->log||!cand_session.thread_set||!cand_registry())return ECD_REFUSED;
 consumer_observation_busy=1;consumer_last_ticket=ticket;++consumer_observations;consumer_log_truncated=0;
 __try{__try{
  if(!consumer_diagnostic(&before))__leave;first=consumer_identity();
  if(!first.api||!first.mod||!first.game||!first.exe||!first.epoch||first.epoch!=first.platform_epoch||first.thread!=GetCurrentThreadId()||
     cand_session.runtime.retired||cand_session.retired){failure="SOURCE_NOT_CURRENT";}
  else{__try{valid=(unsigned)dis_capture_bound_report(&cand_session,&capture,&failure);} /* exactly ONE known bounded capture */
   __except(EXCEPTION_EXECUTE_HANDLER){fault=(unsigned)GetExceptionCode();valid=0;failure="CAPTURE_EXCEPTION";}}
  /* A coherent native sample must still name this bound typed lifetime. */
  if(valid&&!extra_slot_current(&CAND_SLOT,&capture.evidence)){valid=0;failure="BOUND_IDENTITY_MISMATCH";}
  last=consumer_identity();memset(&after,0,sizeof after);
  if(!memcmp(&first,&last,sizeof first)&&ro_owner_thread())after_sampled=consumer_diagnostic(&after);
  result=!after_sampled||memcmp(&before,&after,sizeof before)?ECD_CHANGED:valid?ECD_OK:ECD_CAPTURE_FAILED;
  snprintf(line,sizeof line,"result=%u capture_valid=%u failure=%s exception=%x samples=%u snapshot_bytes=%u read_cap=2165 byte_cap=20000",result,result==ECD_OK&&valid,failure?failure:"NONE",fault,consumer_observations,(unsigned)sizeof before);consumer_line(ticket,run,0,line);
  snprintf(line,sizeof line,"pickup phase=%u token=%llu member=%u slot_phase=%u slot_active=%u slot_member=%u slot_registration=%llu",before.pickup_phase,before.pickup_token,before.pickup_member,before.slot_phase,before.slot_active,before.slot_member,before.slot_registration);consumer_line(ticket,run,1,line);
  snprintf(line,sizeof line,"owner phase=%u result=%u generation=%u presentation=%u turnover=%u binder=%u consumers=%u failed=%u current_operation_new=%u current_presentation_new=%u bind_attempt=%u bind_stage=%u bind_gate=%u bind_capture=%u bind_reason=%u bind_completed=%u old_call=%u old_term=%u old_cv=%u old_close=%u old_result=%u old_counts=%u",before.owner_phase,before.owner_result,before.generation_result,before.presentation_result,before.turnover_result,before.binding_result,before.consumer_steps,before.consumer_failed,before.current_operation_new,before.current_presentation_new,before.binder_trace.attempt,before.binder_trace.stage,before.binder_trace.gate,before.binder_trace.capture_result,before.binder_trace.capture_reason,before.binder_trace.completed,before.old_binder_trace.callsite,before.old_binder_trace.reason,before.old_binder_trace.close_valid,before.old_binder_trace.close_reason,before.old_binder_trace.close_result,before.old_binder_trace.counts_valid);consumer_line(ticket,run,2,line);
  snprintf(line,sizeof line,"coordinator activation=%u current_new=%u state=%u requests=%u commits=%u registration=%llu token=%llu entry_token=%llu requested=%u outgoing=%u",before.activation_phase,before.current_coordinator_new,before.nsc_state,before.nsc_requests,before.nsc_commits,before.nsc_registration,before.coordinator_token,before.entry_token,before.requested,before.outgoing);consumer_line(ticket,run,3,line);
  snprintf(line,sizeof line,"handles current=%llu/%llu/%llu/%u/%u history=%llu/%llu/%llu/%u/%u history_registration=%llu history_record=%llx old_actions=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",before.presentation_handle.session,before.presentation_handle.incarnation,before.presentation_handle.serial,before.presentation_handle.owner,before.presentation_handle.index,before.history_handle.session,before.history_handle.incarnation,before.history_handle.serial,before.history_handle.owner,before.history_handle.index,before.history_registration,(unsigned long long)before.history_record,before.old_binder_trace.counts.callbacks,before.old_binder_trace.counts.ro_depth,before.old_binder_trace.counts.hud_depth,before.old_binder_trace.counts.history_active,before.old_binder_trace.counts.history_scope,before.old_binder_trace.counts.retarget,before.old_binder_trace.counts.action_pending,before.old_binder_trace.counts.action_scope,before.old_binder_trace.counts.authority,before.old_binder_trace.counts.temp_return,before.old_binder_trace.counts.return_waiting,before.old_binder_trace.counts.entry_active,before.old_binder_trace.counts.coordinator,before.old_binder_trace.counts.pickup_pending);consumer_line(ticket,run,4,line);
  snprintf(line,sizeof line,"history closed=%u enabled=%u handovers=%u failed=%u ready=%u guard=%x inflight=%u row_suspended=%u row_enabled=%u exit_slot0_withdrawn=%u presenter_not_drained=%u selector9_refused=%u state_retired=%u origin_requests=%u retired_refusals=%u",before.history_closed,before.history_enabled,before.history_handovers,before.history_failed,before.history_ready,before.history_guard_word,before.history_inflight,before.row_suspended,before.row_enabled,before.exit_slot0_withdrawn,before.presenter_not_drained,before.selector9_refused,before.state_retired,before.original_requests,before.retired_refusals);consumer_line(ticket,run,5,line);
  snprintf(line,sizeof line,"retained work=%u post=%u/%u/%u release=%u/%u ledger_consumed=%u runtime_scope=%u inflight=%u uncertain=%u changed=%u after_sampled=%u after_owner=%u after_steps=%u after_member=%u old_borrowers=%u,%u,%u,%u,%u,%u old_totals=%u/%u",before.old_work_phase,before.old_post_state,before.old_post_outcome,before.old_post_steps,before.old_release_outcome,before.old_release_steps,before.ledger_consumed,before.runtime_scope,before.runtime_inflight,before.runtime_uncertain,result==ECD_CHANGED,after_sampled,after.owner_phase,after.consumer_steps,after.slot_member,before.old_binder_trace.counts.guard_in_flight,before.old_binder_trace.counts.presenter_readers,before.old_binder_trace.counts.row_writer,before.old_binder_trace.counts.exit_busy,before.old_binder_trace.counts.provider_holds,before.old_binder_trace.counts.active_helper_busy,before.old_binder_trace.counts.actions,before.old_binder_trace.counts.borrowers);consumer_line(ticket,run,6,line);
  if(result==ECD_OK&&valid){
   snprintf(line,sizeof line,"capture owner=%u manager=%llx record=%llx selected=%u held=%u ordinary3=%u member=%u parent=%u calls=%u bytes=%u",capture.inventory.avatar,(unsigned long long)capture.inventory.roots[2],(unsigned long long)capture.action.action.record,capture.inventory.active_selector,capture.inventory.held,binding_u32(capture.inventory.row+8),capture.evidence.member.entity,capture.evidence.parent,capture.read_calls,capture.read_bytes);consumer_line(ticket,run,7,line);
   snprintf(line,sizeof line,"action words=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x flags=%08x,%08x,%08x,%08x,%08x,%08x guard=%u state_byte=%u",u32at(capture.action.row),u32at(capture.action.row+4),u32at(capture.action.row+8),u32at(capture.action.row+12),u32at(capture.action.row+16),u32at(capture.action.row+20),u32at(capture.action.row+24),u32at(capture.action.row+28),u32at(capture.action.flags),u32at(capture.action.flags+4),u32at(capture.action.flags+8),u32at(capture.action.flags+12),u32at(capture.action.flags+16),u32at(capture.action.flags+20),capture.action.global_guard,capture.action.state_byte);consumer_line(ticket,run,8,line);
   snprintf(line,sizeof line,"member session=%llu entity=%u resource=%llx descriptor=%llx,%llx,%llx current_identity_bracket=1 native_forwarding_unproved=1",capture.evidence.member.session,capture.evidence.member.entity,(unsigned long long)first.resource,binding_u64(capture.evidence.descriptor),binding_u64(capture.evidence.descriptor+8),binding_u64(capture.evidence.descriptor+16));consumer_line(ticket,run,9,line);
  }
  if(consumer_log_truncated)result=ECD_REFUSED;else consumer_line(ticket,run,10,"END sample_complete=1 native_forwarding_unproved=1");
 }__except(EXCEPTION_EXECUTE_HANDLER){result=ECD_REFUSED;}}__finally{consumer_observation_busy=0;}
 return result;
}
