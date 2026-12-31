/* Owner-local consumer closure only. Caller's separate competing-work/source
 * gate must precede this operation; CLOSED is NOT native-effect permission.
 * No native calls, retirement, rebind, rollback, wait or automatic retry. */
enum {ERC_REFUSED=0,ERC_BUSY,ERC_CLOSED,ERC_UNCERTAIN,ERC_ENCLOSURE_UNQUALIFIED};
typedef struct ErcConsumers {
 InventorySlotHandle handle;uint64_t registration;uint32_t member;
 unsigned history,row,exit_replay,presenter,active;
} ErcConsumers;
static unsigned erc_withdraw_consumers(const InventorySlotHandle* handle,const ExtraSlotEvidence* current,ErcConsumers* output)
{
 InventoryMembershipRegistry* registry=cand_registry();
 InventoryMemberQuery query={0};InventoryMemberResult member={0};ErcConsumers result={0};
 NativeRowSuspensionIdentity row;AerWithdrawalIdentity exit;
 if(!handle||!current||!output||!ro_owner_thread()||cand.stopped||cand_session.runtime.retired||
    InterlockedCompareExchange(&cand_session.retired,0,0)||!cand.activation_ok||
    InterlockedCompareExchange(&cand_session.activation,0,0)!=DIS_ACTIVE||
    !InterlockedCompareExchange(&cand_session.bind_attempted,0,0)||
    !InterlockedCompareExchange(&cand_presentation_initialized,0,0)||!cand_presentation.bound_once||
    atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired)||
    registry->retired||registry->thread!=GetCurrentThreadId()||registry->session!=cand_session.epoch_cell||
    handle->index>=IMR_CAPACITY||registry->entries[handle->index].state!=&CAND_SLOT||
    registry->entries[handle->index].transition!=&CAND_ENTRY)return ERC_REFUSED;
 query=(InventoryMemberQuery){IMR_OWNED,registry->owner.binding.owner,registry->entries[handle->index].selector,0,GetCurrentThreadId(),1,cand_session.epoch_cell};
 if(imr_lookup(registry,&query,handle,current,&member)!=IMR_MEMBER||
    !imr_handle_equal(cand_presentation.handle,*handle)||cand_presentation.registration!=member.member_registration||
    cand_presenter_readers.lifecycle!=&cand_presentation||cand_presenter_readers.owner_thread!=GetCurrentThreadId()||
    cand_presenter_readers.owner!=query.owner||cand_presenter_readers.epoch!=registry->session||
    cand_presenter_readers.registration!=member.member_registration||cand_presenter_readers.terminal||
    !hic.bound||hic.admission.registry!=registry||!nsx.bound||nsx.resolver.registry!=registry||
    !ael.startup_ok||!ael.runtime.bound||ael.runtime.binding.registry!=registry)return ERC_REFUSED;
 result.handle=*handle;result.registration=member.member_registration;result.member=member.member;
 row=(NativeRowSuspensionIdentity){registry,&CAND_SLOT,*handle,member.member_registration,member.member,GetCurrentThreadId()};
 exit=(AerWithdrawalIdentity){registry,&CAND_SLOT,*handle,member.member_registration,member.member,GetCurrentThreadId()};
 /* Publication is withdrawn and reader admission closed before other closures.
  * A producer may retain data, but closed admission prevents new consumers. */
 atomic_store(&cand_presentation.ready,0);
 result.presenter=(unsigned)cpr_withdraw(&cand_presenter_readers);
 result.history=hic_history_withdraw(handle,current);
 result.row=nsx_suspend_member(&row);
 result.exit_replay=ael_withdraw_member(&exit);
 /* This module's active binding is one-shot via the validated DIS_ACTIVE session.
  * disable closes actual resolver admission; a busy resolver retains its context. */
 result.active=(unsigned)active_call_disable();
 *output=result;
 if(!result.history||result.row==NSX_SUSPEND_REFUSED||result.row==NSX_SUSPEND_TERMINAL||
    result.exit_replay==AER_WITHDRAW_REFUSED||result.exit_replay==AER_WITHDRAW_TERMINAL)return ERC_UNCERTAIN;
 if(result.history==2||result.row==NSX_SUSPEND_BUSY||result.exit_replay==AER_WITHDRAW_BUSY||
    !result.presenter||!result.active||!cpr_drained(&cand_presenter_readers))return ERC_BUSY;
 return ERC_CLOSED; /* five local admissions closed, all storage retained */
}

/* Join the actual read-only pending query to the actual local closures.
 * Unknown native/foreign intervals stay explicit in the preflight report.
 * This still supplies no release/retirement or source/SDK admission. */
static unsigned erc_before_member_removal(const EifPreflightIdentity* identity,const ExtraSlotEvidence* current,
 unsigned enclosure,EifPreflightReport* pending,ErcConsumers* consumers)
{
 EifPreflightReport observed={0};unsigned result;
 if(!consumers)return ERC_REFUSED;
 result=eif_removal_preflight(identity,current,enclosure,&observed);
 if(pending)*pending=observed;
 if(result==EIF_PF_REFUSED_IDENTITY)return ERC_REFUSED;
 if(result==EIF_PF_BUSY)return ERC_BUSY;
 if(result!=EIF_PF_LOCAL_READY)return ERC_UNCERTAIN;
 /* These closure methods cannot withdraw an enclosing live history borrower.
  * Do not partly close another native operation merely because the query can
  * describe its depth. Broader source enclosures need their own handoff contract. */
 if(enclosure!=EIF_ENCLOSE_NONE)return ERC_ENCLOSURE_UNQUALIFIED;
 result=erc_withdraw_consumers(&identity->handle,current,consumers);
 if(result!=ERC_CLOSED)return result;
 /* Closure calls are not a promise that terminal/pending state stayed current. */
 result=eif_removal_preflight(identity,current,enclosure,&observed);
 if(pending)*pending=observed;
 if(result==EIF_PF_REFUSED_IDENTITY)return ERC_REFUSED;
 if(result==EIF_PF_BUSY)return ERC_BUSY;
 return result==EIF_PF_LOCAL_READY?ERC_CLOSED:ERC_UNCERTAIN;
}
