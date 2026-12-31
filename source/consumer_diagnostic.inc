/* Preparation only: owner-local bounded scalar query; no SDK/native reads or effects. */
typedef struct EifConsumerDiagnostic {
 InventorySlotHandle presentation_handle,history_handle;uint64_t coordinator_token,entry_token;unsigned requested,outgoing;
 unsigned pickup_phase,pickup_member,slot_phase,slot_active,slot_member;
 uint64_t pickup_token,slot_registration,nsc_registration;
 unsigned owner_phase,owner_result,generation_result,presentation_result,turnover_result,binding_result,consumer_steps,consumer_failed,current_operation_new,current_presentation_new;
 unsigned old_work_phase,old_post_state,old_post_outcome,old_post_steps,old_release_outcome,old_release_steps,ledger_consumed,runtime_scope,runtime_inflight,runtime_uncertain;
 unsigned activation_phase,current_coordinator_new,nsc_state,nsc_requests,nsc_commits;
 unsigned history_closed,history_enabled,history_handovers,history_failed,history_ready,history_guard_word,history_inflight;
 uint64_t history_registration;uintptr_t history_record;
 unsigned row_suspended,row_enabled,exit_slot0_withdrawn,presenter_not_drained;
 EifBindingDiagnostic binder_trace;EifOldBindingDiagnostic old_binder_trace;
 unsigned selector9_refused,state_retired,original_requests,retired_refusals;
} EifConsumerDiagnostic;
static unsigned consumer_diagnostic(EifConsumerDiagnostic* out){
 EifConsumerDiagnostic d={0};if(!out||!ro_owner_thread())return 0;
 d.presentation_handle=cand_presentation.handle;d.history_handle=hic_removal.handle;d.coordinator_token=cand_nsc.token;d.entry_token=CAND_ENTRY.token;d.requested=cand_nsc.requested;d.outgoing=cand_nsc.outgoing;
 d.pickup_phase=cand_session.runtime.adapter.transaction.phase;d.pickup_token=cand_session.runtime.adapter.token;d.pickup_member=hpc.platform.completion.member;
 d.slot_phase=CAND_SLOT.phase;d.slot_active=CAND_SLOT.active;d.slot_member=CAND_SLOT.evidence.member.entity;d.slot_registration=CAND_SLOT.registration;
 d.owner_phase=eif_pickup_successor.phase;d.owner_result=eif_pickup_successor.result;d.consumer_steps=eif_pickup_successor.consumers.steps;d.consumer_failed=eif_pickup_successor.consumers.failed;
 d.generation_result=eif_pickup_successor.generation_result;d.presentation_result=eif_pickup_successor.presentation_result;d.turnover_result=eif_pickup_successor.turnover_result;d.binding_result=eif_pickup_successor.binding_result;
 d.old_work_phase=eif_initial_operation.work->phase;d.old_post_state=(unsigned)InterlockedCompareExchange(&eif_initial_operation.post->state,0,0);d.old_post_outcome=eif_initial_operation.post->outcome;d.old_post_steps=eif_initial_operation.post->steps;
 d.old_release_outcome=eif_initial_operation.release->outcome;d.old_release_steps=eif_initial_operation.release->steps;d.ledger_consumed=eif_state_release_ledger.consumed;
 if(eif_initial_operation.work->runtime){d.runtime_scope=eif_initial_operation.work->runtime->scope!=NULL;d.runtime_inflight=eif_initial_operation.work->runtime->inflight;d.runtime_uncertain=eif_initial_operation.work->runtime->uncertain;}
 d.current_operation_new=eif_current_operation==&eif_pickup_successor.operation;d.current_presentation_new=mcr_load(&cand_presentation_current)==&eif_pickup_successor.member;
 d.activation_phase=eif_successor_activation.phase;d.current_coordinator_new=cand_current_nsc==&eif_successor_activation.coordinator;
 d.nsc_state=cand_nsc.state;d.nsc_requests=cand_nsc.requests;d.nsc_commits=cand_nsc.commits;d.nsc_registration=cand_nsc.registration;
 d.history_closed=(unsigned)hic_history_suspended();d.history_enabled=(unsigned)InterlockedCompareExchange(&hic.enabled,0,0);d.history_handovers=hic_handovers;d.history_failed=hic.failed;
 d.history_ready=(unsigned)atomic_load(&hic.admission.ready);d.history_registration=hic_removal.registration;d.history_record=hic_removal.record;
 d.history_guard_word=(unsigned)hrg_state(&hic_readers);d.history_inflight=hrg_in_flight(&hic_readers);
 d.row_suspended=nsx.suspended;d.row_enabled=(unsigned)InterlockedCompareExchange(&nsx.enabled,0,0);
 d.exit_slot0_withdrawn=ael.runtime.withdrawn[0];d.presenter_not_drained=(unsigned)!cpr_drained(&cand_presenter_readers);
 d.selector9_refused=(unsigned)eif_selector_retired(cand_registry(),9,cand_registry()->owner.binding.owner);d.state_retired=(unsigned)eif_state_retired(cand_registry(),&CAND_SLOT);
 d.binder_trace=eif_binding_diagnostic;d.old_binder_trace=erb_old_diagnostic;
 d.original_requests=ro_requests;d.retired_refusals=eif_retired_refusals;*out=d;return 1;
}
