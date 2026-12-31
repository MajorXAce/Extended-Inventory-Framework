#ifndef EIF_HOST1_PUBLICATION_H
#define EIF_HOST1_PUBLICATION_H
#include "direct_pickup_call_bridge.h"
#include "native_pickup_invocation_scope.h"

/* The give RPC describes an ordinary replacement in the support slot. No input represents an extra item, so for any
 * extra the sender is skipped, whatever the item is and whatever is in hand. Only this exact, verified native
 * invocation qualifies; role 3 is what the pickup handler holds for a utility. */
static inline int eif_host1_omit_give(const NpsObserver* scope, const NpsRecord* record,
 const DpTransaction* transaction, uint64_t stack, uint64_t route, uint64_t token,
 uint32_t actor, uint32_t member, uint32_t role)
{
 return scope&&record&&record->stage==NPS_VERIFIED&&record->route==route&&token&&record->token==token&&
  record->native_stack==stack&&scope->context.owner==actor&&(uint32_t)record->original.args[3]==actor&&
  (uint32_t)record->original.args[2]==member&&role==3&&member&&member!=UINT32_MAX&&
  nps_verified_transaction(scope,record,transaction);
}
#endif
