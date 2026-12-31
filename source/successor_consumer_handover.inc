/* Local metadata handover only. Old/new storage stays resident. The active
 * helper and test equip controls stay disabled; caller owns native readiness. */
#ifndef EIF_SUCCESSOR_CONSUMER_HANDOVER_INC
#define EIF_SUCCESSOR_CONSUMER_HANDOVER_INC
enum {ECR_REFUSED=0,ECR_BUSY,ECR_METADATA_READY,ECR_PARTIAL};
enum {ECR_ACTIVE=1,ECR_CURRENT=2,ECR_HISTORY=4,ECR_ROW=8,ECR_EXIT=16,ECR_PRESENTER=32};
typedef struct EifConsumerResumeReport {unsigned result,steps,failed;} EifConsumerResumeReport;
static unsigned eif_consumer_resume(MemberPresentation* old,MemberPresentation* next,
 const EmdLedger* ledger,const EmdReceipt* receipt,const ExtraSlotEvidence* current,
 const ActiveMemberSdk* context,EifConsumerResumeReport* report)
{
 unsigned result;NativeRowSuspensionIdentity row_old,row_next;AerWithdrawalIdentity exit_old,exit_next;
 InventoryMembershipRegistry* registry=cand_registry();unsigned exit_slot=IMR_CAPACITY;
 if(report)memset(report,0,sizeof *report);
 if(!old||!next||!ledger||!receipt||!current||!context||!report||!ro_owner_thread()||
    cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)||
    mcr_load(&cand_presentation_current)!=old||old==next||old->session!=&cand_member_session||next->session!=old->session||
    !atomic_load(&old->retired)||atomic_load(&old->blocked)||atomic_load(&old->ready)||
    !next->bound_once||atomic_load(&next->blocked)||atomic_load(&next->retired)||atomic_load(&next->ready)||
    next->registration!=CAND_SLOT.registration||next->handle.index>=IMR_CAPACITY||
    registry->entries[next->handle.index].state!=&CAND_SLOT||registry->entries[next->handle.index].transition!=&CAND_ENTRY||
    context->slot!=&CAND_SLOT||!hic_history_suspended()||hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||
    !imr_handle_equal(hic_removal.handle,old->handle)||hic_removal.registration!=old->registration||
    !nsx.bound||nsx.resolver.registry!=registry||!nsx.suspended||nsx.enabled||nsx.blocked||
    !imr_handle_equal(nsx.suspension.handle,old->handle)||nsx.suspension.registration!=old->registration||
    !ael.startup_ok||ael.runtime.binding.registry!=registry||InterlockedCompareExchange(&ael.runtime.blocked,0,0)||
    !ledger->consumed||ledger->uncertain||!receipt->valid||!emd_receipt_equal(receipt,&ledger->last))return ECR_REFUSED;
 for(unsigned i=0;i<ael.runtime.binding.count&&i<IMR_CAPACITY;++i)
  if(imr_handle_equal(ael.runtime.binding.slots[i].handle,old->handle)){exit_slot=i;break;}
 if(exit_slot==IMR_CAPACITY||!ael.runtime.withdrawn[exit_slot]||
    !imr_handle_equal(ael.runtime.retained[exit_slot].handle,old->handle))return ECR_REFUSED;
 if(!hrg_drained(&hic_readers)||hic_action_owner.callbacks||hic.lifetime.active||hic.lifetime.scope.busy||
    hic.lifetime.scope.open||hic_retarget.active||ro_depth||hic_hud_depth||nsx.writer||
    ael.runtime.busy||!cpr_drained(&cand_presenter_readers)||nsc_outstanding(&cand_nsc)||CAND_ENTRY.active){report->result=ECR_BUSY;return ECR_BUSY;}
 row_old=nsx.suspension;exit_old=ael.runtime.retained[exit_slot];
 row_next=(NativeRowSuspensionIdentity){registry,&CAND_SLOT,next->handle,next->registration,current->member.entity,GetCurrentThreadId()};
 exit_next=(AerWithdrawalIdentity){registry,&CAND_SLOT,next->handle,next->registration,current->member.entity,GetCurrentThreadId()};
 /* From here on this is one synchronous owner-local metadata attempt. Existing
  * operations call no SDK/native provider. Never roll back an entered step. */
 cand.activation_ok=0;cand.nsc_ready=0;
 result=active_call_rebind_registration(registry,ledger,receipt,&next->handle,context);
 if(result!=ACB_DONE){
  /* This helper guarantees BUSY/REFUSED did not change its context. All old
   * consumers are still closed; do not turn zero-entry waiting into poison. */
  report->failed=ECR_ACTIVE;report->result=result==ACB_BUSY?ECR_BUSY:ECR_REFUSED;return report->result;
 }
 report->steps|=ECR_ACTIVE;
 if(mcr_switch(&cand_presentation_current,old,next,&cand_presenter_readers,ledger,receipt,current)!=MCR_SWITCHED){report->failed=ECR_CURRENT;goto partial;}
 report->steps|=ECR_CURRENT;
 if(hic_history_handover(&old->handle,&next->handle,current)!=1){report->failed=ECR_HISTORY;goto partial;}
 report->steps|=ECR_HISTORY;
 if(nsx_resume_member(&row_old,&row_next)!=NSX_RESUME_DONE){report->failed=ECR_ROW;goto partial;}
 report->steps|=ECR_ROW;
 if(aer_resume_member(&ael.runtime,&exit_old,&exit_next,ledger,receipt,current)!=AER_RESUME_DONE){report->failed=ECR_EXIT;goto partial;}
 report->steps|=ECR_EXIT;
 if(!cpr_open(&cand_presenter_readers,next,GetCurrentThreadId(),next->epoch,next->registration)){report->failed=ECR_PRESENTER;goto partial;}
 report->steps|=ECR_PRESENTER;report->result=ECR_METADATA_READY;
 return ECR_METADATA_READY; /* No active_call_arm, publication or native selection. */
partial:
 /* Close every local consumer before any logging/callback is possible. Retain
  * changed identities, never reset/retry or pretend the old state is restored. */
 (void)active_call_disable();(void)cpr_withdraw(&cand_presenter_readers);hic_guard();nsx_guard();ael_guard();mp_guard(next);
 report->result=ECR_PARTIAL;return ECR_PARTIAL;
}
#endif
