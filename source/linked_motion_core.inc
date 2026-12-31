static volatile LONG linked_motion_entered, linked_motion_entities, linked_motion_retire_route;

static void eif_linked_motion_entities_ready(HfMod* mod,HfEvent event,void* user)
{
    if (event==HF_EVENT_ENTITIES_READY && mod==eif_slots_mod && user==&eif_utility_registration)
        InterlockedExchange(&linked_motion_entities,1);
}

int eif_linked_motion_entities_seen(void)
{
    return InterlockedCompareExchange(&linked_motion_entities,0,0)!=0;
}

int eif_linked_motion_exact_hold(uint32_t actor,uint32_t item)
{
    EifTmpAdapter* adapter=pair_tmp_adapter;
    BlinkScope scope=pair_blink_edges.equip;
    PairBlinkProof proof={adapter,0};
    uint32_t held=0;
    return InterlockedCompareExchange(&linked_motion_retire_route,0,0) &&
        eif_linked_motion_entities_seen() &&
        adapter && scope.sequence && scope.actor==actor && scope.member==item &&
        scope.resource==BLINK_RESOURCE && pair_owner() &&
        pair_blink_scope(&proof,&scope,BL_EQUIP) &&
        eif_tmprd_actual_hand(adapter->native.reads,&held) && held==item;
}

/* The direct call originates only after Motion's confirmed Drop and fresh
 * descriptor/active hand read. Keep native forwarding even if our pose scope
 * has ceased to be eligible by the time Motion reaches retirement. */
void eif_linked_motion_retire(EifMotionRetire original,uintptr_t manager,uint32_t actor,uint32_t item)
{
    EifTmpAdapter* adapter=pair_tmp_adapter;
    BlinkScope scope=pair_blink_edges.equip;
    const int tracked=pair_hip_ticket.open && !pair_throw_close.active &&
        blink_same_scope(scope,pair_hip_ticket.hidden.scope) && eif_linked_motion_exact_hold(actor,item);
    int returned=0;
    if (tracked) {
        pair_throw_close.scope=scope;
        pair_throw_close.active=1;
        pair_throw_close.returned=pair_throw_close.departed=0;
    }
    __try {
        original(manager,actor,1);
        returned=1;
    } __finally {
        if (tracked && !returned) pair_throw_close.active=0;
    }
    if (tracked) pair_hip_retire_returned(adapter,&scope);
}
