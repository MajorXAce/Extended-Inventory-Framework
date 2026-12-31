/* Private synchronous survivor observation. Classification is NOT permission
 * to forward/equip/release or retire storage. No native calls or installation. */
#ifndef EIF_NATIVE_SURVIVOR_OBSERVATION_H
#define EIF_NATIVE_SURVIVOR_OBSERVATION_H
#include "removal_native_adapter.h"
#include "departure_observation.h"
enum {ESS_OUTSIDE=0,ESS_OBSERVED=1,ESS_REFUSED=2};
enum {ESS_DEFAULT_APPLY=1,ESS_PRIOR_REQUEST=2};
typedef struct EssCall {
 unsigned kind;uintptr_t manager,record;uint32_t owner,selection,raw_flags,caller_rva;
} EssCall;
typedef struct EssObservation {EssCall native_choice;EdoFacts facts;InventorySlotHandle departed_handle;uint64_t registration;} EssObservation;
/* Old metadata is retained, not revalidated as still attached. Its exact
 * immutable identity must still match the same registration and sidecar. */
static int ess_retained(const EraScope* scope,const BoundSnapshot* owner,const ExtraMemberObservation* old)
{
 const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* item;const ExtraSlotEvidence* before;
 InventorySlotHandle actual;
 if(!scope||!owner||!old||!(registry=scope->registry)||registry->retired||scope->thread!=registry->thread||
    scope->request.session!=registry->session||scope->plan.owner!=registry->owner.binding.owner||
    scope->manager!=(void*)(uintptr_t)owner->binding.manager||
    !entity_instance_same_lifetime(&registry->owner.instance,&owner->instance)||
    !snapshot_binding_equal(&registry->owner.binding,&owner->binding)||scope->plan.handle.index>=IMR_CAPACITY)return 0;
 item=&registry->entries[scope->plan.handle.index];
 actual=(InventorySlotHandle){registry->session,registry->incarnation,item->serial,registry->owner.binding.owner,scope->plan.handle.index};
 if(!item->used||!item->state||!item->transition||item->transition->active||item->transition->thread!=registry->thread||
    !imr_handle_equal(actual,scope->plan.handle)||item->selector!=scope->plan.selector||
    item->registration!=scope->plan.registration||item->state->registration!=item->registration||
    item->state->phase!=EXTRA_BOUND)return 0;
 before=&item->state->evidence;
 return entity_instance_same_lifetime(&before->owner.instance,&owner->instance)&&
    snapshot_binding_equal(&before->owner.binding,&owner->binding)&&
    entity_instance_same_lifetime(&before->member,&old->instance)&&
    old->instance.entity==scope->plan.member&&old->parent==scope->plan.owner&&
    before->parent==scope->plan.owner&&!memcmp(before->descriptor,old->descriptor,24);
}
static unsigned ess_observe(ErnRuntime* runtime,const EssCall* call,const AsrConfig* source,
 const BoundSnapshot* old_owner,const ExtraMemberObservation* old_member,EssObservation* output)
{
 EraScope* scope;EraScope identity;EssCall choice;EdoFacts facts={0};AsrConfig config;EssObservation result={0};unsigned i;
 if(!runtime||!call)return ESS_OUTSIDE;
 choice=*call;
 /* Check owning TLS/thread BEFORE looking through the scope pointer. */
 if(ern_active!=runtime||!ern_effect_thread_current(runtime))return ESS_OUTSIDE;
 if(InterlockedCompareExchange(&runtime->uncertain,0,0)||InterlockedCompareExchange(&runtime->inflight,0,0)!=1||
    !(scope=runtime->scope)||scope->phase!=ERA_APPLICATION_RETURNED||scope->thread!=ERN_EFFECT_THREAD(runtime)||
    scope->request.caller_return_rva!=0x10a269c||scope->request.requested_selector!=3||scope->request.publish_flag!=1)return ESS_REFUSED;
 identity=*scope;
 if(choice.owner!=scope->plan.owner)return ESS_OUTSIDE;
 if(!source||!output||!old_owner||!old_member||!ess_retained(scope,old_owner,old_member))return ESS_REFUSED;
 if(choice.selection<1||choice.selection>3)return ESS_REFUSED; /* ordinary weapon prototype only */
 if(choice.kind==ESS_DEFAULT_APPLY){
  if(choice.caller_rva!=0xa96073||choice.manager!=(uintptr_t)scope->manager)return ESS_REFUSED;
 }else if(choice.kind==ESS_PRIOR_REQUEST){
  if(choice.caller_rva!=0xa96224||choice.record!=source->record)return ESS_REFUSED;
 }else return ESS_REFUSED;
 if(source->actor!=scope->plan.owner||source->inventory_manager!=(uintptr_t)scope->manager||
    source->epoch!=scope->request.session||source->epoch_cell==NULL||*source->epoch_cell!=source->epoch)return ESS_REFUSED;
 config=*source;config.requested=choice.selection;
 if(!edo_capture(&config,old_owner,old_member,&facts)||
    (facts.member.kind!=MDR_DETACHED&&facts.member.kind!=MDR_DESTROYED)||
    facts.actor.target_state!=ASR_PRESENT||facts.actor.requested!=choice.selection||
    facts.actor.target.instance.entity==scope->plan.member)return ESS_REFUSED;
 /* Raw held may still reference the departed generation. Never dereference it.
  * Independently validated chosen stock member must not be that identity. */
 for(i=0;i<4;++i)if(facts.actor.inventory.slots[i]==scope->plan.member)return ESS_REFUSED;
 /* Same synchronous scope must still be current after all reader callbacks. */
 if(ern_active!=runtime||!ern_effect_thread_current(runtime)||runtime->scope!=scope||
    InterlockedCompareExchange(&runtime->uncertain,0,0)||InterlockedCompareExchange(&runtime->inflight,0,0)!=1||
    scope->phase!=ERA_APPLICATION_RETURNED||memcmp(&identity,scope,sizeof identity)||!ess_retained(scope,old_owner,old_member))return ESS_REFUSED;
 result.native_choice=choice;result.facts=facts;result.departed_handle=scope->plan.handle;result.registration=scope->plan.registration;
 *output=result;return ESS_OBSERVED;
}
#endif
