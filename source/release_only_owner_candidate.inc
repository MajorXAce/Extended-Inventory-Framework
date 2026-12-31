/* One owner-thread release-only attempt over the existing standalone lifecycle.
 * Publication withdrawal precedes entry removal; lifecycle/registry retirement
 * follows removal. All storage and closed consumer identities remain resident. */
#ifndef EIF_RELEASE_ONLY_OWNER_CANDIDATE_INC
#define EIF_RELEASE_ONLY_OWNER_CANDIDATE_INC
enum {EIF_RO_REFUSED=0,EIF_RO_BUSY,EIF_RO_UNKNOWN,EIF_RO_INSIDE,EIF_RO_UNCERTAIN,EIF_RO_RELEASED,EIF_RO_DUPLICATE,EIF_RO_PARTIAL};
enum {EIF_ROR_NONE=0,EIF_ROR_ARGUMENT,EIF_ROR_IDENTITY,EIF_ROR_OBSERVATION,EIF_ROR_LIFECYCLE,EIF_ROR_SIBLING,EIF_ROR_PUBLICATION,EIF_ROR_DEACTIVATE,EIF_ROR_RELEASE,EIF_ROR_RETIRE,EIF_ROR_DRIFT,EIF_ROR_FUNNEL,EIF_ROR_POSTCONDITION};
enum {EIF_RO_WITHDRAWN=1,EIF_RO_INACTIVE=2,EIF_RO_ENTRY_RELEASED=4,EIF_RO_RETIRED=8};
typedef struct EifReleaseOnlyReport {
 unsigned result,reason,previous,steps;EifFreshReleaseReport fresh;
 EifDeactivationReport deactivation;unsigned release_result,retire_result;EmdReceipt receipt;
} EifReleaseOnlyReport;
typedef struct EifReleaseOnlyAttempt {
 unsigned used,outcome,steps;EifPreflightIdentity identity;uint64_t epoch;
 const ErnRuntime* runtime;EmdLedger* ledger;EmdReceipt receipt;
} EifReleaseOnlyAttempt;
static EmdLedger eif_state_release_ledger;
static EifReleaseOnlyAttempt eif_initial_release_only_attempt={.ledger=&eif_state_release_ledger};
static EifReleaseOnlyAttempt* eif_operation_release(void);
#define eif_release_only_attempt (*eif_operation_release())
static unsigned eif_ro_result(EifReleaseOnlyReport* report,unsigned result,unsigned why)
{if(report){report->result=result;report->reason=why;}return result;}
static int eif_ro_same(const EifReleaseOnlyAttempt* attempt,const EifPreflightIdentity* id,const ErnRuntime* runtime)
{
 const EifPreflightIdentity* old=&attempt->identity;
 return attempt->runtime==runtime&&attempt->epoch==cand_session.epoch_cell&&old->registry==id->registry&&old->state==id->state&&
  old->thread==id->thread&&old->registration==id->registration&&old->member==id->member&&imr_handle_equal(old->handle,id->handle);
}
/* Same-registry retirement is safe here only for this sole used entry. No
 * sibling is silently retired, and no synthetic lifecycle set is constructed. */
static unsigned eif_ro_lifecycle(const EifPreflightIdentity* id)
{
 const MemberPresentation* p=&cand_presentation;const InventoryRegistryEntry* entry;unsigned i;
 if(!p->session||id->registry!=p->session->registry||id->state!=&CAND_SLOT||id->handle.index>=IMR_CAPACITY||
    p->thread!=id->thread||p->epoch!=id->handle.session||!p->bound_once||p->registration!=id->registration||
    p->owner!=id->handle.owner||!imr_handle_equal(p->handle,id->handle)||atomic_load(&p->retired)||atomic_load(&p->blocked)||
    p->publication.writer_thread!=id->thread||atomic_load(&p->publication.poison)>UINT64_MAX-2||
    (atomic_load(&p->publication.sequence)&1)||atomic_load(&p->publication.sequence)>UINT64_MAX-4)return EIF_ROR_LIFECYCLE;
 entry=&p->session->registry->entries[id->handle.index];
 if(entry->transition!=&CAND_ENTRY||entry->transition->thread!=id->thread||entry->transition->active)return EIF_ROR_IDENTITY;
 for(i=0;i<IMR_CAPACITY;++i)if(i!=id->handle.index&&p->session->registry->entries[i].used)return EIF_ROR_SIBLING;
 return EIF_ROR_NONE;
}
static unsigned eif_ro_observation_result(unsigned fresh)
{
 if(fresh==EIF_FRO_BUSY)return EIF_RO_BUSY;
 if(fresh==EIF_FRO_INSIDE_FUNNEL)return EIF_RO_INSIDE;
 if(fresh==EIF_FRO_UNCERTAIN)return EIF_RO_UNCERTAIN;
 if(fresh==EIF_FRO_UNKNOWN||fresh==EIF_FRO_PRESENT)return EIF_RO_UNKNOWN;
 return EIF_RO_REFUSED;
}
/* Recheck local identity/closed-drained gates after each metadata step, without
 * invoking SDK/native callbacks or replacing the fresh physical observation. */
static unsigned eif_ro_still_current(const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,const ErnRuntime* runtime,
 const EifFreshReleaseObservation* observed,const EifDcScope* scope)
{
 EifDepartedRegistration current;EifFroCounts counts;unsigned result;
 if(!eif_fro_source(prepared)||eif_fro_committed(id,prepared,&current)!=EIF_FROR_NONE||current.commit_serial!=observed->commit_serial||
    eif_fro_funnel(runtime,id,prepared,&result)!=EIF_FROR_NONE||!eif_dc_scope_same(scope,runtime->scope)||
    cand_registry()->entries[id->handle.index].transition!=&CAND_ENTRY)return 0;
 if(eif_fro_terminal()||eif_fro_closed(id,&result)!=EIF_DCR_NONE||!hrg_drained(&hic_readers)||!cpr_drained(&cand_presenter_readers))return 0;
 eif_fro_counts(&counts);return !counts.actions&&!counts.borrowers;
}
static int eif_ro_released_state(const EifPreflightIdentity* id,const EmdReceipt* receipt)
{
 const InventoryMembershipRegistry* r=cand_registry();unsigned i;
 if(r->retired||CAND_SLOT.phase!=EXTRA_EMPTY||CAND_SLOT.active||CAND_SLOT.handle||CAND_SLOT.registration!=id->registration||
    r->session!=id->handle.session||r->incarnation!=id->handle.incarnation||r->owner.binding.owner!=id->handle.owner||
    !receipt->valid||receipt->session!=id->handle.session||receipt->incarnation!=id->handle.incarnation||receipt->serial!=id->handle.serial||
    receipt->index!=id->handle.index||receipt->owner!=id->handle.owner||receipt->member!=id->member||receipt->registration!=id->registration)return 0;
 for(i=0;i<IMR_CAPACITY;++i)if(r->entries[i].used)return 0;
 return 1;
}
static unsigned eif_release_departed_for(EifReleaseOnlyAttempt* attempt,const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,const ErnRuntime* runtime,EifReleaseOnlyReport* report)
{
 EifDcScope scope;EifFreshReleaseObservation observed;
 EifFreshReleaseReport fresh;EifDepartedRegistration committed;EifDeactivationReport deactivation={0};
 unsigned result,why,scope_result,release_result,retired;
 if(report)memset(report,0,sizeof *report);
 if(!ro_owner_thread()||!attempt||attempt->ledger!=&eif_state_release_ledger||!id||!prepared||!runtime||id->thread!=GetCurrentThreadId())return eif_ro_result(report,EIF_RO_REFUSED,EIF_ROR_ARGUMENT);
 if(attempt->used){
  if(!eif_ro_same(attempt,id,runtime))return eif_ro_result(report,EIF_RO_REFUSED,EIF_ROR_IDENTITY);
  if(report){report->previous=attempt->outcome;report->steps=attempt->steps;report->receipt=attempt->receipt;}
  return eif_ro_result(report,EIF_RO_DUPLICATE,EIF_ROR_NONE);
 }
 /* Exact current identity before the attempt record's first write. This does
  * not admit release: the complete fresh builder must still succeed below. */
 if(!eif_fro_source(prepared)||eif_fro_committed(id,prepared,&committed)!=EIF_FROR_NONE)return eif_ro_result(report,EIF_RO_REFUSED,EIF_ROR_IDENTITY);
 if(eif_fro_funnel(runtime,id,prepared,&scope_result)!=EIF_FROR_NONE)return eif_ro_result(report,eif_ro_observation_result(scope_result),EIF_ROR_FUNNEL);
 if((why=eif_ro_lifecycle(id))!=EIF_ROR_NONE)return eif_ro_result(report,EIF_RO_REFUSED,why);
 attempt->identity=*id;attempt->runtime=runtime;attempt->epoch=cand_session.epoch_cell;attempt->used=1;
 attempt->outcome=EIF_RO_UNCERTAIN;
 result=eif_fresh_release_observation(id,prepared,runtime,&observed,&fresh);if(report)report->fresh=fresh;
 if(result!=EIF_FRO_FRESH){attempt->outcome=eif_ro_observation_result(result);return eif_ro_result(report,attempt->outcome,EIF_ROR_OBSERVATION);}
 eif_dc_scope_copy(runtime->scope,&scope);
 /* Everything below is synchronous owner-local metadata work. No SDK/native
  * call or callback occurs between the fresh result and metadata commit. */
 if((why=eif_ro_lifecycle(id))!=EIF_ROR_NONE){attempt->outcome=EIF_RO_REFUSED;return eif_ro_result(report,EIF_RO_REFUSED,why);}
 if(!mp_withdraw(&cand_presentation,id->thread)){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_PUBLICATION);}
 attempt->steps|=EIF_RO_WITHDRAWN;if(report)report->steps=attempt->steps;
 if(!eif_ro_still_current(id,prepared,runtime,&observed,&scope)){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_DRIFT);}
 result=eif_deactivate_departed(id->registry,id->thread,&id->handle,&CAND_SLOT,&deactivation);if(report)report->deactivation=deactivation;
 if(result!=EIF_DEACT_DEACTIVATED&&result!=EIF_DEACT_ALREADY_INACTIVE){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_DEACTIVATE);}
 attempt->steps|=EIF_RO_INACTIVE;if(report)report->steps=attempt->steps;
 if(!eif_ro_still_current(id,prepared,runtime,&observed,&scope)){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_DRIFT);}
 release_result=emd_release(cand_registry(),id->thread,id->handle,&CAND_SLOT,attempt->ledger,&observed.observation,&attempt->receipt);
 if(report){report->release_result=release_result;report->receipt=attempt->receipt;}
 if(release_result!=EMD_OK){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_RELEASE);}
 attempt->steps|=EIF_RO_ENTRY_RELEASED;if(report)report->steps=attempt->steps;
 if(!eif_ro_released_state(id,&attempt->receipt)){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_POSTCONDITION);}
 retired=(unsigned)mp_retire(&cand_presentation,id->thread);if(report)report->retire_result=retired;
 if(!retired||!atomic_load(&cand_presentation.retired)||cand_registry()->retired||atomic_load(&cand_presentation.ready)||atomic_load(&cand_presentation.publication.words[PRP_VALID])){attempt->outcome=EIF_RO_PARTIAL;return eif_ro_result(report,EIF_RO_PARTIAL,EIF_ROR_RETIRE);}
 attempt->steps|=EIF_RO_RETIRED;attempt->outcome=EIF_RO_RELEASED;
 if(report)report->steps=attempt->steps;
 return eif_ro_result(report,EIF_RO_RELEASED,EIF_ROR_NONE);
}
static unsigned eif_release_departed_only(const EifPreflightIdentity* id,const EifOwnerCaptureContext* prepared,const ErnRuntime* runtime,EifReleaseOnlyReport* report)
{return eif_release_departed_for(&eif_release_only_attempt,id,prepared,runtime,report);}
#endif
