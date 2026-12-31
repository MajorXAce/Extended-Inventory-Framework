/* The table is authoritative for the local lifetime. The owner registry still owns
 * the resident transition and its borrowers. No game reads in the commit. */
static int ct_local_domain(const InventoryMembershipRegistry* registry)
{
    return registry && !registry->retired && registry->thread == GetCurrentThreadId() &&
        registry->session && registry->session == cand_session.epoch_cell;
}

static const CtEntry* ct_local_candidate(const InventoryMembershipRegistry* registry,
    uint32_t slot, const EntityInstance* member, int replacing)
{
    const CtEntry* empty = NULL;
    const CtEntry* victim = NULL;
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        const CtEntry* entry = &ct_table.entries[i];
        if (!entry->character) {
            if (!empty) empty = entry;
            continue;
        }
        if (entry->character == registry->owner.binding.owner && entry->slot == slot) {
            if (!replacing || entry->incarnation != registry->incarnation) return NULL;
            victim = entry;
        }
        if (entry->item == member->entity) return NULL;
    }
    return victim ? victim : empty;
}

int ct_local_space(const InventoryMembershipRegistry* registry,uint32_t slot,
    const EntityInstance* member,int replacing)
{
    if (!ct_local_domain(registry)) return 0;
    return ct_table.session != registry->session || ct_local_candidate(registry,slot,member,replacing);
}

int ct_local_reserve(const InventoryMembershipRegistry* registry,uint32_t slot,
    const ExtraSlotEvidence* current,uint64_t registration,InventorySlotHandle* handle,unsigned* index)
{
    if (!ct_local_domain(registry) || !registration || registry->serial == UINT64_MAX ||
        !imr_same_owner(registry,current) || !extra_slot_evidence_valid(current)) return 0;
    ct_session(&ct_table,registry->session);
    const CtEntry* entry = ct_local_candidate(registry,slot,&current->member,0);
    if (!entry) return 0;
    *index = (unsigned)(entry - ct_table.entries);
    *handle = (InventorySlotHandle){registry->session,registry->incarnation,registry->serial + 1,
                                  registry->owner.binding.owner,0};
    return 1;
}

void ct_local_publish(unsigned index,const InventorySlotHandle* handle,uint32_t slot,
    const ExtraSlotEvidence* current,uint64_t registration,uint64_t resource)
{
    ct_table.entries[index] = (CtEntry){
        .character=handle->owner,.slot=slot,.item=current->member.entity,
        .generation=current->member.generation,.registry=current->member.registry,
        .resource=resource,.registration=registration,.serial=handle->serial,
        .incarnation=handle->incarnation,.generations=current->member.generations,
        .owner_generation=current->owner.instance.generation,.lifetime_index=handle->index
    };
}

int ct_local_matches(const InventoryMembershipRegistry* registry,uint32_t slot,
    const InventorySlotHandle* handle,const ExtraSlotEvidence* current,uint64_t registration)
{
    if (!ct_local_domain(registry) || ct_table.session != registry->session ||
        !imr_same_owner(registry,current) || handle->session != ct_table.session ||
        handle->incarnation != registry->incarnation || handle->owner != registry->owner.binding.owner)
        return 0;
    const CtEntry* row = ct_find(&ct_table, handle->owner, slot);
    return row && row->incarnation == handle->incarnation && row->serial == handle->serial &&
        row->lifetime_index == handle->index && row->registration == registration &&
        row->owner_generation == current->owner.instance.generation &&
        row->item == current->member.entity && row->generation == current->member.generation &&
        row->registry == current->member.registry && row->generations == current->member.generations &&
        row->resource == binding_u64(current->descriptor);
}

/* Resolve occupant from publication, then index the transition lifetime.
 * This is an owner-thread metadata check. Callers still prove native state. */
static int ct_local_resident(const InventoryMembershipRegistry* registry,const CtEntry* row,
    int require_idle,InventoryMemberResult* output)
{
    if (!row || row->character != registry->owner.binding.owner || row->lifetime_index >= IMR_CAPACITY)
        return 0;
    const InventorySlotHandle handle = {registry->session,row->incarnation,row->serial,
                                        row->character,row->lifetime_index};
    const InventoryRegistryEntry* resident = &registry->entries[handle.index];
    const ExtraSlotState* state = resident->state;
    if (!row->serial || !resident->used || !state || !resident->transition || resident->serial != row->serial ||
        resident->registration != row->registration || state->registration != row->registration ||
        resident->transition->thread != registry->thread ||
        (require_idle && resident->transition->active) || state->phase != EXTRA_BOUND ||
        !extra_slot_evidence_valid(&state->evidence) || !imr_same_owner(registry,&state->evidence) ||
        extra_slot_selector(state) != row->slot || row->incarnation != registry->incarnation ||
        row->owner_generation != state->evidence.owner.instance.generation ||
        row->item != state->evidence.member.entity || row->generation != state->evidence.member.generation ||
        row->registry != state->evidence.member.registry || row->generations != state->evidence.member.generations ||
        row->resource != binding_u64(state->evidence.descriptor))
        return 0;
    *output = (InventoryMemberResult){row->item,row->registration,handle};
    return 1;
}

unsigned ct_local_selected(const InventoryMembershipRegistry* registry,uint32_t selector,
    const InventorySlotHandle* expected,int require_idle,InventoryMemberResult* output)
{
    InventoryMemberResult selected = {0};
    if (selector < IMR_FIRST_EXTRA_SELECTOR) return IMR_NATIVE;
    if (!output || !ct_local_domain(registry) || ct_table.session != registry->session ||
        !ct_local_resident(registry,ct_find(&ct_table,registry->owner.binding.owner,selector),require_idle,&selected) ||
        (expected && !imr_handle_equal(*expected,selected.handle)))
        return IMR_REFUSE;
    *output = selected;
    return IMR_MEMBER;
}

int ct_local_has_member(const InventoryMembershipRegistry* registry)
{
    InventoryMemberResult member;
    if (!ct_local_domain(registry) || ct_table.session != registry->session) return 0;
    for (unsigned i = 0; i < CT_CAPACITY; ++i)
        if (ct_local_resident(registry,&ct_table.entries[i],0,&member)) return 1;
    return 0;
}

unsigned ct_local_lookup(const InventoryMembershipRegistry* registry,const InventoryMemberQuery* query,
    const InventorySlotHandle* expected,const ExtraSlotEvidence* current,InventoryMemberResult* output)
{
    if (!query) return IMR_REFUSE;
    if (query->selector < IMR_FIRST_EXTRA_SELECTOR) return IMR_NATIVE;
    if (!ct_local_domain(registry) || !query->session_ready || !output ||
        query->thread != registry->thread || query->session != registry->session ||
        (query->use != IMR_OWNED && query->use != IMR_SELECTED)) return IMR_REFUSE;
    const CtEntry* row = ct_find(&ct_table,query->owner,query->selector);
    if (!row || row->lifetime_index >= IMR_CAPACITY) return IMR_REFUSE;
    const InventorySlotHandle handle = {query->session,row->incarnation,row->serial,
                                        query->owner,row->lifetime_index};
    if ((expected && !imr_handle_equal(*expected,handle)) ||
        !ct_local_matches(registry,query->selector,&handle,current,row->registration))
        return IMR_REFUSE;
    const InventoryRegistryEntry* resident = &registry->entries[handle.index];
    if (!resident->state || !resident->transition || resident->serial != handle.serial ||
        resident->transition->thread != registry->thread ||
        resident->state->registration != row->registration ||
        !extra_slot_current(resident->state,current)) return IMR_REFUSE;
    if (query->use == IMR_SELECTED && (resident->transition->active ||
        binding_u32(current->owner.row + 28) != query->selector || query->held != row->item))
        return IMR_REFUSE;
    *output = (InventoryMemberResult){row->item,row->registration,handle};
    return IMR_MEMBER;
}

/* After the old readers have drained, discard only the retired owner's
 * carried metadata. Native attachment and resident storage are untouched. */
void ct_local_retire_owner(const InventoryMembershipRegistry* registry)
{
    if (!registry->retired || !registry->incarnation || registry->thread != GetCurrentThreadId() ||
        !registry->session || registry->session != ct_table.session ||
        registry->session != cand_session.epoch_cell) return;
    for (unsigned i = 0; i < CT_CAPACITY; ++i) {
        CtEntry* entry = &ct_table.entries[i];
        if (entry->character == registry->owner.binding.owner && entry->incarnation == registry->incarnation)
            memset(entry,0,sizeof *entry);
    }
}

void ct_local_retire(const InventoryMembershipRegistry* registry,uint32_t slot,
    const InventorySlotHandle* handle,const ExtraSlotEvidence* current,uint64_t registration)
{
    if (!ct_local_matches(registry,slot,handle,current,registration)) return;
    CtEntry* row = ct_find(&ct_table,handle->owner,slot);
    memset(row,0,sizeof *row);
}
