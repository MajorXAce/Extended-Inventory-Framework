/* Owner-local first-rejection trace. No callbacks, raw reads or effect authority.
 * Stage/gate0 means not rejected; attempt is bounded by the one-shot owner path.
 * Foreign calls leave the last owner record untouched. Old-return internals stay
 * opaque here; their separately owned diagnostic can qualify stage1/gate6. */
typedef struct EifBindingDiagnostic {
 unsigned attempt,stage,gate,capture_result,capture_reason,completed;
} EifBindingDiagnostic;
static EifBindingDiagnostic eif_binding_diagnostic;
static int erb_reject(unsigned stage,unsigned gate){
 eif_binding_diagnostic.stage=stage;eif_binding_diagnostic.gate=gate;return 0;
}
/* Source-ordered successor registration metadata, not effect preparation. */
static unsigned erb_terminal(void)
{
 unsigned i;
 if(!hic.setup_ok||cand.stopped||cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0))return 1;
 if(atomic_load(&cand_presentation.blocked))return 1;
 if(hic.failed||hic.lifetime.failed||hic.lifetime.scope.failed||atomic_load(&hic.admission.blocked)||atomic_load(&hic.publication.poisoned))return 1;
 if(nah.adapter.failed||nah.adapter.scope.failed||nrr.adapter.failed||nar.terminal)return 1;
 if(InterlockedCompareExchange(&nsx.blocked,0,0)||InterlockedCompareExchange(&ael.runtime.blocked,0,0))return 1;
 for(i=0;i<NPS_CAPACITY;++i)if(hpc.platform.scope.records[i].stage==NPS_LOST)return 1;
 return 0;
}
/* Values copied only from each original old-return evaluation, never probed again. */
typedef struct EifOldBindingDiagnostic {
 unsigned callsite,reason,close_valid,close_reason,close_result,counts_valid;
 EifFroCounts counts;
} EifOldBindingDiagnostic;
static EifOldBindingDiagnostic erb_old_diagnostic;
static int erb_old_returned(void){
 const EifOwnerRemoval* old=&eif_owner_removal;
 const EifReleaseOnlyAttempt* a=&eif_release_only_attempt;
 const EmdReceipt* receipt=&a->receipt;const EifDepartedRegistration* d;
 ErnRuntime* r;unsigned result,close_reason;EifFroCounts counts;
 if(!ro_owner_thread())return 0; /* no owner work/tuple read on a foreign entry */
 erb_old_diagnostic.reason=0;erb_old_diagnostic.close_valid=0;erb_old_diagnostic.counts_valid=0;
 erb_old_diagnostic.close_reason=0;erb_old_diagnostic.close_result=0;memset(&erb_old_diagnostic.counts,0,sizeof erb_old_diagnostic.counts);
 r=old->runtime;
 if(old->identity.thread!=GetCurrentThreadId()){erb_old_diagnostic.reason=2;return 0;}
 if(InterlockedCompareExchange(&eif_post_return.state,0,0)!=EIF_PRC_DONE){erb_old_diagnostic.reason=3;return 0;}
 if(eif_post_return.outcome!=EIF_RO_RELEASED){erb_old_diagnostic.reason=4;return 0;}
 if(eif_post_return.steps!=15){erb_old_diagnostic.reason=5;return 0;}
 if(eif_post_return.report.result!=EIF_RO_RELEASED){erb_old_diagnostic.reason=6;return 0;}
 if(old->phase!=EOW_COMMITTED){erb_old_diagnostic.reason=7;return 0;}
 if(!old->bound){erb_old_diagnostic.reason=8;return 0;}
 if(old->departure.result!=EIF_DC_COMMITTED){erb_old_diagnostic.reason=9;return 0;}
 if(old->bound_identity.registry!=old->identity.registry){erb_old_diagnostic.reason=10;return 0;}
 if(old->bound_identity.state!=old->identity.state){erb_old_diagnostic.reason=11;return 0;}
 if(old->bound_identity.registration!=old->identity.registration){erb_old_diagnostic.reason=12;return 0;}
 if(old->bound_identity.member!=old->identity.member){erb_old_diagnostic.reason=13;return 0;}
 if(old->bound_identity.thread!=old->identity.thread){erb_old_diagnostic.reason=14;return 0;}
 if(!imr_handle_equal(old->bound_identity.handle,old->identity.handle)){erb_old_diagnostic.reason=15;return 0;}
 if(a->ledger!=&eif_state_release_ledger){erb_old_diagnostic.reason=16;return 0;}
 if(!r){erb_old_diagnostic.reason=17;return 0;}
 if(r->scope!=&old->scope){erb_old_diagnostic.reason=18;return 0;}
 if(r->capture!=eif_owner_removal_capture){erb_old_diagnostic.reason=19;return 0;}
 if(r->user!=old){erb_old_diagnostic.reason=20;return 0;}
 if(r->application_returned!=eif_owner_removal_returned){erb_old_diagnostic.reason=21;return 0;}
 if(!a->used){erb_old_diagnostic.reason=22;return 0;}
 if(a->outcome!=EIF_RO_RELEASED){erb_old_diagnostic.reason=23;return 0;}
 if(a->steps!=15){erb_old_diagnostic.reason=24;return 0;}
 if(!eif_ro_same(a,&old->identity,r)){erb_old_diagnostic.reason=25;return 0;}
 if(!a->ledger->releases){erb_old_diagnostic.reason=26;return 0;}
 if(a->ledger->uncertain){erb_old_diagnostic.reason=27;return 0;}
 if(!receipt->valid){erb_old_diagnostic.reason=28;return 0;}
 if(!emd_receipt_equal(receipt,&a->ledger->last)){erb_old_diagnostic.reason=29;return 0;}
 if(!emd_receipt_equal(receipt,&eif_post_return.report.receipt)){erb_old_diagnostic.reason=30;return 0;}
 if(receipt->index>=IMR_CAPACITY){erb_old_diagnostic.reason=31;return 0;}
 if(receipt->session!=old->identity.handle.session){erb_old_diagnostic.reason=32;return 0;}
 if(receipt->incarnation!=old->identity.handle.incarnation){erb_old_diagnostic.reason=33;return 0;}
 if(receipt->index!=old->identity.handle.index){erb_old_diagnostic.reason=34;return 0;}
 if(receipt->serial!=old->identity.handle.serial){erb_old_diagnostic.reason=35;return 0;}
 if(receipt->owner!=old->identity.handle.owner){erb_old_diagnostic.reason=36;return 0;}
 if(receipt->registration!=old->identity.registration){erb_old_diagnostic.reason=37;return 0;}
 if(receipt->member!=old->identity.member){erb_old_diagnostic.reason=38;return 0;}
 if(receipt->selector!=old->scope.plan.selector){erb_old_diagnostic.reason=39;return 0;}
 if((receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)){erb_old_diagnostic.reason=40;return 0;}
 if(eif_removal_return_state(r,eif_framework_root_api(old->before.source.api,NULL),
      old->before.source.mod,old->before.source.game,old->before.source.game_size)!=EIF_RETURN_RETURNED){erb_old_diagnostic.reason=41;return 0;}
 if(old->scope.registry!=old->identity.registry){erb_old_diagnostic.reason=42;return 0;}
 if(!imr_handle_equal(old->scope.plan.handle,old->identity.handle)){erb_old_diagnostic.reason=43;return 0;}
 if(old->scope.plan.registration!=old->identity.registration){erb_old_diagnostic.reason=44;return 0;}
 if(old->scope.plan.member!=old->identity.member){erb_old_diagnostic.reason=45;return 0;}
 if(old->scope.plan.owner!=old->before.source.actor){erb_old_diagnostic.reason=46;return 0;}
 if(old->scope.manager!=(void*)old->before.source.inventory_manager){erb_old_diagnostic.reason=47;return 0;}
 if(old->scope.request.caller_return_rva!=0x10a269c){erb_old_diagnostic.reason=48;return 0;}
 if(old->scope.request.requested_selector!=3){erb_old_diagnostic.reason=49;return 0;}
 if(old->scope.request.publish_flag!=1){erb_old_diagnostic.reason=50;return 0;}
 if(!old->scope.request.session_ready){erb_old_diagnostic.reason=51;return 0;}
 if(old->scope.request.owner!=old->scope.plan.owner){erb_old_diagnostic.reason=52;return 0;}
 if(old->scope.request.thread!=old->identity.thread){erb_old_diagnostic.reason=53;return 0;}
 if(old->scope.plan.publish_flag!=1){erb_old_diagnostic.reason=54;return 0;}
 if(old->scope.plan.publish_selector!=old->scope.plan.selector){erb_old_diagnostic.reason=55;return 0;}
 if(old->scope.request.session!=old->before.source.epoch){erb_old_diagnostic.reason=56;return 0;}
 if(old->bound_epoch!=old->before.source.epoch){erb_old_diagnostic.reason=57;return 0;}
 if(old->before.source.epoch_cell!=&cand_session.epoch_cell){erb_old_diagnostic.reason=58;return 0;}
 if(old->before.source.epoch!=cand_session.epoch_cell){erb_old_diagnostic.reason=59;return 0;}
 if(old->before.registration!=old->identity.registration){erb_old_diagnostic.reason=60;return 0;}
 if(old->before.member_entity!=old->identity.member){erb_old_diagnostic.reason=61;return 0;}
 if(!imr_handle_equal(old->before.handle,old->identity.handle)){erb_old_diagnostic.reason=62;return 0;}
 d=&eif_departed_previous[receipt->index];
 if(!InterlockedCompareExchange((volatile LONG*)&d->committed,0,0)){erb_old_diagnostic.reason=63;return 0;}
 if(d->registry!=old->identity.registry){erb_old_diagnostic.reason=64;return 0;}
 if(d->state!=old->identity.state){erb_old_diagnostic.reason=65;return 0;}
 if(d->runtime_identity!=r){erb_old_diagnostic.reason=66;return 0;}
 if(d->scope_identity!=&old->scope){erb_old_diagnostic.reason=67;return 0;}
 if(!imr_handle_equal(d->handle,old->identity.handle)){erb_old_diagnostic.reason=68;return 0;}
 if(d->registration!=receipt->registration){erb_old_diagnostic.reason=69;return 0;}
 if(d->member!=receipt->member){erb_old_diagnostic.reason=70;return 0;}
 if(d->selector!=receipt->selector){erb_old_diagnostic.reason=71;return 0;}
 if(d->epoch!=old->before.source.epoch){erb_old_diagnostic.reason=72;return 0;}
 if(d->kind!=old->departure.kind){erb_old_diagnostic.reason=73;return 0;}
 if(!d->commit_serial){erb_old_diagnostic.reason=74;return 0;}
 if(d->commit_serial>eif_departed_commits){erb_old_diagnostic.reason=75;return 0;}
 if(InterlockedCompareExchange(&eif_departed[receipt->index].committed,0,0)){erb_old_diagnostic.reason=76;return 0;}
 close_reason=eif_fro_closed(&old->identity,&result);
 erb_old_diagnostic.close_valid=1;erb_old_diagnostic.close_reason=close_reason;erb_old_diagnostic.close_result=result;
 if(close_reason!=EIF_DCR_NONE){erb_old_diagnostic.reason=77;return 0;}
 if(!(hrg_state(&hic_readers)&HRG_CLOSED)){erb_old_diagnostic.reason=78;return 0;}
 if(!hrg_drained(&hic_readers)){erb_old_diagnostic.reason=79;return 0;}
 if(!cpr_drained(&cand_presenter_readers)){erb_old_diagnostic.reason=80;return 0;}
 if(erb_terminal()){erb_old_diagnostic.reason=81;return 0;}
 eif_fro_counts(&counts);erb_old_diagnostic.counts=counts;erb_old_diagnostic.counts_valid=1;
 if(counts.actions||counts.borrowers){erb_old_diagnostic.reason=82;return 0;} erb_old_diagnostic.reason=0;return 1;
}

enum {ERB_FRESH=0,ERB_CAPTURING,ERB_BOUND,ERB_FAILED};
enum {ERB_REFUSED=0,ERB_REGISTERED};
typedef struct EifSuccessorRegistration {
 unsigned phase;EifOwnerRemoval work;
} EifSuccessorRegistration;

/* Bind BEFORE current-pointer/consumer handover. The previous presentation is
 * legitimately retired, so erb_terminal excludes only that expected condition.
 * Other terminal guards and exact old closed identities remain in force. */
static int erb_current(const MemberPresentation* next,EifPreflightIdentity* id){
 const MemberPresentation* old=&cand_presentation;InventoryMemberQuery query={0};InventoryMemberResult result={0};
 if(!ro_owner_thread())return erb_reject(eif_binding_diagnostic.stage,1);
 if(!next)return erb_reject(eif_binding_diagnostic.stage,2);
 if(next==old)return erb_reject(eif_binding_diagnostic.stage,3);
 if(!id)return erb_reject(eif_binding_diagnostic.stage,4);
 if(old->session!=&cand_member_session)return erb_reject(eif_binding_diagnostic.stage,5);
 if(next->session!=old->session)return erb_reject(eif_binding_diagnostic.stage,6);
 if(!next->initialized)return erb_reject(eif_binding_diagnostic.stage,7);
 if(!next->bound_once)return erb_reject(eif_binding_diagnostic.stage,8);
 if(next->thread!=GetCurrentThreadId())return erb_reject(eif_binding_diagnostic.stage,9);
 if(next->epoch!=cand_session.epoch_cell)return erb_reject(eif_binding_diagnostic.stage,10);
 if(next->registration!=CAND_SLOT.registration)return erb_reject(eif_binding_diagnostic.stage,11);
 if(next->selector!=old->selector)return erb_reject(eif_binding_diagnostic.stage,12);
 if(next->owner!=old->owner)return erb_reject(eif_binding_diagnostic.stage,13);
 if(!atomic_load(&old->retired))return erb_reject(eif_binding_diagnostic.stage,14);
 if(atomic_load(&old->ready))return erb_reject(eif_binding_diagnostic.stage,15);
 if(atomic_load(&old->blocked))return erb_reject(eif_binding_diagnostic.stage,16);
 if(!imr_handle_equal(old->handle,eif_owner_removal.identity.handle))return erb_reject(eif_binding_diagnostic.stage,17);
 if(atomic_load(&next->retired))return erb_reject(eif_binding_diagnostic.stage,18);
 if(atomic_load(&next->ready))return erb_reject(eif_binding_diagnostic.stage,19);
 if(atomic_load(&next->blocked))return erb_reject(eif_binding_diagnostic.stage,20);
 if(next->handle.serial<=old->handle.serial)return erb_reject(eif_binding_diagnostic.stage,21);
 if(CAND_SLOT.phase!=EXTRA_BOUND)return erb_reject(eif_binding_diagnostic.stage,22);
 if(CAND_ENTRY.active)return erb_reject(eif_binding_diagnostic.stage,23);
 *id=(EifPreflightIdentity){cand_registry(),&CAND_SLOT,next->handle,next->registration,CAND_SLOT.evidence.member.entity,GetCurrentThreadId()};
 query=(InventoryMemberQuery){IMR_OWNED,next->owner,next->selector,0,GetCurrentThreadId(),1,next->epoch};
 if(imr_lookup(cand_registry(),&query,&id->handle,&CAND_SLOT.evidence,&result)!=IMR_MEMBER)return erb_reject(eif_binding_diagnostic.stage,100);
 if(result.member!=id->member)return erb_reject(eif_binding_diagnostic.stage,101);
 if(result.member_registration!=id->registration)return erb_reject(eif_binding_diagnostic.stage,102);
 return 1;
}
static int erb_context(const EifPreflightIdentity* id,const EifOwnerCaptureContext* context){
 const AsrConfig* old=&eif_owner_removal.before.source;const AsrConfig* n=&context->source;
 if(!(imr_handle_equal(context->handle,id->handle)))return erb_reject(4,1);
 if(!(context->registration==id->registration))return erb_reject(4,2);
 if(!(context->member_entity==id->member))return erb_reject(4,3);
 if(!(extra_slot_current(id->state,&context->evidence)))return erb_reject(4,4);
 if(!(n->api==old->api))return erb_reject(4,5);
 if(!(n->mod==old->mod))return erb_reject(4,6);
 if(!(n->game==old->game))return erb_reject(4,7);
 if(!(n->exe==old->exe))return erb_reject(4,8);
 if(!(n->game_size==old->game_size))return erb_reject(4,9);
 if(!(n->exe_size==old->exe_size))return erb_reject(4,10);
 if(!(n->epoch_cell==old->epoch_cell))return erb_reject(4,11);
 if(!(n->epoch==old->epoch))return erb_reject(4,12);
 if(!(n->actor==old->actor))return erb_reject(4,13);
 if(!(n->inventory_manager==old->inventory_manager))return erb_reject(4,14);
 return 1;
}
static unsigned eif_bind_successor_registration(EifSuccessorRegistration* next,const MemberPresentation* member){
 EifPreflightIdentity id,again;EifOwnerCaptureContext context={0};ErnRuntime* runtime;
 void* funnel;void* application;EraReleaseFn release;unsigned installer,effect,reason;
 if(!ro_owner_thread())return ERB_REFUSED; /* before any owner work/tuple read */
 eif_binding_diagnostic=(EifBindingDiagnostic){1,1,0,0,0,0};
 erb_old_diagnostic=(EifOldBindingDiagnostic){0};
 if(!next)return (unsigned)erb_reject(1,1);
 if(next->phase!=ERB_FRESH)return (unsigned)erb_reject(1,2);
 if(next->work.phase!=EOW_FRESH)return (unsigned)erb_reject(1,3);
 if(next->work.bound)return (unsigned)erb_reject(1,4);
 if(next->work.scope.registry)return (unsigned)erb_reject(1,5);
 erb_old_diagnostic.callsite=1;
 if(!erb_old_returned())return (unsigned)erb_reject(1,6);
 eif_binding_diagnostic.stage=2;
 if(!erb_current(member,&id))return ERB_REFUSED;
 runtime=eif_owner_removal.runtime;
 funnel=InterlockedCompareExchangePointer((PVOID volatile*)&runtime->funnel_original,NULL,NULL);
 application=InterlockedCompareExchangePointer((PVOID volatile*)&runtime->application_original,NULL,NULL);
 release=runtime->release;installer=runtime->owner_thread;effect=ERN_EFFECT_THREAD(runtime);
 next->phase=ERB_CAPTURING;
 /* No held/active or removal-route requirement. This is genuine read-only
  * current registration/source capture, not a request or prepared effect. */
 eif_binding_diagnostic.stage=3;
 eif_binding_diagnostic.capture_result=eif_capture_removal_owner_context(&id,&context,&reason);
 eif_binding_diagnostic.capture_reason=reason;
 if(eif_binding_diagnostic.capture_result!=EIF_OC_CAPTURED){erb_reject(3,1);goto binding_failed;}
 eif_binding_diagnostic.stage=4;
 if(!erb_context(&id,&context))goto binding_failed;
 erb_old_diagnostic.callsite=2;
 if(!erb_old_returned()){erb_reject(5,1);goto binding_failed;}
 eif_binding_diagnostic.stage=6;
 if(!erb_current(member,&again))goto binding_failed;
 if(!imr_handle_equal(id.handle,again.handle)){erb_reject(7,1);goto binding_failed;}
 if(id.registration!=again.registration){erb_reject(7,2);goto binding_failed;}
 if(id.member!=again.member){erb_reject(7,3);goto binding_failed;}
 if(runtime!=eif_owner_removal.runtime){erb_reject(7,4);goto binding_failed;}
 if(runtime->owner_thread!=installer){erb_reject(7,5);goto binding_failed;}
 if(ERN_EFFECT_THREAD(runtime)!=effect){erb_reject(7,6);goto binding_failed;}
 if(runtime->release!=release){erb_reject(7,7);goto binding_failed;}
 if(!funnel){erb_reject(7,8);goto binding_failed;}
 if(!application){erb_reject(7,9);goto binding_failed;}
 if(InterlockedCompareExchangePointer((PVOID volatile*)&runtime->funnel_original,NULL,NULL)!=funnel){erb_reject(7,10);goto binding_failed;}
 if(InterlockedCompareExchangePointer((PVOID volatile*)&runtime->application_original,NULL,NULL)!=application){erb_reject(7,11);goto binding_failed;}
 /* Final source-ordered publication: callback-free. Retain old work/context/
  * scope, originals, fixed threads, uncertainty and spent permission. */
 next->work.bound_identity=id;next->work.bound_epoch=context.source.epoch;next->work.bound=1;
 runtime->scope=NULL;runtime->capture=NULL;runtime->user=NULL;runtime->application_returned=NULL;
 next->phase=ERB_BOUND;eif_binding_diagnostic.stage=8;eif_binding_diagnostic.completed=1;return ERB_REGISTERED;
binding_failed:
 next->phase=ERB_FAILED;return ERB_REFUSED;
}
