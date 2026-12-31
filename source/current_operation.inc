/* Owner-only current operation pointer. Foreign entry getters return the
 * immutable initial address without reading the mutable current pointer. */
typedef struct EifRemovalOperation {
 EifOwnerRemoval* work;EifReleaseOnlyAttempt* release;EifPostReturnCaller* post;
} EifRemovalOperation;
static EifRemovalOperation eif_initial_operation={&eif_initial_owner_removal,&eif_initial_release_only_attempt,&eif_initial_post_return};
static EifRemovalOperation* eif_current_operation=&eif_initial_operation;
static EifOwnerRemoval* eif_operation_work(void){return ro_owner_thread()?eif_current_operation->work:&eif_initial_owner_removal;}
static EifReleaseOnlyAttempt* eif_operation_release(void){return ro_owner_thread()?eif_current_operation->release:&eif_initial_release_only_attempt;}
static EifPostReturnCaller* eif_operation_post(void){return ro_owner_thread()?eif_current_operation->post:&eif_initial_post_return;}

enum {EIO_IDLE=0,EIO_DRAIN,EIO_PICKUP,EIO_JOINING,EIO_DONE,EIO_FAILED,EIO_PARTIAL};
enum {EIO_WAIT=0,EIO_PROGRESS,EIO_JOINED,EIO_REFUSED,EIO_RETAINED};
typedef struct EifPickupSuccessorOwner {
 unsigned phase,result,generation_result,presentation_result,turnover_result,binding_result;
 EifRemovalOperation* old;MemberPresentation* prior;NppGenerationOutput generation;
 MemberPresentation member;EifSuccessorRegistration registration;
 EifReleaseOnlyAttempt release;EifPostReturnCaller post;EifRemovalOperation operation;
 EifConsumerResumeReport consumers;
} EifPickupSuccessorOwner;
static EifPickupSuccessorOwner eif_pickup_successor;
static unsigned eif_owner_pickup_successor(unsigned mission){
 EifPickupSuccessorOwner* next=&eif_pickup_successor;EifRemovalOperation* old;
 ExtraPlatformCapture current={0},again={0};ActiveMemberSdk context;unsigned result;
 if(!ro_owner_thread()||!mission)return EIO_WAIT;
 if(next->phase==EIO_JOINING)return EIO_WAIT; /* SDK reentry: no state read/write beyond source phase */
 if(next->phase==EIO_DONE)return EIO_JOINED;
 if(next->phase==EIO_FAILED||next->phase==EIO_PARTIAL)return next->result;
 if(next->phase==EIO_IDLE){
  old=eif_current_operation;
  if(old!=&eif_initial_operation||old->post->state!=EIF_PRC_DONE||old->post->outcome!=EIF_RO_RELEASED||
     old->release->ledger!=&eif_state_release_ledger||
     old->post->steps!=15||old->release->outcome!=EIF_RO_RELEASED||old->release->steps!=15||
     old->work->phase!=EOW_COMMITTED||!eif_ro_same(old->release,&old->work->identity,old->work->runtime)||
     !emd_receipt_equal(&old->post->report.receipt,&old->release->receipt)||
     eif_removal_return_state(old->work->runtime,eif_framework_root_api(old->work->before.source.api,NULL),
       old->work->before.source.mod,old->work->before.source.game,old->work->before.source.game_size)!=EIF_RETURN_RETURNED)return EIO_WAIT;
  next->old=old;next->prior=&cand_presentation;next->phase=EIO_DRAIN;
 }
 old=next->old;
 if(eif_current_operation!=old)return EIO_REFUSED;
 if(next->phase==EIO_DRAIN){
  result=hpc_owner_release_generation(cand_registry(),old->release->ledger,&old->release->receipt,&next->generation);
  next->generation_result=result;
  if(result==NPG_BUSY)return EIO_WAIT; /* existing admitted frames may leave while closed */
  if(result!=NPG_OK){next->phase=EIO_FAILED;next->result=EIO_REFUSED;return next->result;}
  next->phase=EIO_PICKUP;return EIO_PROGRESS;
 }
 if(hpc_owner_generation_uncertain()){next->phase=EIO_FAILED;next->result=EIO_REFUSED;return next->result;}
 if(!hpc_owner_successor_ready(old->release->ledger,&old->release->receipt))return EIO_WAIT;
 next->phase=EIO_JOINING;
 if(!dis_capture_bound(&cand_session,&current)||!dis_active_context(&cand_session,&context)||
    !dis_capture_bound(&cand_session,&again)||!extra_slot_current(&CAND_SLOT,&again.evidence)||
    !entity_instance_equal(&current.evidence.member,&again.evidence.member)||
    !snapshot_binding_equal(&current.evidence.owner.binding,&again.evidence.owner.binding)||
    memcmp(current.evidence.descriptor,again.evidence.descriptor,24)||
    cand_session.epoch_cell!=old->work->before.source.epoch||
    cand_session.runtime.platform.epoch!=cand_session.epoch_cell||
    !hpc_owner_successor_ready(old->release->ledger,&old->release->receipt))goto fail;
 result=hpc_owner_register_successor(next->prior,&next->member,old->release->ledger,&old->release->receipt,&again.evidence);
 next->presentation_result=result;if(result!=PMS_REGISTERED)goto partial;
 result=eif_turnover_departure(cand_registry(),GetCurrentThreadId(),old->work->runtime,
  old->release->ledger,&old->release->receipt,next->member.handle,&CAND_SLOT,&again.evidence);
 next->turnover_result=result;if(result!=EIF_DT_OK)goto partial;
 result=eif_bind_successor_registration(&next->registration,&next->member);
 next->binding_result=result;if(result!=ERB_REGISTERED)goto partial;
 if(!hpc_owner_admission_idle())goto partial;
 result=eif_consumer_resume(next->prior,&next->member,old->release->ledger,&old->release->receipt,
  &again.evidence,&context,&next->consumers);
 if(result!=ECR_METADATA_READY)goto partial;
 /* Consumer tail and operation publication contain no SDK/log/native call.
  * New per-operation release/caller state has never been used or exposed. */
 if(next->registration.work.phase!=EOW_FRESH||!next->registration.work.bound||
    !imr_handle_equal(next->registration.work.bound_identity.handle,cand_presentation.handle)||
    old->work->runtime->scope||old->work->runtime->capture||old->work->runtime->user||old->work->runtime->application_returned||
    next->release.used||next->post.state!=EIF_PRC_IDLE||eif_current_operation!=old)goto partial;
 next->release.ledger=old->release->ledger;
 next->operation=(EifRemovalOperation){&next->registration.work,&next->release,&next->post};
 eif_current_operation=&next->operation;next->phase=EIO_DONE;next->result=EIO_JOINED;
 return EIO_JOINED;
fail:
 next->phase=EIO_FAILED;next->result=EIO_REFUSED;return next->result;
partial:
 next->phase=EIO_PARTIAL;next->result=EIO_RETAINED;return next->result;
}

/* A closed action-record namespace may outlive its released member. Prove that
 * exact historical closure before preserving an unrelated ordinary native call.
 * This is local metadata only: no capture, callback, reopen or effect grant. */
static int eif_history_departure_matches(const EifDepartedRegistration* d,const EifOwnerRemoval* work,const EmdReceipt* receipt){
 return InterlockedCompareExchange((volatile LONG*)&d->committed,0,0)&&
  d->registry==work->identity.registry&&d->state==work->identity.state&&d->runtime_identity==work->runtime&&d->scope_identity==&work->scope&&
  imr_handle_equal(d->handle,work->identity.handle)&&d->registration==receipt->registration&&d->member==receipt->member&&d->selector==receipt->selector&&
  d->epoch==work->bound_epoch&&d->kind==work->departure.kind&&d->commit_serial&&d->commit_serial<=eif_departed_commits;
}
static int eif_retired_history_native(void* record,uint32_t requested){
 const InventoryMembershipRegistry* registry;const EifRemovalOperation* operation;
 const EifOwnerRemoval* work;const EifReleaseOnlyAttempt* attempt;const EifPostReturnCaller* post;
 const EmdReceipt* receipt;const MemberPresentation* prior;const NppGenerationOutput* generation;const InventoryRegistryEntry* ended;
 if(!ro_owner_thread()||requested<1||requested>3||!hic_history_suspended()||hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||
    (uintptr_t)record!=hic_removal.record||(uintptr_t)record!=hic.lifetime.record||
    hic_action_owner.callbacks!=1||hic.lifetime.active||hic.lifetime.scope.busy||hic.lifetime.scope.open||hic_retarget.active||ro_depth||
    nah.attempted||nar.waiting||nrr.adapter.prepared||CAND_ENTRY.active||nsc_outstanding(&cand_nsc)||CAND_SLOT.active)return 0;
 registry=cand_registry();operation=eif_current_operation;work=operation->work;attempt=operation->release;post=operation->post;prior=&cand_presentation;
 if(!work||!attempt||!post||registry->retired||registry->thread!=GetCurrentThreadId()||
    hic_removal.registry!=registry||hic_removal.handle.index>=IMR_CAPACITY||
    work->phase!=EOW_COMMITTED||work->departure.result!=EIF_DC_COMMITTED||!work->bound||
    work->identity.registry!=registry||work->identity.state!=&CAND_SLOT||work->identity.thread!=GetCurrentThreadId()||
    !imr_handle_equal(work->identity.handle,hic_removal.handle)||work->identity.registration!=hic_removal.registration||work->identity.member!=hic_removal.member||
    work->bound_epoch!=cand_session.epoch_cell||!imr_handle_equal(work->bound_identity.handle,work->identity.handle)||
    work->bound_identity.registry!=registry||work->bound_identity.state!=&CAND_SLOT||work->bound_identity.registration!=work->identity.registration||
    work->bound_identity.member!=work->identity.member||work->bound_identity.thread!=work->identity.thread||
    work->before.registration!=work->identity.registration||work->before.member_entity!=work->identity.member||!imr_handle_equal(work->before.handle,work->identity.handle)||!eif_fro_source(&work->before)||
    !work->runtime||work->runtime->uncertain||work->runtime->inflight||ern_active||
    eif_removal_return_match(work->runtime,eif_framework_root_api(work->before.source.api,NULL),work->before.source.mod,
      work->before.source.game,work->before.source.game_size)!=0x7f||work->scope.phase!=ERA_APPLICATION_RETURNED)return 0;
 if((work->runtime->scope&& (work->runtime->scope!=&work->scope||work->runtime->user!=work||
     work->runtime->capture!=eif_owner_removal_capture||work->runtime->application_returned!=eif_owner_removal_returned))||
    (!work->runtime->scope&&(work->runtime->user||work->runtime->capture||work->runtime->application_returned)))return 0;
 if(prior->session!=&cand_member_session||!prior->initialized||!prior->session->bound||atomic_load(&prior->session->shutdown)||prior->session->registry!=registry||!prior->bound_once||
    !atomic_load(&prior->retired)||atomic_load(&prior->ready)||atomic_load(&prior->blocked)||
    !imr_handle_equal(prior->handle,hic_removal.handle)||prior->registration!=hic_removal.registration||prior->owner!=registry->owner.binding.owner||
    prior->epoch!=cand_session.epoch_cell||prior->thread!=GetCurrentThreadId()||prior->selector!=EIF163_EXTRA_SELECTOR||
    hic.lifetime.thread!=GetCurrentThreadId()||hic.lifetime.owner!=prior->owner||hic.lifetime.session!=prior->epoch)return 0;
 receipt=&attempt->receipt;
 if(!attempt->used||attempt->ledger!=&eif_state_release_ledger||attempt->outcome!=EIF_RO_RELEASED||attempt->steps!=15||
    !eif_ro_same(attempt,&work->identity,work->runtime)||post->state!=EIF_PRC_DONE||post->outcome!=EIF_RO_RELEASED||post->steps!=15||
    post->report.result!=EIF_RO_RELEASED||post->report.steps!=15||!emd_receipt_equal(receipt,&post->report.receipt)||
    !receipt->valid||receipt->session!=registry->session||receipt->incarnation!=registry->incarnation||receipt->owner!=prior->owner||
    receipt->session!=hic_removal.handle.session||receipt->incarnation!=hic_removal.handle.incarnation||receipt->owner!=hic_removal.handle.owner||
    receipt->index!=hic_removal.handle.index||receipt->serial!=hic_removal.handle.serial||receipt->registration!=hic_removal.registration||
    receipt->member!=hic_removal.member||receipt->selector!=prior->selector||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||!attempt->ledger->releases||!attempt->ledger->consumed||attempt->ledger->uncertain||
    !emd_receipt_equal(receipt,&attempt->ledger->last))return 0;
 ended=&registry->entries[receipt->index];if(ended->used&&ended->serial==receipt->serial)return 0;
 if(!eif_history_departure_matches(&eif_departed[receipt->index],work,receipt)&&
    !eif_history_departure_matches(&eif_departed_previous[receipt->index],work,receipt))return 0;
 generation=&hpc.platform.generation.previous;
 return hpc.prepared&&CAND_SLOT.phase==EXTRA_BOUND&&imr_same_owner(registry,&CAND_SLOT.evidence)&&
  hpc.platform.context.owner==registry->owner.binding.owner&&hpc.platform.context.session==registry->session&&
  hpc.platform.runtime==&cand_session.runtime&&hpc_owner_admission_idle()&&npg_bound(&hpc.platform)&&
  hpc.platform.generation.commits&&generation->commit==hpc.platform.generation.commits&&
  emd_receipt_equal(receipt,&generation->released)&&imr_handle_equal(generation->handle,hic_removal.handle)&&
  generation->member.entity==hic_removal.member&&generation->target==&CAND_SLOT&&
  CAND_SLOT.registration==generation->next_registration&&CAND_SLOT.registration!=hic_removal.registration&&
  cand_session.runtime.adapter.token==generation->next_token&&
  eif_apply_disposition(registry,&CAND_SLOT,prior->owner,requested)==EIF_AD_FORWARD;
}
