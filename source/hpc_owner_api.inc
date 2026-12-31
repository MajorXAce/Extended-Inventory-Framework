/* Narrow owner boundary to the ONE existing hpc/native pickup pipeline. */
static int hpc_owner_admission_idle(void){
 unsigned i;const NpaGuard* g=&hpc.platform.admission;
 if(!dpr_owner(&cand_session.runtime)||!hpc.prepared||g->thread!=GetCurrentThreadId()||g->closed||g->lost)return 0;
 for(i=0;i<NPA_CAPACITY;++i)if(g->borrows[i].used)return 0;
 return 1;
}
static unsigned hpc_owner_release_generation(InventoryMembershipRegistry* registry,
 EmdLedger* ledger,const EmdReceipt* receipt,NppGenerationOutput* output){
 unsigned closed;
 if(!hpc.prepared||hpc.platform.runtime!=&cand_session.runtime||!dpr_owner(&cand_session.runtime))return NPG_REFUSED;
 closed=npa_close(&hpc.platform.admission);
 if(closed==NPA_UNCERTAIN)return NPG_UNCERTAIN;
 if(closed==NPA_REFUSED)return NPG_REFUSED;
 if(closed!=NPA_DRAINED)return NPG_BUSY;
 return npg_commit(&hpc.platform,registry,ledger,receipt,output);
}
static int hpc_owner_generation_uncertain(void){
 if(!dpr_owner(&cand_session.runtime))return 1;
 return !hpc.prepared||hpc.platform.retired||cand_session.runtime.retired||
  hpc.platform.callbacks.poisoned||hpc.platform.admission.lost||
  cand_session.runtime.adapter.transaction.phase==DP_TERMINAL;
}
static int hpc_owner_successor_ready(const EmdLedger* ledger,const EmdReceipt* receipt){
 return hpc_owner_admission_idle()&&hpc.platform.runtime==&cand_session.runtime&&npg_bound(&hpc.platform)&&
  hpc.platform.generation.commits&&!hpc.platform.generation.registry&&ledger&&receipt&&ledger->consumed&&
  !ledger->uncertain&&emd_receipt_equal(receipt,&ledger->last)&&
  emd_receipt_equal(receipt,&hpc.platform.generation.previous.released)&&
  hpc.platform.runtime->extra.registration==hpc.platform.generation.previous.next_registration;
}
static unsigned hpc_owner_register_successor(const MemberPresentation* old,MemberPresentation* next,
 const EmdLedger* ledger,const EmdReceipt* receipt,const ExtraSlotEvidence* current){
 unsigned result;
 if(!hpc_owner_successor_ready(ledger,receipt))return PMS_REFUSED;
 result=pms_bind_successor(&hpc.platform,old,next,&CAND_ENTRY,ledger,receipt,current);
 if(result!=PMS_REGISTERED)return result;
 return npg_associate(&hpc.platform,cand_registry(),next->handle,current)?PMS_REGISTERED:PMS_RETAINED;
}
