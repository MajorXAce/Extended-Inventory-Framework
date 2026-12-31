#include "active_member_call_handover.h"
/* Never unload/move this storage while a registered bridge could reach it.
 * Binding borrows context pointers; platform must keep slot/epoch/mod/API alive. */
static ActiveCallWindows bound_call;
static volatile LONG binding_claimed,preparation_state,binding_ready;
static DWORD bound_thread;
static uintptr_t prepared_game;
static size_t prepared_game_size;
_Alignas(8) void* active_call_native_target;
_Alignas(8) static volatile LONG64 helper_calls,helper_overrides;
int active_call_prepare_native(uintptr_t game,size_t game_size,uintptr_t native_target)
{
    if(!game || game_size<=0xfd9d40 || game_size>UINTPTR_MAX-game ||
       !binding_address(game,0xfd9d41) || native_target!=game+0xfd9d40 ||
       InterlockedCompareExchange(&preparation_state,1,0))return 0;
    prepared_game=game;
    prepared_game_size=game_size;
    InterlockedExchangePointer(&active_call_native_target,(void*)native_target);
    /* Publish READY only after immutable identity and native target are visible. */
    InterlockedExchange(&preparation_state,2);
    return 1;
}
int active_call_native_ready(uintptr_t game,size_t game_size,uintptr_t native_target)
{
    return InterlockedCompareExchange(&preparation_state,0,0)==2 &&
        prepared_game==game && prepared_game_size==game_size &&
        (uintptr_t)InterlockedCompareExchangePointer(&active_call_native_target,NULL,NULL)==native_target &&
        !InterlockedCompareExchange(&bound_call.enabled,0,0);
}
static int active_call_bind_context(const ActiveMemberSdk* context,uintptr_t native_target,
    const ActiveCallPair* pair)
{
    if(InterlockedCompareExchange(&preparation_state,0,0)!=2 ||
       !context || context->scope.game!=prepared_game || context->scope.game_size!=prepared_game_size ||
       (uintptr_t)InterlockedCompareExchangePointer(&active_call_native_target,NULL,NULL)!=native_target ||
       !uss_sdk_compatible(context->scope.api) || !context->scope.api->read ||
       !context->scope.mod || !context->slot || !context->scope.epoch || !*context->scope.epoch ||
       !context->scope.thread || context->scope.thread!=GetCurrentThreadId() ||
       context->slot->phase!=EXTRA_BOUND || !context->slot->registration ||
       context->slot->evidence.owner.instance.session!=*context->scope.epoch ||
       !extra_slot_evidence_valid(&context->slot->evidence) ||
       !binding_address(context->scope.game,0xfd9d41) || context->scope.game_size<=0xfd9d40 ||
       native_target!=context->scope.game+0xfd9d40 ||
       InterlockedCompareExchange(&binding_claimed,1,0))return 0;
    bound_call.context=*context;
    bound_call.bound_epoch=*context->scope.epoch;
    bound_call.bound_registration=context->slot->registration;
    bound_call.bound_owner=context->slot->evidence.owner.binding.owner;
    bound_call.bound_member=context->slot->evidence.member.entity;
    if(pair){
        size_t bytes=context->scope.api->size;
        if(bytes>sizeof bound_call.pair_api)bytes=sizeof bound_call.pair_api;
        bound_call.pair=*pair;
        bound_call.pair_api_bytes=bytes;
        memcpy(&bound_call.pair_api,context->scope.api,bytes);
    }
    bound_thread=context->scope.thread;
    InterlockedExchange(&binding_ready,1);
    /* Preparation already published the original target. Binding may not replace it.
     * Helper still disabled; installation/arming/drain remain separate gates. */
    return 1;
}
int active_call_bind_dormant(const ActiveMemberSdk* context,uintptr_t native_target)
{
    return active_call_bind_context(context,native_target,NULL);
}
int active_call_bind_pair_dormant(const ActiveMemberSdk* provider,uintptr_t native_target,
    const InventoryMembershipRegistry* registry,const InventorySlotHandle* handles,const uint32_t* selectors,unsigned count)
{
    ActiveCallPair pair;
    ActiveMemberSdk context;
    if(!provider || !provider->scope.epoch || provider->scope.thread!=GetCurrentThreadId() ||
       !active_pair_capture(&pair,registry,handles,selectors,count,provider->scope.thread,*provider->scope.epoch))return 0;
    context=*provider;
    context.slot=NULL;
    for(unsigned i=0;i<pair.count;++i)if(pair.slots[i].state){context.slot=pair.slots[i].state;break;}
    return active_call_bind_context(&context,native_target,&pair);
}
/* Append only a first completed registration to its unused configured position.
 * The resolver's busy lease protects the binding from reentrant callbacks. */
unsigned active_call_add_pair_member(const InventoryMembershipRegistry* registry,unsigned index,InventorySlotHandle handle,uint64_t epoch)
{
 unsigned result=ACB_REFUSED;
 if(index>=IMR_CAPACITY||!handle.serial||InterlockedCompareExchange(&binding_ready,0,0)!=1||
    GetCurrentThreadId()!=bound_thread)return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 if(InterlockedCompareExchange(&bound_call.enabled,0,0)&&!InterlockedCompareExchange(&bound_call.retired,0,0)&&
    bound_call.pair.registry==registry&&bound_call.bound_epoch==epoch&&bound_call.context.scope.epoch&&
    *bound_call.context.scope.epoch==epoch&&active_call_pair_source_current(&bound_call)&&
    index<bound_call.pair.count&&active_pair_capture_member(&bound_call.pair,&bound_call.pair.slots[index],handle,bound_thread,epoch))
  result=ACB_DONE;
 InterlockedExchange(&bound_call.busy,0);
 return result;
}
static int active_call_arm_context(uint64_t epoch,uint64_t registration,int paired)
{
 int ok=0;
 if(InterlockedCompareExchange(&binding_ready,0,0)!=1||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&bound_call.retired,0,0))return 0;
 InterlockedExchange(&bound_call.enabled,0);
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return 0;
 __try {
  InterlockedExchange(&bound_call.enabled,0);
  if(!InterlockedCompareExchange(&bound_call.retired,0,0)&&epoch==bound_call.bound_epoch&&
     paired==(bound_call.pair.registry!=NULL)&&bound_call.context.scope.epoch&&*bound_call.context.scope.epoch==epoch&&
     (paired ? active_call_pair_source_current(&bound_call)&&active_pair_intact(&bound_call.pair,bound_thread,epoch) :
       registration==bound_call.bound_registration&&active_call_lifetime_matches(&bound_call)&&
       extra_slot_evidence_valid(&bound_call.context.slot->evidence))){
   /* Release publication comes AFTER the full context and lifetime were copied. */
   InterlockedExchange(&bound_call.enabled,1);
   if(InterlockedCompareExchange(&bound_call.retired,0,0))InterlockedExchange(&bound_call.enabled,0);
   else ok=1;
  }
 } __finally {InterlockedExchange(&bound_call.busy,0);}
 return ok;
}
int active_call_arm(uint64_t epoch,uint64_t registration)
{return active_call_arm_context(epoch,registration,0);}
int active_call_arm_pair(uint64_t epoch)
{return active_call_arm_context(epoch,0,1);}
int active_call_pair_ready(const InventoryMembershipRegistry* registry,const InventorySlotHandle* handles,unsigned count,uint64_t epoch)
{
 if(!(registry&&handles&&InterlockedCompareExchange(&binding_ready,0,0)==1&&
    GetCurrentThreadId()==bound_thread&&InterlockedCompareExchange(&bound_call.enabled,0,0)&&
    !InterlockedCompareExchange(&bound_call.retired,0,0)&&epoch==bound_call.bound_epoch&&
    bound_call.context.scope.epoch&&*bound_call.context.scope.epoch==epoch&&
    bound_call.pair.registry==registry&&active_call_pair_source_current(&bound_call)&&count==bound_call.pair.count))return 0;
 for(unsigned i=0;i<count;++i)if(!imr_handle_equal(handles[i],bound_call.pair.slots[i].handle))return 0;
 return 1;
}
int active_call_disable(void)
{
 InterlockedExchange(&bound_call.enabled,0);
 /* An entrant that saw old enabled but has not acquired busy will recheck enabled
  * BEFORE any context read. Drain success therefore permits caller-owned cleanup. */
 return !InterlockedCompareExchange(&bound_call.busy,0,0);
}
int active_call_retire(void)
{
 InterlockedExchange(&bound_call.retired,1);
 return active_call_disable();
}
void active_call_stats(uint64_t* calls,uint64_t* overrides)
{
 if(calls)*calls=(uint64_t)InterlockedCompareExchange64(&helper_calls,0,0);
 if(overrides)*overrides=(uint64_t)InterlockedCompareExchange64(&helper_overrides,0,0);
}
uint64_t active_call_helper(const ActiveCallCapture* capture)
{
 uint64_t result=active_call_windows_resolve(&bound_call,capture);
 InterlockedIncrement64(&helper_calls);
 if(result)InterlockedIncrement64(&helper_overrides);
 return result;
}

/* Membership association is owner-only metadata. Resolver callbacks never read
 * these fields; the session registry and handle are retained, not inferred later. */
static const InventoryMembershipRegistry* active_membership_registry;
static InventorySlotHandle active_membership_handle;
static int active_membership_matches(const InventoryMembershipRegistry* registry,const InventorySlotHandle* h,const ActiveMemberSdk* context)
{
 const InventoryRegistryEntry* e;
 if(!registry||!h||!context||!context->slot||registry->retired||registry->thread!=GetCurrentThreadId()||
    h->index>=IMR_CAPACITY||h->session!=registry->session||h->incarnation!=registry->incarnation||h->owner!=registry->owner.binding.owner)return 0;
 e=&registry->entries[h->index];
 return e->used&&e->serial==h->serial&&e->selector==EIF163_EXTRA_SELECTOR&&e->state==context->slot&&e->registration==context->slot->registration&&
  e->transition&&e->transition->thread==registry->thread&&!e->transition->active&&context->slot->phase==EXTRA_BOUND&&
  context->slot->active<=1&&extra_slot_evidence_valid(&context->slot->evidence)&&imr_same_owner(registry,&context->slot->evidence);
}
unsigned active_call_note_registration(const InventoryMembershipRegistry* registry,const InventorySlotHandle* handle)
{
 if(InterlockedCompareExchange(&binding_ready,0,0)!=1||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&bound_call.retired,0,0)||bound_call.pair.registry||active_membership_registry||!active_call_lifetime_matches(&bound_call)||
    !active_membership_matches(registry,handle,&bound_call.context))return ACB_REFUSED;
 active_membership_handle=*handle;active_membership_registry=registry;return ACB_DONE;
}
static int active_call_same_provider(const ActiveMemberSdk* next)
{
 const ConstructorSdkScope* a=&bound_call.context.scope;const ConstructorSdkScope* b=&next->scope;
 return a->api==b->api&&a->mod==b->mod&&a->game==b->game&&a->exe==b->exe&&a->game_size==b->game_size&&a->exe_size==b->exe_size&&
  a->epoch==b->epoch&&a->thread==b->thread&&a->thread_user==b->thread_user&&a->thread_id==b->thread_id;
}
#ifdef EIF_SPLIT_RESIDENT_OWNER
static uint64_t detached_pair_incarnation;
int active_call_detach_retired_owner(const InventoryMembershipRegistry* prior)
{
 int detached=0;
 if(!prior||GetCurrentThreadId()!=bound_thread||InterlockedCompareExchange(&binding_ready,0,0)!=1||
    InterlockedCompareExchange(&bound_call.enabled,0,0)||
    InterlockedCompareExchange(&bound_call.busy,1,0))return 0;
 __try {
  if(!prior->retired||prior!=bound_call.pair.registry||
     InterlockedCompareExchange(&bound_call.retired,0,0))__leave;
  detached_pair_incarnation=prior->incarnation;
  bound_call.pair.registry=NULL;
  bound_call.context.slot=NULL;
  for(unsigned i=0;i<bound_call.pair.count;++i){
   uint32_t selector=bound_call.pair.slots[i].selector;
   bound_call.pair.slots[i]=(ActiveCallMember){.selector=selector};
  }
  detached=1;
 }__finally{InterlockedExchange(&bound_call.busy,0);}
 return detached;
}
#endif
unsigned active_call_rebind_pair_owner(const ActiveMemberSdk* next,const InventoryMembershipRegistry* registry,
 const InventorySlotHandle* handles,const uint32_t* selectors,unsigned count)
{
 unsigned result=ACB_REFUSED;ActiveCallPair pair;
 if(!next||!registry||GetCurrentThreadId()!=bound_thread||InterlockedCompareExchange(&binding_ready,0,0)!=1||
    InterlockedCompareExchange(&bound_call.retired,0,0)||InterlockedCompareExchange(&bound_call.enabled,0,0))return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 __try {
  const InventoryMembershipRegistry* prior=bound_call.pair.registry;
  if((prior&&(prior==registry||!prior->retired||registry->incarnation<=prior->incarnation))||
#ifdef EIF_SPLIT_RESIDENT_OWNER
     (!prior&&(!detached_pair_incarnation||registry->incarnation<=detached_pair_incarnation))||
#else
     !prior||
#endif
     count!=bound_call.pair.count||!active_call_same_provider(next)||!active_call_pair_source_current(&bound_call)||
     !active_pair_capture(&pair,registry,handles,selectors,count,bound_thread,bound_call.bound_epoch)||
     InterlockedCompareExchange(&bound_call.retired,0,0)||InterlockedCompareExchange(&bound_call.enabled,0,0))__leave;
  for(unsigned i=0;i<count;++i)if(pair.slots[i].selector!=bound_call.pair.slots[i].selector)__leave;
  const ExtraSlotState* first=NULL;
  for(unsigned i=0;i<count;++i)if(pair.slots[i].state){first=pair.slots[i].state;break;}
  bound_call.context=*next;bound_call.context.slot=first;bound_call.pair=pair;
#ifdef EIF_SPLIT_RESIDENT_OWNER
  detached_pair_incarnation=0;
#endif
  bound_call.bound_owner=registry->owner.binding.owner;
  bound_call.bound_registration=first->registration;
  bound_call.bound_member=first->evidence.member.entity;
  if(!InterlockedCompareExchange(&bound_call.retired,0,0))result=ACB_DONE;
 }__finally{InterlockedExchange(&bound_call.busy,0);}
 return result;
}
unsigned active_call_rebind_registration(const InventoryMembershipRegistry* registry,const EmdLedger* ledger,const EmdReceipt* receipt,
 const InventorySlotHandle* next_handle,const ActiveMemberSdk* next)
{
 unsigned result=ACB_REFUSED;const InventoryRegistryEntry* old;
 if(!registry||!ledger||!receipt||!next_handle||!next||InterlockedCompareExchange(&binding_ready,0,0)!=1||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&bound_call.retired,0,0)||InterlockedCompareExchange(&bound_call.enabled,0,0))return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 __try {
  if(InterlockedCompareExchange(&bound_call.retired,0,0)||InterlockedCompareExchange(&bound_call.enabled,0,0)||
     bound_call.pair.registry||active_membership_registry!=registry||!receipt->valid||!ledger->releases||ledger->uncertain||!emd_receipt_equal(receipt,&ledger->last)||
     receipt->session!=active_membership_handle.session||receipt->incarnation!=active_membership_handle.incarnation||
     receipt->serial!=active_membership_handle.serial||receipt->index!=active_membership_handle.index||receipt->owner!=active_membership_handle.owner||
     receipt->selector!=EIF163_EXTRA_SELECTOR||receipt->registration!=bound_call.bound_registration||receipt->member!=bound_call.bound_member||
     receipt->owner!=bound_call.bound_owner||receipt->session!=bound_call.bound_epoch||
     (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||!active_call_same_provider(next)||
     !active_membership_matches(registry,next_handle,next)||next_handle->serial<=active_membership_handle.serial||
     !next->scope.epoch||*next->scope.epoch!=bound_call.bound_epoch||
     (next->slot->registration==bound_call.bound_registration&&next->slot->evidence.member.entity==bound_call.bound_member))__leave;
  old=&registry->entries[active_membership_handle.index];if(old->used&&old->serial==active_membership_handle.serial)__leave;
  /* No SDK call/native effect. Helper remains disabled, and its context is
   * changed only while this writer owns the same busy lease as the resolver. */
  bound_call.context=*next;bound_call.bound_registration=next->slot->registration;
  bound_call.bound_owner=next->slot->evidence.owner.binding.owner;bound_call.bound_member=next->slot->evidence.member.entity;
  active_membership_handle=*next_handle;
  result=ACB_DONE;
 } __finally {InterlockedExchange(&bound_call.busy,0);}
 return result;
}

#include "successor_helper.h"
#include "helper_api.inc"
