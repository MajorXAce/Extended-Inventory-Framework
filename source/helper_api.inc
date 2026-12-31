/* Validate exact existing member/provider association before using the existing
 * arm service. No target preparation, dormant binding, hook or native call. */
unsigned active_call_arm_registration(const InventoryMembershipRegistry* registry,
 const InventorySlotHandle* handle,const ActiveMemberSdk* context){
 unsigned result=ACB_REFUSED;
 if(!registry||!handle||!context||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&binding_ready,0,0)!=1||
    InterlockedCompareExchange(&bound_call.retired,0,0)||InterlockedCompareExchange(&bound_call.enabled,0,0))return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 __try{
  if(context->slot==bound_call.context.slot&&active_membership_registry==registry&&imr_handle_equal(active_membership_handle,*handle)&&
     active_membership_matches(registry,handle,context)&&active_call_same_provider(context)&&
     active_call_lifetime_matches(&bound_call)&&!InterlockedCompareExchange(&bound_call.retired,0,0)&&
     !InterlockedCompareExchange(&bound_call.enabled,0,0)&&
     active_call_native_ready(context->scope.game,context->scope.game_size,context->scope.game+0xfd9d40))result=ACB_DONE;
 }__finally{InterlockedExchange(&bound_call.busy,0);}
 if(result!=ACB_DONE)return result;
 return active_call_arm(*context->scope.epoch,context->slot->registration)?ACB_DONE:ACB_REFUSED;
}

/* Request-time query: the existing lease excludes helper context users while
 * callback-capable session output is sampled. This never arms or grants entry. */
unsigned active_call_registration_ready(const InventoryMembershipRegistry* registry,
 const InventorySlotHandle* handle,const ActiveMemberSdk* context){
 unsigned result=ACB_REFUSED;HfSession first={0},last={0};void (*session)(HfMod*,HfSession*);
 if(!registry||!handle||!context||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&binding_ready,0,0)!=1||
    InterlockedCompareExchange(&bound_call.retired,0,0)||!InterlockedCompareExchange(&bound_call.enabled,0,0))return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 __try{
  if(context->slot!=bound_call.context.slot||active_membership_registry!=registry||!imr_handle_equal(active_membership_handle,*handle)||
     !active_membership_matches(registry,handle,context)||!active_call_same_provider(context)||!active_call_lifetime_matches(&bound_call)||
     !context->scope.api||!context->scope.api->session) __leave;
  session=context->scope.api->session;session(context->scope.mod,&first);
  if(context->scope.api->session!=session||memcmp(&first,&context->scope.armed_session,sizeof first)) __leave;
  session(context->scope.mod,&last);
  if(context->scope.api->session!=session||memcmp(&first,&last,sizeof first)||!active_call_same_provider(context)||!active_call_lifetime_matches(&bound_call)||
     !active_membership_matches(registry,handle,context)||!imr_handle_equal(active_membership_handle,*handle)||
     InterlockedCompareExchange(&bound_call.retired,0,0)||!InterlockedCompareExchange(&bound_call.enabled,0,0)||
     InterlockedCompareExchange(&preparation_state,0,0)!=2||prepared_game!=context->scope.game||prepared_game_size!=context->scope.game_size||
     (uintptr_t)InterlockedCompareExchangePointer(&active_call_native_target,NULL,NULL)!=context->scope.game+0xfd9d40) __leave;
  result=ACB_DONE;
 }__finally{InterlockedExchange(&bound_call.busy,0);}
 return result;
}

/* Existing admitted request only: provider/session qualification, never arm. */
static int active_pending_membership(const InventoryMembershipRegistry* registry,
 const InventorySlotHandle* h,const ActiveMemberSdk* context,const ExtraSelectionEntry* pending){
 const InventoryRegistryEntry* e;
 if(!registry||!h||!context||!context->slot||!pending||registry->retired||registry->thread!=GetCurrentThreadId()||
    h->index>=IMR_CAPACITY||h->session!=registry->session||h->incarnation!=registry->incarnation||h->owner!=registry->owner.binding.owner)return 0;
 e=&registry->entries[h->index];
 return e->used&&e->serial==h->serial&&e->selector==EIF163_EXTRA_SELECTOR&&e->state==context->slot&&e->registration==context->slot->registration&&
  e->transition==pending&&pending->active&&!pending->interrupted&&pending->thread==registry->thread&&pending->token&&
  pending->token==pending->serial&&pending->registration==e->registration&&pending->member==context->slot->evidence.member.entity&&
  pending->owner==registry->owner.binding.owner&&pending->manager==registry->owner.binding.manager&&pending->row==registry->owner.binding.row&&
  context->slot->phase==EXTRA_BOUND&&context->slot->active<=1&&extra_slot_evidence_valid(&context->slot->evidence)&&
  imr_same_owner(registry,&context->slot->evidence);
}
unsigned active_call_pending_session_ready(const InventoryMembershipRegistry* registry,
 const InventorySlotHandle* handle,const ActiveMemberSdk* context,const ExtraSelectionEntry* pending){
 unsigned result=ACB_REFUSED;HfSession first={0},last={0};ExtraSelectionEntry saved;void (*session)(HfMod*,HfSession*);
 if(!registry||!handle||!context||!pending||GetCurrentThreadId()!=bound_thread||
    InterlockedCompareExchange(&binding_ready,0,0)!=1||InterlockedCompareExchange(&bound_call.retired,0,0)||
    !InterlockedCompareExchange(&bound_call.enabled,0,0))return ACB_REFUSED;
 if(InterlockedCompareExchange(&bound_call.busy,1,0))return ACB_BUSY;
 __try{
  if(context->slot!=bound_call.context.slot||active_membership_registry!=registry||!imr_handle_equal(active_membership_handle,*handle)||
     !active_pending_membership(registry,handle,context,pending)||!active_call_same_provider(context)||!active_call_lifetime_matches(&bound_call)||
     !context->scope.api||!context->scope.api->session)__leave;
  saved=*pending;session=context->scope.api->session;session(context->scope.mod,&first);
  if(context->scope.api->session!=session||memcmp(&first,&context->scope.armed_session,sizeof first))__leave;
  session(context->scope.mod,&last);
  if(context->scope.api->session!=session||memcmp(&first,&last,sizeof first)||!active_call_same_provider(context)||!active_call_lifetime_matches(&bound_call)||
     !active_pending_membership(registry,handle,context,pending)||memcmp(&saved,pending,sizeof saved)||
     !imr_handle_equal(active_membership_handle,*handle)||InterlockedCompareExchange(&bound_call.retired,0,0)||
     !InterlockedCompareExchange(&bound_call.enabled,0,0)||InterlockedCompareExchange(&preparation_state,0,0)!=2||
     prepared_game!=context->scope.game||prepared_game_size!=context->scope.game_size||
     (uintptr_t)InterlockedCompareExchangePointer(&active_call_native_target,NULL,NULL)!=context->scope.game+0xfd9d40)__leave;
  result=ACB_DONE;
 }__finally{InterlockedExchange(&bound_call.busy,0);}
 return result;
}
