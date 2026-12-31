/* OFFLINE adapter composition. No native calls/SDK reads; platform supplies fresh
 * captured observations and lifetime tokens. Not wired into the installed DLL. */
#ifndef USS_NATIVE_ACTION_ADAPTER_H
#define USS_NATIVE_ACTION_ADAPTER_H
#include "native_action_scope.h"
#include "native_owned_selection_coordinator.h"
#include "member_presentation.h"
typedef struct NativeActionAdapter {
 NativeActionScope scope;ExtraSlotState* slot;ExtraSelectionEntry* entry;MemberPresentation* presentation;
 NativeOwnedSelection* legacy;uint64_t registration,entry_token;unsigned prepared,failed,completed;
} NativeActionAdapter;
static inline int naa_fail(NativeActionAdapter* a,unsigned thread)
{
 if(!a||!a->prepared||a->completed||thread!=a->scope.identity.thread)return 0;
 mp_guard(a->presentation);
 (void)nas_interrupt(&a->scope,thread);
 if(a->entry->active&&a->entry->token==a->entry_token){a->entry->interrupted=1;a->entry->active=0;}
 if(a->slot->registration==a->registration)extra_slot_invalidate(a->slot,EXTRA_MANUAL_RESET);
 a->failed=1;return 1;
}
static inline int naa_begin(NativeActionAdapter* a,OwnerTransitionAuthority* authority,MemberPresentation* p,
 NativeOwnedSelection* legacy,const NasIdentity* expected,const NasIdentity* actual,const NscCapture* cap,uint64_t now,uint64_t timeout)
{
 OtaEndpoint outgoing={0},temporary={0};uint64_t token=0;unsigned thread;
 if(!a||!authority||!p||!p->session||!p->session->registry||atomic_load(&p->session->shutdown)||!legacy||!expected||!actual||!cap||a->prepared||a->failed||!nas_identity(expected,actual)||
  actual->request_caller!=expected->request_caller||!expected->request_caller||!expected->apply_caller||!expected->record||
  !expected->manager||!ota_context(authority,actual->thread)||ota_busy(authority)||!authority->publishable||
  authority->serial==UINT64_MAX||!timeout||timeout>UINT64_MAX-now||
  nsc_outstanding(legacy)||(legacy->state!=NSC_IDLE&&legacy->state!=NSC_COMMITTED)||!legacy->slot||!legacy->entry||
  legacy->entry->active||!legacy->slot->active||cap->selected!=EIF163_EXTRA_SELECTOR||cap->held!=cap->evidence.member.entity||
  !cap->evidence.settled||!cap->record_known||cap->mode!=EIF163_EXTRA_SELECTOR||cap->phase||cap->timer_bits||cap->flag47||
  p->thread!=actual->thread||!p->bound_once||atomic_load(&p->blocked)||atomic_load(&p->retired)||
  p->owner!=actual->owner||p->epoch!=actual->session||p->registration!=legacy->slot->registration||
  p->handle.index>=IMR_CAPACITY||p->session->registry->entries[p->handle.index].state!=legacy->slot||
  p->session->registry->entries[p->handle.index].transition!=legacy->entry||
  cap->evidence.owner.binding.manager!=actual->manager||cap->evidence.owner.binding.owner!=actual->owner)return 0;
 thread=actual->thread;
 if(!ota_extra_endpoint(p->session->registry,thread,EIF163_EXTRA_SELECTOR,&p->handle,&cap->evidence,&outgoing)||
  !ota_endpoint_equal(&authority->selected,&outgoing)||!extra_slot_current(legacy->slot,&cap->evidence)||
  !ota_native_endpoint(&cap->evidence.owner,5,NULL,&temporary))return 0;
 /* Reserve no new native authority before all read-only checks pass. No native
  * effect is granted until entry, owner scope and publication withdrawal agree. */
 if(!mp_withdraw(p,thread))return 0;
 if(extra_entry_begin(legacy->entry,legacy->slot,&cap->evidence,thread,actual->manager,actual->owner,5,&token)!=EXTRA_ENTRY_ARMED)return 0;
 if(!nas_begin(&a->scope,authority,expected,actual,&outgoing,&temporary,now,timeout)){
  legacy->entry->interrupted=1;legacy->entry->active=0;extra_slot_invalidate(legacy->slot,EXTRA_MANUAL_RESET);mp_guard(p);return 0;
 }
 a->slot=legacy->slot;a->entry=legacy->entry;a->presentation=p;a->legacy=legacy;a->registration=a->slot->registration;a->entry_token=token;a->prepared=1;return 1;
}
static inline int naa_apply_begin_diagnostic(NativeActionAdapter* a,const NasIdentity* actual,const NscCapture* cap,const EntityInstance* fresh_member,uint64_t now,const char** stage)
{
 OtaEndpoint incoming={0};
 #define NAA_CHECK(label,condition) do {if(stage)*stage=(label);if(!(condition))return 0;} while(0)
 NAA_CHECK("ADAPTER_STATE",a&&a->prepared&&!a->failed&&!a->completed&&actual&&cap&&fresh_member);
 NAA_CHECK("IDENTITY",nas_identity(&a->scope.identity,actual));
 NAA_CHECK("ENTRY_TOKEN",a->entry->active&&a->entry->token==a->entry_token&&!a->entry->interrupted);
 NAA_CHECK("REGISTRATION",a->slot->registration==a->registration);
 NAA_CHECK("LEGACY_OUTSTANDING",!nsc_outstanding(a->legacy));
 NAA_CHECK("EXTRA_CURRENT",extra_slot_current(a->slot,&cap->evidence));
 NAA_CHECK("OUTGOING_SELECTED",cap->selected==EIF163_EXTRA_SELECTOR);
 /* Native creation stages incoming membership/held identity before apply,
  * while the selected slot still names the outgoing extra (handoff-4 evidence).
  * This is not permission to accept an arbitrary held item. */
 NAA_CHECK("INCOMING_HELD",cap->held==fresh_member->entity);
 NAA_CHECK("ROW_SELECTOR",binding_u32(cap->evidence.owner.row+28)==EIF163_EXTRA_SELECTOR);
 NAA_CHECK("INCOMING_ROW",binding_u32(cap->evidence.owner.row+16)==fresh_member->entity);
 NAA_CHECK("RECORD_KNOWN",cap->record_known);
 NAA_CHECK("MODE",cap->mode==5);
 NAA_CHECK("PENDING",cap->pending==5);
 NAA_CHECK("NATIVE_ENDPOINT",ota_native_endpoint(&cap->evidence.owner,5,fresh_member,&incoming));
 if(!nas_apply_begin_diagnostic(&a->scope,actual,5,&incoming,now,stage))return 0;
 if(stage)*stage="ADMITTED";return 1;
 #undef NAA_CHECK
}
static inline int naa_apply_begin(NativeActionAdapter* a,const NasIdentity* actual,const NscCapture* cap,const EntityInstance* fresh_member,uint64_t now)
{return naa_apply_begin_diagnostic(a,actual,cap,fresh_member,now,NULL);}
static inline int naa_apply_end(NativeActionAdapter* a,const NasIdentity* actual)
{return a&&a->prepared&&!a->failed&&nas_apply_end(&a->scope,actual);}
static inline int naa_state_return(NativeActionAdapter* a,unsigned thread,uint64_t now)
{
 if(!a||!a->prepared||a->failed)return 0;
 if(nas_return(&a->scope,thread,now))return 1;
 if(thread==a->scope.identity.thread)(void)naa_fail(a,thread);
 return 0;
}
static inline int naa_complete(NativeActionAdapter* a,unsigned thread,const NscCapture* cap,const EntityInstance* fresh_member,uint64_t now)
{
 OtaEndpoint incoming={0},outgoing={0};
 if(!a||!a->prepared||a->failed||a->completed||!cap||!fresh_member||thread!=a->scope.identity.thread||
  !a->scope.returned||!cap->evidence.settled||!cap->record_known||cap->selected!=5||cap->mode!=5||cap->phase||cap->timer_bits||cap->flag47||
  cap->held!=fresh_member->entity||binding_u32(cap->evidence.owner.row+16)!=fresh_member->entity||
  !ota_extra_endpoint(a->presentation->session->registry,thread,EIF163_EXTRA_SELECTOR,&a->presentation->handle,&cap->evidence,&outgoing)||
  !ota_native_endpoint(&cap->evidence.owner,5,fresh_member,&incoming))return 0;
 if(!ota_endpoint_equal(&a->scope.authority->outgoing,&outgoing)||!ota_endpoint_equal(&a->scope.authority->incoming,&incoming)||
  !ota_live(a->scope.authority,thread,a->scope.token,now))return 0;
 if(!extra_entry_finish(a->entry,a->slot,&cap->evidence,thread,a->entry_token,5,cap->held)||
  !nas_complete(&a->scope,thread,now,&outgoing,&incoming)){(void)naa_fail(a,thread);return 0;}
 a->completed=1;return 1;
}
#endif

