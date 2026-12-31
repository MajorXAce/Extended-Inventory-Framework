#ifndef EIF_SUCCESSOR_SELECTION_HELPER_H
#define EIF_SUCCESSOR_SELECTION_HELPER_H
#include "active_member_call_handover.h"
#include "extra_selection_entry.h"
enum {ESA_FRESH=0,ESA_CHECKING,ESA_READY,ESA_FAILED};
enum {ESA_REFUSED=0,ESA_ENABLED,ESA_BUSY,ESA_STARTUP,ESA_IDENTITY,ESA_SOURCE,ESA_HELPER};
unsigned active_call_arm_registration(const InventoryMembershipRegistry*,const InventorySlotHandle*,const ActiveMemberSdk*);
unsigned active_call_registration_ready(const InventoryMembershipRegistry*,const InventorySlotHandle*,const ActiveMemberSdk*);
unsigned active_call_pending_session_ready(const InventoryMembershipRegistry*,const InventorySlotHandle*,const ActiveMemberSdk*,const ExtraSelectionEntry*);
#endif
