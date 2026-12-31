/* The extra items registered to this PC's own character, for the teammate list. Included after the pair tables.
 * Registration alone does not mean carried: the channel also checks that the item is still on the character. */
static unsigned ac_carried(AcCarried* out, unsigned capacity)
{
    const InventoryMembershipRegistry* registry = cand_registry();
    unsigned count = 0;
    if (!pair_owner() || cand.stopped || !registry || registry->retired) return 0;
    for (unsigned i = 0; i < eif_pair_actor.count && i < IMR_CAPACITY && count < capacity; ++i) {
        const PairSelectionMember* member = &pair_selection.members[i];
        PickupMemberContext* pickup = member->pickup;
        if (pickup && pickup->runtime.extra.phase == EXTRA_BOUND &&
            pfc_target(&eif_pair_actor.frames, pickup->registered) == pickup)
            out[count++] = (AcCarried){registry->owner.binding.owner,
                pickup->runtime.extra.evidence.member.entity, pickup->selector};
    }
    return count;
}
