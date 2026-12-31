/* Owner metadata handover only. Native target, hooks and provider scope stay fixed.
 * All supplied registry/slot/epoch/API storage remains resident. This drains only
 * helper context reads; callers still own native/action/consumer drain proof. */
#ifndef EIF_ACTIVE_MEMBER_CALL_HANDOVER_H
#define EIF_ACTIVE_MEMBER_CALL_HANDOVER_H
#include "active_member_call_binding.h"
#include "extra_membership_release.h"
enum {ACB_REFUSED=0,ACB_DONE=1,ACB_BUSY=2};
/* Record the actual initial registry membership once. Owner-only association
 * fields are not read by the helper and do not modify its enabled context. */
unsigned active_call_note_registration(const InventoryMembershipRegistry*,const InventorySlotHandle*);
/* Positions follow input configuration, independent of pickup order.
 * Prepare the same original target first. The owning selection path separately
 * verifies its one-shot replay binding before making test input available. */
int active_call_bind_pair_dormant(const ActiveMemberSdk*,uintptr_t,
    const InventoryMembershipRegistry*,const InventorySlotHandle*,const uint32_t*,unsigned);
int active_call_arm_pair(uint64_t epoch);
/* The owning tick supplies the freshly committed registry after retiring the
 * prior one. Replace only a disabled, idle paired binding; leave it dormant. */
unsigned active_call_rebind_pair_owner(const ActiveMemberSdk*,const InventoryMembershipRegistry*,
    const InventorySlotHandle*,const uint32_t*,unsigned);
unsigned active_call_add_pair_member(const InventoryMembershipRegistry*,unsigned,InventorySlotHandle,uint64_t);
int active_call_pair_ready(const InventoryMembershipRegistry*,const InventorySlotHandle*,unsigned,uint64_t);
/* Exact old membership must have a genuine matching release receipt. Current
 * successor lookup and identical provider scope are checked. Disabled on entry,
 * stays disabled; caller separately arms after all consumers are handed over. */
unsigned active_call_rebind_registration(const InventoryMembershipRegistry*,const EmdLedger*,const EmdReceipt*,const InventorySlotHandle*,const ActiveMemberSdk*);
#endif
