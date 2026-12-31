/* Uses the getter's decoded layout and member qualification. This reader never
 * clears an epoch or fills the table. A stale table is unavailable to the caller. */
enum StgReadResult { STG_UNOBSERVED, STG_EMPTY, STG_ITEM };
static __declspec(thread) unsigned stg_readback_busy;

static int stg_readback_root(Reader* reader,uintptr_t* manager,uintptr_t* rows)
{
    return stg_game && stg_stride && !cand.stopped &&
           get_ptr(reader,stg_game+STG_MANAGER,manager) &&
           get_ptr(reader,*manager+stg_rows_at,rows);
}

static int stg_readback_owner(Reader* reader,uintptr_t manager,uintptr_t rows,
                              uintptr_t row,uint32_t owner)
{
    uint32_t index=0;
    return valid_id(owner) && row>=rows && !((row-rows)%stg_stride) &&
           (row-rows)/stg_stride<4096 && lookup(reader,manager+0x28,owner,&index) &&
           index==(row-rows)/stg_stride;
}

/* Same owner/row has already been proven by the native operand and hash lookup.
 * Copy before performing SDK reads, then confirm the published entry and roots. */
static enum StgReadResult stg_readback_item(Reader* reader,uintptr_t manager,uintptr_t rows,
                                            uintptr_t row,uint32_t owner,uint32_t slot,uint32_t* item)
{
    const uint64_t epoch=cand_session.epoch_cell;
    const CtEntry* entry=ct_find(&ct_table,owner,slot);
    CtEntry before;
    uintptr_t closing_manager=0,closing_rows=0;
    if (!epoch || ct_table.session!=epoch) return STG_UNOBSERVED;
    if (!entry) return STG_EMPTY;
    before=*entry;
    if (before.registry!=cand_registry()->owner.instance.registry) return STG_UNOBSERVED;
    const uint32_t candidate=stg_item(reader,&before,row);
    if (!candidate ||
        !stg_readback_root(reader,&closing_manager,&closing_rows) ||
        closing_manager!=manager || closing_rows!=rows ||
        !stg_readback_owner(reader,manager,rows,row,owner) ||
        cand_session.epoch_cell!=epoch || ct_table.session!=epoch ||
        memcmp(entry,&before,sizeof before)) return STG_UNOBSERVED;
    *item=candidate;
    return STG_ITEM;
}

#ifdef EIF_SLOT_TABLE_AIM_END
static struct {
    unsigned calls,hit,empty,unobserved;
    volatile LONG off_thread;
    uint64_t reported;
} stg_aim;
static struct StgAimSlot {
    unsigned hit,empty,unobserved,reported;
    uint32_t owner,item;
} stg_aim_slots[IMR_CAPACITY];

static enum StgReadResult stg_aim_read(const AemReplayCapture* capture,uint32_t* owner,uint32_t* item)
{
    Reader reader={0};
    const uintptr_t row=(uintptr_t)capture->gpr[1];             /* RDX */
    const uintptr_t descriptor=(uintptr_t)capture->gpr[11];    /* R13 */
    uintptr_t manager=0,rows=0;
    uint32_t selected=0;
    if (!pair_identity()) return STG_UNOBSERVED;
    reader.api=cand_api;
    reader.slot=-1;
    if (!stg_readback_root(&reader,&manager,&rows) || manager!=capture->gpr[9] || /* R11 */
        !binding_address(descriptor,12) || !get(&reader,descriptor+8,owner,4) ||
        *owner!=cand_registry()->owner.binding.owner || row!=cand_registry()->owner.binding.row ||
        !stg_readback_owner(&reader,manager,rows,row,*owner) ||
        !get(&reader,row+28,&selected,4) || selected!=capture->selector) return STG_UNOBSERVED;
    const enum StgReadResult observed=stg_readback_item(&reader,manager,rows,row,*owner,selected,item);
    if (observed==STG_UNOBSERVED || !pair_identity() ||
        !get(&reader,row+28,&selected,4) || selected!=capture->selector) return STG_UNOBSERVED;
    return observed;
}

static uint32_t stg_aim_end(const AemReplayCapture* capture)
{
    uint32_t owner=0,item=0;
    enum StgReadResult observed=STG_UNOBSERVED;
    if (!capture || !ael.startup_ok || capture->caller!=ael.runtime.caller ||
        capture->selector<IMR_FIRST_EXTRA_SELECTOR ||
        capture->selector>EIF_LAST_EXTRA_SELECTOR ||
        capture->selector!=capture->loaded_selector) return 0;
    if (!cand_session.thread || GetCurrentThreadId()!=cand_session.thread) {
        InterlockedIncrement(&stg_aim.off_thread);
        return 0;
    }
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
    /* The temporary lookup, when present, already ran before this ordinary route. */
    if (pair_tmp_private_selector((uint32_t)capture->selector)) return 0;
#endif
    ++stg_aim.calls;
    if (!stg_readback_busy) {
        stg_readback_busy=1;
        __try { observed=stg_aim_read(capture,&owner,&item); }
        __except(EXCEPTION_EXECUTE_HANDLER) { observed=STG_UNOBSERVED; }
        stg_readback_busy=0;
    }
    struct StgAimSlot* slot=&stg_aim_slots[capture->selector-IMR_FIRST_EXTRA_SELECTOR];
    if (observed==STG_ITEM) {
        ++stg_aim.hit;
        ++slot->hit;
        slot->owner=owner;
        slot->item=item;
        return item;
    }
    if (observed==STG_EMPTY) {
        ++stg_aim.empty;
        ++slot->empty;
    } else {
        ++stg_aim.unobserved;
        ++slot->unobserved;
    }
    return 0;
}
#endif

#ifdef EIF_SLOT_TABLE_AIM_SHADOW
enum { STG_AIM_POINT,STG_AIM_REQUEST,STG_AIM_SITES,STG_AIM_TRIALS=64 };
static struct StgAimShadowSite {
    unsigned seen,native,samples,unobserved;
    volatile LONG off_thread;
    uint64_t reported;
    struct StgAimShadowSlot {
        unsigned probes,match,different,empty,unobserved,skipped,reported;
        uint32_t owner,old_item,table_item,match_item;
    } slot[IMR_CAPACITY];
} stg_aim_shadow[STG_AIM_SITES];

static void stg_compare_aim(unsigned site,uintptr_t manager,uintptr_t row,
                            uint32_t owner,uint32_t selector,uint64_t legacy,unsigned native)
{
    struct StgAimShadowSite* stats=&stg_aim_shadow[site];
    if(!cand_session.thread||GetCurrentThreadId()!=cand_session.thread){
        InterlockedIncrement(&stats->off_thread);
        return;
    }
    ++stats->seen;
    if(native||(row&&selector<IMR_FIRST_EXTRA_SELECTOR)){++stats->native;return;}
#if defined(EIF_TMP_PREPICKUP) && !UPR_HUD_DRAW
    if(pair_tmp_private_selector(selector)){++stats->samples;return;}
#endif
    if(selector<IMR_FIRST_EXTRA_SELECTOR||selector>EIF_LAST_EXTRA_SELECTOR||
       !row||!pair_identity()||stg_readback_busy){++stats->unobserved;return;}
    struct StgAimShadowSlot* slot=&stats->slot[selector-IMR_FIRST_EXTRA_SELECTOR];
    if(slot->probes>=STG_AIM_TRIALS){++slot->skipped;return;}
    ++slot->probes;
    enum StgReadResult observed=STG_UNOBSERVED;
    uint32_t item=0,selected=0;
    stg_readback_busy=1;
    __try {
        Reader reader={0};
        uintptr_t actual_manager=0,rows=0;
        const SnapshotBinding* binding=&cand_registry()->owner.binding;
        reader.api=cand_api;reader.slot=-1;
        if(owner==binding->owner&&row==binding->row&&
           stg_readback_root(&reader,&actual_manager,&rows)&&manager==actual_manager&&
           stg_readback_owner(&reader,manager,rows,row,owner)&&
           cand_read_selector(NULL,row,&selected)&&selected==selector){
            observed=stg_readback_item(&reader,manager,rows,row,owner,selector,&item);
            if(!pair_identity()||!cand_read_selector(NULL,row,&selected)||selected!=selector)
                observed=STG_UNOBSERVED;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){observed=STG_UNOBSERVED;}
    stg_readback_busy=0;
    if(observed==STG_UNOBSERVED){++slot->unobserved;return;}
    if(observed==STG_EMPTY&&!legacy){++slot->empty;return;}
    if(observed==STG_ITEM&&(uint32_t)legacy==item){++slot->match;slot->match_item=item;return;}
    ++slot->different;
    slot->owner=owner;slot->old_item=(uint32_t)legacy;slot->table_item=item;
}

static void stg_aim_point_shadow(const NativeSelectedFrame* frame,uint64_t legacy)
{
    if(!frame||frame->saved.return_address!=stg_game+0x82a8b7||
       frame->saved.rdx>(UINT64_MAX-frame->saved.r8)/8){
        stg_compare_aim(STG_AIM_POINT,0,0,0,0,legacy,0);
        return;
    }
    stg_compare_aim(STG_AIM_POINT,frame->saved.r14,frame->saved.r8+frame->saved.rdx*8,
                    (uint32_t)frame->saved.rcx,(uint32_t)frame->saved.rax,legacy,frame->saved.r15!=0);
}

void stg_aim_request_shadow(const ActiveMemberInput* input,uint32_t native_member,uint64_t legacy)
{
    if(input&&input->row)
        stg_compare_aim(STG_AIM_REQUEST,input->manager,input->row,input->request_actor,input->selector,legacy,0);
    else stg_compare_aim(STG_AIM_REQUEST,0,0,0,0,legacy,native_member!=0);
}
#endif

/* All output runs on the owner tick. A missing site is reported by a zero count,
 * even if there are no individual differences to print. */
static void stg_readback_report(void)
{
    static uint64_t last_at;
    static int announced;
    const uint64_t now=CAND_NOW();
    if (announced && now-last_at<5000u) return;
    last_at=now;
#ifdef EIF_SLOT_TABLE_AIM_END
    const LONG aim_off_thread=InterlockedCompareExchange(&stg_aim.off_thread,0,0);
    const uint64_t aim_total=(uint64_t)stg_aim.calls+(uint32_t)aim_off_thread;
    if (!announced || aim_total!=stg_aim.reported) {
        stg_aim.reported=aim_total;
        cand_log("SLOT-AIM site=12b2930 table=1 calls=%u hit=%u empty=%u unobserved=%u off_thread=%ld",
                 stg_aim.calls,stg_aim.hit,stg_aim.empty,stg_aim.unobserved,aim_off_thread);
    }
    for (unsigned i=0;i<IMR_CAPACITY;++i) {
        struct StgAimSlot* slot=&stg_aim_slots[i];
        const unsigned count=slot->hit+slot->empty+slot->unobserved;
        if (count==slot->reported) continue;
        slot->reported=count;
        cand_log("SLOT-AIM selector=%u hit=%u empty=%u unobserved=%u last_hit_owner=%x last_hit_item=%x",
                 i+IMR_FIRST_EXTRA_SELECTOR,slot->hit,slot->empty,slot->unobserved,slot->owner,slot->item);
    }
#endif
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
    for(unsigned site=0;site<STG_AIM_SITES;++site){
        struct StgAimShadowSite* stats=&stg_aim_shadow[site];
        const unsigned callsite=site==STG_AIM_POINT?0x82a8b2:0x128649c;
        const LONG off=InterlockedCompareExchange(&stats->off_thread,0,0);
        const uint64_t total=(uint64_t)stats->seen+(uint32_t)off;
        if(!announced||total!=stats->reported){
            stats->reported=total;
            cand_log("SLOT-AIM-SHADOW site=%x seen=%u native=%u samples=%u unobserved=%u off_thread=%ld",
                     callsite,stats->seen,stats->native,stats->samples,stats->unobserved,off);
        }
        for(unsigned i=0;i<IMR_CAPACITY;++i){
            struct StgAimShadowSlot* slot=&stats->slot[i];
            const unsigned count=slot->probes+slot->skipped;
            if(count==slot->reported)continue;
            slot->reported=count;
            cand_log("SLOT-AIM-SHADOW slot site=%x selector=%u match=%u different=%u empty=%u unobserved=%u skipped=%u match_item=%x last_diff_owner=%x old_item=%x table_item=%x",
                     callsite,IMR_FIRST_EXTRA_SELECTOR+i,slot->match,slot->different,slot->empty,
                     slot->unobserved,slot->skipped,slot->match_item,slot->owner,slot->old_item,slot->table_item);
        }
    }
#endif
    announced=1;
}
