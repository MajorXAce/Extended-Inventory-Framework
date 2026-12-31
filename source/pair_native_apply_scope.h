/* Facts valid only while the existing native apply original runs. These do not
 * select a held member, grant an effect, or link this call to an older request. */
#ifndef EIF_PAIR_NATIVE_APPLY_SCOPE_H
#define EIF_PAIR_NATIVE_APPLY_SCOPE_H
#ifdef EIF_163_PAIR_PICKUP
typedef struct PairNativeMemberEvidence {
 InventorySlotHandle handle;
 uint64_t registration,lifetime,pickup_identity;
 unsigned selector;
 ExtraSlotEvidence expected;
} PairNativeMemberEvidence;
typedef struct PairNativeApplyScope {
 struct PairNativeApplyScope* previous;
 unsigned live,valid,faulted,thread,callbacks,owner;
 uint64_t manager,record,epoch;
 HfSession session;
 /* Snapshot the configured registrations, not active/entry markers.
  * Only the later native OUT frame chooses which tuple must be verified. */
 PairNativeMemberEvidence members[IMR_CAPACITY];
} PairNativeApplyScope;
#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
#include "joined_samples_replica_types.h"
#include "temporary_equip.h"
typedef struct SorScope {
 struct SorScope* previous;
 uintptr_t manager;
 uint64_t row;
 uint32_t actor, old_selector, removal, raw_index, temporary, lane, result;
 unsigned target, nested, outgoing, incoming, stage;
 EifEquipEntry entry;
 JsIdentityScope identity;
 JscEntity owner, member;
} SorScope;
static void sor_begin(SorScope*,void*,uint32_t,uint32_t,uint64_t);
static void sor_end(SorScope*,unsigned);
#define SOR_ENTER(MANAGER,OWNER,SELECTION,CALLER) \
 SorScope sor_local; sor_begin(&sor_local,(MANAGER),(OWNER),(SELECTION),(CALLER));
#define SOR_LEAVE() sor_end(&sor_local,AbnormalTermination());
#else
#define SOR_ENTER(MANAGER,OWNER,SELECTION,CALLER)
#define SOR_LEAVE()
#endif
static __declspec(thread) PairNativeApplyScope* pair_native_apply_scope;
static void pair_native_apply_begin(PairNativeApplyScope*,unsigned,void*,uint32_t,uint32_t,uint64_t);
static void pair_native_apply_end(PairNativeApplyScope*,unsigned);
#define PAIR_NATIVE_APPLY_CALL(ENABLED,MANAGER,OWNER,SELECTION,CALLER,CALL) do { \
 PairNativeApplyScope pnas_local; \
 pair_native_apply_begin(&pnas_local,(ENABLED),(MANAGER),(OWNER),(SELECTION),(CALLER)); \
 SOR_ENTER(MANAGER,OWNER,SELECTION,CALLER) \
 __try {CALL;} __finally {SOR_LEAVE() pair_native_apply_end(&pnas_local,AbnormalTermination());} \
} while(0)
#else
#define PAIR_NATIVE_APPLY_CALL(ENABLED,MANAGER,OWNER,SELECTION,CALLER,CALL) CALL
#endif
#endif
