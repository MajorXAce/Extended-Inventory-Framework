/* PRIVATE competing-work preflight (157). Included LAST in the owning translation unit, so it reads the ACTUAL current owner objects:
 * cand/cand_session/cand_presentation/CAND_SLOT/CAND_ENTRY/cand_nsc, hic (history lifetime/retarget/publication/admission), hic_action_owner, nah, nrr, nar, hpc NPS records,
 * nsx and ael blocked state, and the retained provider holds. It READS ONLY: it closes no helper, releases, selects or retires nothing, resets nothing, and makes no native call.
 *
 * It answers one narrow question for the removal host: does the owner currently observe OWNED PENDING WORK or terminal uncertainty that makes a member removal effect unsafe to START?
 * LOCAL_READY is only "none of the named owner-visible boundaries is pending in this owner now". It is NOT all-consumer drain, NOT native-effect or retirement permission, and says nothing
 * about copied native entity ids, foreign presenter readers, or native execution that is not visible to the owner (see the report). Results never come from cumulative counters, latest
 * diagnostic ids, a universal animation/settled gate or an all-drained boolean.
 *
 * ENCLOSURE: the removal event may itself be raised inside a legitimate source callback (e.g. the native state call that contains the producer). That enclosing interval is not
 * competing work, but only a NAMED profile whose exact depths come from the real wrappers is accepted; any other nesting or any additional pending scope is BUSY. */
#ifndef EIF_REMOVAL_PREFLIGHT_CANDIDATE_INC
#define EIF_REMOVAL_PREFLIGHT_CANDIDATE_INC
enum {EIF_PF_REFUSED_IDENTITY=0,EIF_PF_BUSY=1,EIF_PF_UNCERTAIN=2,EIF_PF_LOCAL_READY=3};
enum {EIF_ENCLOSE_NONE=0,EIF_ENCLOSE_NATIVE_STATE_ORIGINAL=1,EIF_ENCLOSE_HISTORY_REQUEST_ORIGINAL=2};
enum {
 EIF_PFR_NONE=0,
 /* REFUSED_IDENTITY */ EIF_PFR_ARGUMENT,EIF_PFR_THREAD,EIF_PFR_REGISTRY,EIF_PFR_HANDLE,EIF_PFR_SIDECAR,EIF_PFR_EVIDENCE,EIF_PFR_ENCLOSURE_PROFILE,
 /* UNCERTAIN */ EIF_PFR_SETUP,EIF_PFR_STOPPED,EIF_PFR_SESSION_RETIRED,EIF_PFR_PRESENTATION_TERMINAL,EIF_PFR_HISTORY_FAILED,EIF_PFR_ADMISSION_BLOCKED,EIF_PFR_PUBLICATION_POISONED,
 EIF_PFR_ACTION_FAILED,EIF_PFR_TEMP_RETURN_FAILED,EIF_PFR_RETURN_TERMINAL,EIF_PFR_PICKUP_LOST,EIF_PFR_PROVIDER_HOLD,EIF_PFR_ROW_BLOCKED,EIF_PFR_EXIT_BLOCKED,
 /* BUSY */ EIF_PFR_NSC_OUTSTANDING,EIF_PFR_ENTRY_ACTIVE,EIF_PFR_RETARGET,EIF_PFR_CALLBACKS,EIF_PFR_RO_DEPTH,EIF_PFR_HUD_DEPTH,EIF_PFR_LIFETIME_ACTIVE,EIF_PFR_SCOPE_OPEN,EIF_PFR_SCOPE_BUSY,
 EIF_PFR_ACTION_PENDING,EIF_PFR_ACTION_SCOPE,EIF_PFR_TEMP_RETURN_PENDING,EIF_PFR_RETURN_WAITING,EIF_PFR_PICKUP_PENDING,EIF_PFR_AUTHORITY_BUSY
};
typedef struct EifPreflightIdentity {
 const InventoryMembershipRegistry* registry;const ExtraSlotState* state;
 InventorySlotHandle handle;uint64_t registration;uint32_t member;unsigned thread;
} EifPreflightIdentity;
/* Consumers this preflight CANNOT observe (precise missing source contracts, see the report). Reported on every result so LOCAL_READY can never be read as a drain. */
enum {EIF_UNOBS_FOREIGN_THREAD_CALLBACKS=1,EIF_UNOBS_PRESENTER_READERS=2,EIF_UNOBS_ACTIVE_HELPER_NATIVE_CONTINUATION=4,EIF_UNOBS_ROW_EXIT_READERS=8,EIF_UNOBS_COPIED_NATIVE_IDS=16};
enum {EIF_UNOBS_ALL=EIF_UNOBS_FOREIGN_THREAD_CALLBACKS|EIF_UNOBS_PRESENTER_READERS|EIF_UNOBS_ACTIVE_HELPER_NATIVE_CONTINUATION|EIF_UNOBS_ROW_EXIT_READERS|EIF_UNOBS_COPIED_NATIVE_IDS};
typedef struct EifPreflightReport {unsigned result,reason,nps_pending,nps_lost,unobserved;} EifPreflightReport;

/* Exact baseline of each named enclosure, from the real wrappers: nah_state counts one owner callback and ro_state_with_caller one request depth around the original.
 * A history-owned request additionally has hrl_invoke's active flag and one open (not busy) callback scope. */
static unsigned eif_pf_expected_callbacks(unsigned enclosure){return enclosure==EIF_ENCLOSE_NONE?0u:1u;}
static unsigned eif_pf_expected_ro_depth(unsigned enclosure){return enclosure==EIF_ENCLOSE_NONE?0u:1u;}
static unsigned eif_pf_expected_lifetime_active(unsigned enclosure){return enclosure==EIF_ENCLOSE_HISTORY_REQUEST_ORIGINAL?1u:0u;}
static unsigned eif_pf_expected_scope_open(unsigned enclosure){return enclosure==EIF_ENCLOSE_HISTORY_REQUEST_ORIGINAL?1u:0u;}

static unsigned eif_pf_result(EifPreflightReport* out,unsigned result,unsigned reason)
{if(out){out->result=result;out->reason=reason;out->unobserved=EIF_UNOBS_ALL;}return result;}

static unsigned eif_removal_preflight(const EifPreflightIdentity* id,const ExtraSlotEvidence* current,unsigned enclosure,EifPreflightReport* report)
{
 const InventoryMembershipRegistry* registry=cand_registry();const InventoryRegistryEntry* entry;
 InventoryMemberQuery query={0};InventoryMemberResult member={0};unsigned i,pending=0,lost=0;
 if(report)memset(report,0,sizeof *report);
 /* ---- identity: real owner thread, registry/epoch/incarnation, full handle, sidecar, registration, member and the supplied CURRENT evidence ---- */
 if(!id||!current)return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_ARGUMENT);
 if(enclosure>EIF_ENCLOSE_HISTORY_REQUEST_ORIGINAL)return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_ENCLOSURE_PROFILE);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId())return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_THREAD);
 if(id->registry!=registry||registry->retired||registry->thread!=id->thread||!registry->session||registry->session!=cand_session.epoch_cell||
    registry->session!=id->handle.session||registry->incarnation!=id->handle.incarnation||registry->owner.binding.owner!=id->handle.owner)return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_REGISTRY);
 if(id->handle.index>=IMR_CAPACITY||!id->registration||!id->member||!id->state)return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_HANDLE);
 entry=&registry->entries[id->handle.index];
 if(!entry->used||entry->serial!=id->handle.serial||entry->state!=id->state||entry->registration!=id->registration||id->state->registration!=id->registration||
    id->state->phase!=EXTRA_BOUND||id->state->evidence.member.entity!=id->member)return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_SIDECAR);
 query.use=IMR_OWNED;query.owner=registry->owner.binding.owner;query.selector=entry->selector;query.thread=id->thread;query.session_ready=1;query.session=registry->session;
 if(!imr_same_owner(registry,current)||imr_lookup(registry,&query,&id->handle,current,&member)!=IMR_MEMBER||member.member!=id->member||
    member.member_registration!=id->registration||!imr_handle_equal(member.handle,id->handle))return eif_pf_result(report,EIF_PF_REFUSED_IDENTITY,EIF_PFR_EVIDENCE);

 /* ---- UNCERTAIN: terminal, lost or unqualified scope. Checked before BUSY: a pending count cannot be trusted next to a terminal latch. ---- */
 if(!hic.setup_ok)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_SETUP);
 if(cand.stopped)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_STOPPED);
 if(cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_SESSION_RETIRED);
 if(atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_PRESENTATION_TERMINAL);
 if(hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_HISTORY_FAILED);
 if(atomic_load(&hic.admission.blocked))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_ADMISSION_BLOCKED);
 if(atomic_load(&hic.publication.poisoned))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_PUBLICATION_POISONED);
 if(nah.adapter.failed||nah.adapter.scope.failed)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_ACTION_FAILED);
 if(nrr.adapter.failed)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_TEMP_RETURN_FAILED);
 if(nar.terminal)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_RETURN_TERMINAL);
 if(InterlockedCompareExchange(&nsx.blocked,0,0))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_ROW_BLOCKED);
 if(InterlockedCompareExchange(&ael.runtime.blocked,0,0))return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_EXIT_BLOCKED);
 for(i=0;i<NPS_CAPACITY;++i){const NpsRecord* p=&hpc.platform.scope.records[i];
  if(p->stage==NPS_LOST)++lost;else if(p->stage==NPS_OPEN||p->stage==NPS_CLAIMED||p->stage==NPS_VERIFIED)++pending;}
 if(report){report->nps_lost=lost;report->nps_pending=pending;}
 if(lost)return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_PICKUP_LOST);
 if(hic_pending_holds())return eif_pf_result(report,EIF_PF_UNCERTAIN,EIF_PFR_PROVIDER_HOLD);

 /* ---- BUSY: known owned competing work. The enclosing profile is subtracted EXACTLY; anything beyond it, or below it (the claimed enclosure is not actually in force), is refused. ---- */
 if(cand.nsc_ready&&nsc_outstanding(&cand_nsc))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_NSC_OUTSTANDING);
 if(CAND_ENTRY.active)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_ENTRY_ACTIVE);
 if(hic_retarget.active)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_RETARGET);
 if(hic_action_owner.callbacks!=eif_pf_expected_callbacks(enclosure))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_CALLBACKS);
 if(ro_depth!=eif_pf_expected_ro_depth(enclosure))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_RO_DEPTH);
 if(hic_hud_depth)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_HUD_DEPTH);
 if(hic.lifetime.active!=eif_pf_expected_lifetime_active(enclosure))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_LIFETIME_ACTIVE);
 if(hic.lifetime.scope.busy)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_SCOPE_BUSY);
 if(hic.lifetime.scope.open!=eif_pf_expected_scope_open(enclosure))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_SCOPE_OPEN);
 if(nah.adapter.prepared&&!nah.adapter.completed)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_ACTION_PENDING);
 if(nah.adapter.scope.open||nah.adapter.scope.apply_open)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_ACTION_SCOPE);
 if(ota_busy(&hic_action_owner.authority))return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_AUTHORITY_BUSY);
 if((nrr.adapter.prepared&&!nrr.adapter.completed)||nrr.adapter.apply_open||nrr.adapter.waiting)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_TEMP_RETURN_PENDING);
 if(nar.waiting)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_RETURN_WAITING);
 if(pending)return eif_pf_result(report,EIF_PF_BUSY,EIF_PFR_PICKUP_PENDING);
 return eif_pf_result(report,EIF_PF_LOCAL_READY,EIF_PFR_NONE);
}
#endif
