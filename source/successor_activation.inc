/* One current successor's selection capability, not removal permission. */
#include "successor_helper.h"
typedef struct EifSuccessorActivation {
 unsigned phase,result,helper_result;NativeOwnedSelection coordinator;
 InventorySlotHandle handle;uint64_t registration;EifRemovalOperation* operation;
} EifSuccessorActivation;
static EifSuccessorActivation eif_successor_activation;
static NativeOwnedSelection* cand_selection_current(void){return ro_owner_thread()?cand_current_nsc:&cand_initial_nsc;}
static int esa_identity(void){
 EifPickupSuccessorOwner* joined=&eif_pickup_successor;EifOwnerRemoval* work;
 if(!ro_owner_thread()||joined->phase!=EIO_DONE||joined->result!=EIO_JOINED||
    eif_current_operation!=&joined->operation||joined->consumers.result!=ECR_METADATA_READY||joined->consumers.steps!=63||
    (work=eif_current_operation->work)!=&joined->registration.work||!work->bound||work->phase!=EOW_FRESH||
    work->scope.registry||work->before.registration||work->bound_epoch!=cand_session.epoch_cell||
    work->bound_identity.registry!=cand_registry()||work->bound_identity.state!=&CAND_SLOT||
    work->bound_identity.registration!=CAND_SLOT.registration||work->bound_identity.member!=CAND_SLOT.evidence.member.entity||
    !imr_handle_equal(work->bound_identity.handle,cand_presentation.handle)||
    mcr_load(&cand_presentation_current)!=&joined->member||atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired)||
    cand.stopped||cand_session.runtime.retired||cand_session.retired||
    hpc_owner_generation_uncertain()||!hpc_owner_admission_idle()||!npg_bound(&hpc.platform)||
    hpc.platform.generation.registry!=cand_registry()||!imr_handle_equal(hpc.platform.generation.handle,cand_presentation.handle))return 0;
 return 1;
}
static unsigned eif_successor_validate(unsigned admitted_pending){
 EifSuccessorActivation* activation=&eif_successor_activation;NativeOwnedSelection* old;
 EifOwnerCaptureContext before={0},after={0};ActiveMemberSdk context;DpaSample sample;NscOps ops;
 ExtraPlatformCapture pending_before={0},pending_after={0};
 EifOwnerRemoval* work;ErnRuntime* runtime;const AsrConfig* source;unsigned reason,result;
 if(!ro_owner_thread())return ESA_REFUSED;
 if(activation->phase==ESA_CHECKING)return ESA_BUSY;
 if(!esa_identity())return ESA_IDENTITY;
 work=eif_current_operation->work;runtime=eif_pickup_successor.old->work->runtime;
 source=&eif_pickup_successor.old->work->before.source;
 if(!runtime||runtime->scope||runtime->capture||runtime->user||runtime->application_returned||
    runtime->inflight||runtime->uncertain||ern_active||!ern_effect_thread_current(runtime))return ESA_SOURCE;
 if(activation->phase==ESA_READY){
  if(cand_current_nsc!=&activation->coordinator||activation->operation!=eif_current_operation||activation->registration!=CAND_SLOT.registration||
     !imr_handle_equal(activation->handle,cand_presentation.handle)||!cand.activation_ok||!cand.nsc_ready)return ESA_IDENTITY;
  if((!admitted_pending&&(nsc_outstanding(cand_current_nsc)||CAND_ENTRY.active))||ro_depth||hic_action_owner.callbacks||hic_hud_depth)return ESA_BUSY;
  /* CHECKING excludes nested request admission across the SDK callbacks. Restore
   * READY even on an exception; refusal consumes no activation or entry attempt. */
  activation->phase=ESA_CHECKING;result=ESA_HELPER;
  __try{
   if(admitted_pending&&!dis_capture_bound(&cand_session,&pending_before))__leave;
   if(!dis_startup_ok(&cand_session)||!dis_active_context(&cand_session,&context)) __leave;
   reason=admitted_pending?active_call_pending_session_ready(cand_registry(),&activation->handle,&context,&CAND_ENTRY):
    active_call_registration_ready(cand_registry(),&activation->handle,&context);
   if(reason!=ACB_DONE){result=reason==ACB_BUSY?ESA_BUSY:ESA_HELPER; __leave;}
   if(admitted_pending&&(!dis_capture_bound(&cand_session,&pending_after)||
      !entity_instance_equal(&pending_before.evidence.owner.instance,&pending_after.evidence.owner.instance)||
      !entity_instance_equal(&pending_before.evidence.member,&pending_after.evidence.member)||
      memcmp(pending_before.evidence.descriptor,pending_after.evidence.descriptor,24)||
      pending_before.evidence.parent!=pending_after.evidence.parent||pending_after.evidence.parent!=pending_after.inventory.avatar||
      pending_before.inventory.roots[2]!=pending_after.inventory.roots[2]||pending_before.inventory.active_selector!=pending_after.inventory.active_selector||
      pending_before.inventory.held!=pending_after.inventory.held)) {result=ESA_SOURCE;__leave;}
   if(!esa_identity()||cand_current_nsc!=&activation->coordinator||activation->operation!=eif_current_operation||
      activation->registration!=CAND_SLOT.registration||!imr_handle_equal(activation->handle,cand_presentation.handle)||
      !cand.activation_ok||!cand.nsc_ready||(!admitted_pending&&(nsc_outstanding(cand_current_nsc)||CAND_ENTRY.active))||
      ro_depth||hic_action_owner.callbacks||hic_hud_depth||!dis_startup_ok(&cand_session)) {result=ESA_IDENTITY; __leave;}
   if(runtime!=eif_pickup_successor.old->work->runtime||runtime->scope||runtime->capture||runtime->user||runtime->application_returned||
      runtime->inflight||runtime->uncertain||ern_active||!ern_effect_thread_current(runtime)||
      context.slot!=&cand_session.runtime.extra||context.scope.api!=cand_session.runtime.api||context.scope.mod!=cand_session.runtime.mod||
      context.scope.game!=cand_session.runtime.platform.game||context.scope.exe!=cand_session.runtime.platform.exe||
      context.scope.game_size!=cand_session.runtime.platform.game_size||context.scope.exe_size!=cand_session.runtime.platform.exe_size||
      context.scope.epoch!=&cand_session.epoch_cell||context.scope.thread!=cand_session.thread) {result=ESA_SOURCE; __leave;}
   result=ESA_ENABLED;
  }__finally{activation->phase=ESA_READY;}
  return result;
 }
 if(activation->phase!=ESA_FRESH)return activation->result;
 if(!dis_startup_ok(&cand_session))return ESA_STARTUP;
 old=cand_current_nsc;
 if(nsc_outstanding(old)||CAND_ENTRY.active||ro_depth||hic_action_owner.callbacks||hic_hud_depth)return ESA_BUSY;
 if((old->state!=NSC_IDLE&&old->state!=NSC_COMMITTED)||old->slot!=&CAND_SLOT||old->entry!=&CAND_ENTRY||
    old->epoch!=cand_session.epoch_cell||old->thread!=GetCurrentThreadId()||cand.activation_ok||cand.nsc_ready)return ESA_IDENTITY;
 activation->phase=ESA_CHECKING;
 if(eif_capture_removal_owner_context(&work->bound_identity,&before,&reason)!=EIF_OC_CAPTURED||
    before.member.parent!=before.actor)goto source_refused;
 {ExtraPlatformCapture current={0};
  if(!dis_capture_bound(&cand_session,&current)||!dpo_sample_from_capture(&current,&sample)||
     !dis_pickup_current_sample(&cand_session,&sample))goto source_refused;
 }
 if(!before.registration||before.member.parent!=before.actor||!dis_active_context(&cand_session,&context)||
    eif_capture_removal_owner_context(&work->bound_identity,&after,&reason)!=EIF_OC_CAPTURED||
    !esa_identity()||cand_current_nsc!=old||nsc_outstanding(old)||CAND_ENTRY.active||ro_depth||hic_action_owner.callbacks||hic_hud_depth||
    !entity_instance_equal(&before.member.instance,&after.member.instance)||memcmp(before.member.descriptor,after.member.descriptor,24)||
    after.member.parent!=after.actor||after.registration!=work->bound_identity.registration||
    after.source.api!=source->api||after.source.mod!=source->mod||after.source.game!=source->game||after.source.exe!=source->exe||
    after.source.game_size!=source->game_size||after.source.exe_size!=source->exe_size||after.source.epoch_cell!=source->epoch_cell||
    after.source.epoch!=source->epoch||after.source.actor!=source->actor||after.source.inventory_manager!=source->inventory_manager||
    eif_removal_return_match(runtime,eif_framework_root_api(after.source.api,NULL),after.source.mod,after.source.game,after.source.game_size)!=0x7f||
    runtime->scope||runtime->inflight||runtime->uncertain||ern_active||!dis_startup_ok(&cand_session))goto source_refused;
 ops=(NscOps){&activation->coordinator,cand_nsc_capture,cand_nsc_now,cand_nsc_thread,cand_boundary};
 if(!nsc_init(&activation->coordinator,&CAND_SLOT,&CAND_ENTRY,&ops,GetCurrentThreadId(),cand_session.epoch_cell,CAND_REQUEST_TIMEOUT_MS))goto source_refused;
 result=active_call_arm_registration(cand_registry(),&work->bound_identity.handle,&context);activation->helper_result=result;
 if(result!=ACB_DONE){activation->phase=ESA_FAILED;activation->result=ESA_HELPER;return activation->result;}
 /* No SDK/log/native/callback after real validated arm and before capability
  * publication. Old coordinator/work/setup/permission stay resident. */
 activation->handle=work->bound_identity.handle;activation->registration=work->bound_identity.registration;activation->operation=eif_current_operation;
 cand_current_nsc=&activation->coordinator;cand.nsc_ready=1;cand.activation_ok=1;
 activation->phase=ESA_READY;activation->result=ESA_ENABLED;return ESA_ENABLED;
source_refused:
 activation->phase=ESA_FAILED;activation->result=ESA_SOURCE;return activation->result;
}

/* A new request still uses203's non-outstanding admission. Existing pending
 * retarget uses the SAME session/provider query, with its immutable request
 * retained across callbacks. No activation/rearm/reset is performed here. */
static unsigned eif_successor_activate(void){return eif_successor_validate(0);}
static unsigned eif_successor_pending_ready(void){
 NativeOwnedSelection saved;ExtraSelectionEntry entry;unsigned result;
 if(!ro_owner_thread())return ESA_REFUSED;
 if(eif_successor_activation.phase==ESA_CHECKING)return ESA_BUSY;
 if(eif_successor_activation.phase!=ESA_READY)return ESA_IDENTITY;
 if(cand_current_nsc!=&eif_successor_activation.coordinator)return ESA_IDENTITY;
 if(cand_current_nsc->state==NSC_COMMITTED)return eif_successor_activate();
 if(cand_current_nsc->state!=NSC_WAITING_NATIVE||!CAND_ENTRY.active||
    cand_current_nsc->entry!=&CAND_ENTRY||cand_current_nsc->slot!=&CAND_SLOT||
    CAND_ENTRY.token!=cand_current_nsc->token||CAND_ENTRY.registration!=cand_current_nsc->registration)return ESA_BUSY;
 saved=*cand_current_nsc;entry=CAND_ENTRY;
 result=eif_successor_validate(1);
 if(result!=ESA_ENABLED)return result;
 if(cand_current_nsc!=&eif_successor_activation.coordinator||
    memcmp(&saved,cand_current_nsc,sizeof saved)||memcmp(&entry,&CAND_ENTRY,sizeof entry))return ESA_IDENTITY;
 return ESA_ENABLED;
}

static int eif_successor_input_busy(void){return !ro_owner_thread()||eif_successor_activation.phase==ESA_CHECKING;}
