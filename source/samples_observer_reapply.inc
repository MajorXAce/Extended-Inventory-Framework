/* Private 002 observer trial. The native switch still removes and re-wields.
 * The only new answer feeds XR_IN the same replica that native just removed. */
enum {
    SOR_REPORTS = 24,
    SOR_NO_OUT = 0, SOR_OLD_SELECTOR, SOR_OLD_ROW, SOR_OLD_REPLICA,
    SOR_CHANNEL, SOR_UNMATCHED, SOR_REMOVAL, SOR_NEW_ROW, SOR_NEW_REPLICA,
    SOR_NESTED, SOR_ACCEPT, SOR_NO_IN
};
typedef struct SorReceipt {
    volatile LONG ready;
    uint32_t actor, old_selector, removal, raw_index, temporary, lane;
    uint32_t member_net, generation, result, stage, hand, hand_read;
    uint32_t requested_hand, requested_read;
    uint64_t row, epoch;
} SorReceipt;
static SorReceipt sor_receipts[SOR_REPORTS];
static volatile LONG sor_written;
static __declspec(thread) SorScope* sor_current;
/* The listener is after the native original returns. This thread-local
 * association is for the receipt only and expires at the next apply. */
static __declspec(thread) struct {
    SorScope proof;
    SorReceipt* receipt;
    uint64_t time;
} sor_listener;

static int sor_same_entry(const SorScope* scope)
{
    return eif_equip_entry_equal(&scope->entry,eif_closed_samples_entry());
}

static void sor_begin(SorScope* scope, void* manager, uint32_t actor, uint32_t selector, uint64_t caller)
{
    sor_listener.receipt = NULL;
    *scope = (SorScope){0};
    scope->previous = sor_current;
    if (scope->previous) {
        scope->previous->nested = 1;
        scope->nested = 1;
    }
    scope->manager = (uintptr_t)manager;
    scope->actor = actor;
    const EifEquipEntry* entry=eif_closed_samples_entry();
    scope->target = !scope->nested && entry && selector==entry->selector && h1_game &&
        caller == h1_game + 0xb7d7e5u && valid_id(actor) &&
        actor != (uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0) &&
        InterlockedCompareExchange(&pair_tmp_startup_published,0,0);
    if (scope->target) scope->entry=*entry;
    scope->raw_index = scope->lane = UINT32_MAX;
    sor_current = scope;
}

static int sor_read_row(uint64_t row, uint32_t actor, uint32_t expected,
                        uint32_t* temporary, uint32_t* lane)
{
    unsigned char fields[16];
    uint32_t support;
    if (!snapshot_binding_read(pair_tmp_read,NULL,row+0x10,fields,sizeof fields) ||
        binding_u32(fields+12) != expected) return 0;
    *temporary = binding_u32(fields);
    return h1_stock(actor,&support,lane);
}

static int sor_remote_pair(SorScope* scope, uint32_t key)
{
    JscEntity owner = {0}, member = {0};
    if (!valid_id(key) || key == scope->actor ||
        !jsc_live(&scope->identity,scope->actor,&owner) || owner.authority ||
        !jsc_live(&scope->identity,key,&member) || member.authority ||
        binding_u64(member.descriptor.bytes) != scope->entry.resource ||
        !jsc_close(&scope->identity)) return 0;
    if (scope->member.life.entity)
        return jsc_same(&owner,&scope->owner) && jsc_same(&member,&scope->member);
    scope->owner = owner;
    scope->member = member;
    return 1;
}

static void sor_requested(uint32_t actor, uint32_t selector, uint64_t row, uint64_t manager)
{
    SorReceipt* receipt = sor_listener.receipt;
    SorScope* proof = &sor_listener.proof;
    uint32_t support;
    if (!receipt || proof->actor != actor || proof->row != row ||
        proof->manager != manager || selector != proof->entry.selector) return;
    sor_listener.receipt = NULL;
    if (!sor_same_entry(proof) || GetTickCount64() - sor_listener.time > 50 || !jsc_close(&proof->identity) ||
        InterlockedCompareExchange(&receipt->ready,1,1) != 1) return;
    receipt->requested_read = h1_stock(actor,&support,&receipt->requested_hand) &&
        sor_remote_pair(proof,proof->member.life.entity);
}

static void sor_prepare(unsigned kind, ExtraRegisterFrame* frame, uint32_t actor,
                        uint32_t selector, uint64_t row, unsigned phase, uint32_t raw_removal,
                        unsigned* result, uint32_t* member)
{
    SorScope* scope = sor_current;
    uint32_t temporary = 0, lane = 0, checked_actor = 0, checked_selector = 0;
    uint64_t checked_row = 0;
    if (kind == XR_APPLY_REQUESTED) {
        sor_requested(actor,selector,row,frame->gpr[XR_R13]);
        return;
    }
    if (!scope || !scope->target || actor != scope->actor ||
        frame->gpr[XR_R13] != scope->manager) return;
    if (kind == XR_OUT) {
        if (scope->outgoing++) {scope->nested = 1; return;}
        scope->old_selector = selector;
        scope->row = row;
        scope->stage = SOR_OLD_SELECTOR;
        if ((selector != 4 && selector != 5) || *result != XR_NATIVE || scope->nested) return;
        scope->stage = SOR_OLD_ROW;
        if (!sor_read_row(row,actor,selector,&temporary,&lane)) return;
        scope->temporary = temporary;
        scope->lane = lane;
        if (!temporary || lane != temporary) return;
        scope->stage = SOR_OLD_REPLICA;
        if (js_identity_scope(&scope->identity) && sor_remote_pair(scope,temporary))
            scope->stage = SOR_NO_IN;
        return;
    }
    if (kind != XR_IN || selector != scope->entry.selector) return;
    if (scope->incoming++) {scope->nested = 1; return;}
    scope->temporary = 0;
    scope->lane = UINT32_MAX;
    scope->result = *result;
    scope->removal = raw_removal;
    scope->raw_index = (uint32_t)frame->gpr[XR_R8];
    if (scope->nested) {scope->stage = SOR_NESTED; return;}
    if (*result != XR_NATIVE || phase != AC_SLOT_EMPTY) {scope->stage = SOR_CHANNEL; return;}
    if (!scope->member.life.entity) return;
    scope->stage = SOR_UNMATCHED;
    if (scope->row != row || !sor_same_entry(scope)) return;
    scope->stage = SOR_REMOVAL;
    if (scope->raw_index != 0 || scope->removal != scope->member.life.entity) return;
    scope->stage = SOR_NEW_REPLICA;
    if (!sor_remote_pair(scope,scope->removal)) return;
    scope->stage = SOR_NEW_ROW;
    if (!ac_teammate_resolve(kind,frame,&checked_actor,&checked_selector,&checked_row) ||
        checked_actor != actor || checked_selector != selector || checked_row != row ||
        !sor_read_row(row,actor,selector,&scope->temporary,&scope->lane) ||
        scope->temporary != scope->removal || scope->lane != 0 ||
        ac_team_snapshot(actor,selector).phase != AC_SLOT_EMPTY ||
        !jsc_close(&scope->identity) || scope->nested) return;
    frame->gpr[XR_RDI] = scope->removal;
    frame->gpr[XR_RDX] = row;
    *member = scope->removal;
    *result = scope->result = XR_EXTRA;
    scope->stage = SOR_ACCEPT;
}

static void sor_end(SorScope* scope, unsigned abnormal)
{
    sor_current = scope->previous;
    if (abnormal || !scope->target) return;
    if (InterlockedCompareExchange(&sor_written,0,0) >= SOR_REPORTS) return;
    const LONG index = InterlockedIncrement(&sor_written) - 1;
    if (index >= SOR_REPORTS) return;
    SorReceipt* receipt = &sor_receipts[index];
    uint32_t support = 0;
    receipt->actor = scope->actor;
    receipt->row = scope->row;
    receipt->epoch = scope->identity.epoch;
    receipt->old_selector = scope->old_selector;
    receipt->removal = scope->removal;
    receipt->raw_index = scope->raw_index;
    receipt->temporary = scope->temporary;
    receipt->lane = scope->lane;
    receipt->result = scope->result;
    receipt->stage = scope->nested && scope->stage != SOR_ACCEPT ? SOR_NESTED : scope->stage;
    receipt->member_net = scope->member.net;
    receipt->generation = scope->member.life.generation;
    receipt->hand_read = !scope->nested && scope->member.life.entity && sor_same_entry(scope) &&
        jsc_close(&scope->identity) && h1_stock(scope->actor,&support,&receipt->hand) &&
        sor_remote_pair(scope,scope->member.life.entity);
    if (receipt->hand_read) {
        sor_listener.proof = *scope;
        sor_listener.receipt = receipt;
        sor_listener.time = GetTickCount64();
    }
    InterlockedExchange(&receipt->ready,1);
}

static void sor_flush(void)
{
    for (unsigned i = 0; i < SOR_REPORTS; ++i) {
        SorReceipt* r = &sor_receipts[i];
        if (InterlockedCompareExchange(&r->ready,2,1) != 1) continue;
        cand_log("SAMPLES-OBSERVER-REAPPLY n=%u actor=%x row=%llx epoch=%llu old=%u removal=%x raw_index=%x temporary=%x lane=%x member_net=%u generation=%u route=%u stage=%u hand_return=%u/%x hand_requested=%u/%x",
            i+1,r->actor,(unsigned long long)r->row,(unsigned long long)r->epoch,
            r->old_selector,r->removal,r->raw_index,r->temporary,r->lane,
            r->member_net,r->generation,r->result,r->stage,r->hand_read,r->hand,
            r->requested_read,r->requested_hand);
    }
}
