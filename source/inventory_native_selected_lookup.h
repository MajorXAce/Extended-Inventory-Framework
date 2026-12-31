/* Read-only extension of a native-selected row. No engine reads or effect authority.
 * The caller must qualify current native row/owner/epoch provenance. Native code
 * remains responsible for candidate enumeration and member-query validity. */
#ifndef EIF_INVENTORY_NATIVE_SELECTED_LOOKUP_H
#define EIF_INVENTORY_NATIVE_SELECTED_LOOKUP_H
#include "inventory_membership_registry.h"
typedef struct InventoryNativeSelectedRow {
 uint64_t session,manager,row;uint32_t owner,selector;unsigned thread;
} InventoryNativeSelectedRow;
static inline unsigned inventory_native_selected_lookup(const InventoryMembershipRegistry* registry,
 const InventoryNativeSelectedRow* native,const InventorySlotHandle* expected,InventoryMemberResult* output)
{
 if(!native||!output)return IMR_REFUSE;
 if(native->selector<IMR_FIRST_EXTRA_SELECTOR)return IMR_NATIVE; /* Preserve the platform's validity/fallback decision. */
 if(!registry||registry->retired||!native->session||native->session!=registry->session||native->thread!=registry->thread||
    native->manager!=registry->owner.binding.manager||native->row!=registry->owner.binding.row||
    native->owner!=registry->owner.binding.owner||native->owner!=registry->owner.instance.entity||
    native->session!=registry->owner.instance.session)return IMR_REFUSE;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 return ct_local_selected(registry,native->selector,expected,0,output);
#else
 InventoryMemberResult result={0};
 for(unsigned i=0;i<IMR_CAPACITY;++i){
  const InventoryRegistryEntry* item=&registry->entries[i];const ExtraSlotState* state=item->state;InventorySlotHandle handle;
  if(!item->used||item->selector!=native->selector)continue;
  handle=(InventorySlotHandle){registry->session,registry->incarnation,item->serial,native->owner,i};
  if((expected&&!imr_handle_equal(*expected,handle))||!state||!item->transition||item->transition->thread!=native->thread||
     state->registration!=item->registration||state->phase!=EXTRA_BOUND||!extra_slot_evidence_valid(&state->evidence)||
     !entity_instance_same_lifetime(&state->evidence.owner.instance,&registry->owner.instance)||
     !snapshot_binding_equal(&state->evidence.owner.binding,&registry->owner.binding))return IMR_REFUSE;
  result.member=state->evidence.member.entity;result.member_registration=state->registration;result.handle=handle;*output=result;return IMR_MEMBER;
 }
 return IMR_REFUSE;
#endif
}
#endif