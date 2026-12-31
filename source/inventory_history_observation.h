/* OFFLINE observation-to-plan adapter. No native read/write or publication.
 * Inputs are caller-validated snapshots at named native boundaries, not evidence
 * that an arbitrary matching record came from that branch. */
#ifndef EIF_INVENTORY_HISTORY_OBSERVATION_H
#define EIF_INVENTORY_HISTORY_OBSERVATION_H
/* Native mode/request0 is valid; it is not a remembered weapon/entity identity.
 * All owner, provenance, serial and publication checks remain independent. */
#include "inventory_history.h"
typedef struct HistoryNativeWords {uint32_t owner,mode,recent,weapon;} HistoryNativeWords;
enum {IHO_MAIN=1,IHO_SUPPORT_RESET=2,IHO_INVALID_RESET=3};
typedef struct InventoryHistoryPlan {
 InventoryHistory next;HistoryNativeWords observed,desired;unsigned native_fields_changed;
} InventoryHistoryPlan;
static inline int iho_plan(const InventoryHistory* history,unsigned thread,uint32_t owner,uint64_t session,
 HistoryNativeWords before,uint32_t requested,HistoryNativeWords after,unsigned boundary,
 const InventoryHistoryRef* outgoing_extra,unsigned extra_class,InventoryHistoryPlan* output)
{
 InventoryHistoryPlan plan={0};HistoryNativeWords expected=before;
 if(!ih_context(history,thread,owner,session)||!output||before.owner!=owner||after.owner!=owner||
  requested==UINT32_MAX||before.recent!=history->recent.selector||before.weapon!=history->weapon.selector)return 0;
 /* Exact reviewed original main writer rules; validate its result before proposing extensions. */
 expected.mode=requested;
 if(before.mode>=1&&before.mode<=4&&before.mode!=requested){expected.recent=before.mode;if(before.mode<=3)expected.weapon=before.mode;}
 if((boundary==IHO_SUPPORT_RESET&&requested!=3)||(boundary==IHO_INVALID_RESET&&requested!=4))return 0;
 if(boundary==IHO_SUPPORT_RESET||boundary==IHO_INVALID_RESET){expected.mode=1;expected.weapon=1;}
 else if(boundary!=IHO_MAIN)return 0;
 if(after.mode!=expected.mode||after.recent!=expected.recent||after.weapon!=expected.weapon)return 0;
 plan.next=*history;
 /* History timing belongs to validated state mutation, NOT settled weapon completion.
  * Plan remains private until a later platform integration can publish consistently. */
 if(!ih_record_departure(&plan.next,thread,owner,session,before.mode,requested,outgoing_extra,extra_class))return 0;
 if(boundary==IHO_SUPPORT_RESET||boundary==IHO_INVALID_RESET){
  InventoryHistoryRef primary={0};primary.selector=1;plan.next.weapon=primary;
 }
 plan.observed=after;plan.desired=after;plan.desired.recent=plan.next.recent.selector;plan.desired.weapon=plan.next.weapon.selector;
 plan.native_fields_changed=(plan.desired.recent!=after.recent?IH_RECENT:0)|(plan.desired.weapon!=after.weapon?IH_WEAPON:0);
 *output=plan;return 1;
}
/* Reset site AFTER an admitted main callback: reconcile current extended history,
 * do not replay departure against the old pre-function snapshot a second time. */
static inline int iho_reset_current(const InventoryHistory* history,unsigned thread,uint32_t owner,uint64_t session,
 HistoryNativeWords before,HistoryNativeWords after,unsigned boundary,uint32_t requested,InventoryHistoryPlan* output)
{
 InventoryHistoryPlan plan={0};InventoryHistoryRef primary={0};
 if(!ih_context(history,thread,owner,session)||!output||before.owner!=owner||after.owner!=owner||
  (before.mode!=requested&&!(boundary==IHO_INVALID_RESET&&requested==4&&before.mode==3))||
  before.recent!=history->recent.selector||before.weapon!=history->weapon.selector||
  !((boundary==IHO_SUPPORT_RESET&&requested==3)||(boundary==IHO_INVALID_RESET&&requested==4))||
  after.mode!=1||after.recent!=before.recent||after.weapon!=1)return 0;
 plan.next=*history;primary.selector=1;plan.next.weapon=primary;plan.observed=plan.desired=after;*output=plan;return 1;
}
#endif
