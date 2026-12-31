/* Owner-thread suspension identity. All borrowed storage stays resident.
 * Success closes only this row helper; it grants no native effect or retirement. */
#ifndef EIF_NATIVE_ROW_SUSPENSION_H
#define EIF_NATIVE_ROW_SUSPENSION_H
#include "inventory_membership_registry.h"
typedef struct NativeRowSuspensionIdentity {
 const InventoryMembershipRegistry* registry;const ExtraSlotState* state;
 InventorySlotHandle handle;uint64_t registration;uint32_t member;unsigned thread;
} NativeRowSuspensionIdentity;
enum {NSX_SUSPEND_REFUSED=0,NSX_SUSPEND_BUSY,NSX_SUSPEND_RETAINED,NSX_SUSPEND_TERMINAL};
/* Same owning translation unit; no resume/rebind/reset API. Retry only while
 * this exact membership is still current, before any removal or metadata edit. */
static unsigned nsx_suspend_member(const NativeRowSuspensionIdentity* identity);
#endif
