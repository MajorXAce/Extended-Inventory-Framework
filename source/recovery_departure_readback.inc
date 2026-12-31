typedef struct RecoveryDepartureRead {
    uint64_t ms,caller;
    uint32_t kind,request,valid,selected,held,mode,phase,pending,guard;
    unsigned departure,empty;
} RecoveryDepartureRead;
typedef struct RecoveryDepartureWindow {
    uint64_t start,epoch,incarnation;
    uintptr_t record;
    uint32_t owner,selector,entity;
    unsigned count,drained,omitted,reported;
    RecoveryDepartureRead events[RDR_EVENTS];
} RecoveryDepartureWindow;
static RecoveryDepartureWindow recovery_windows[RDR_WINDOWS];
static unsigned recovery_window_count;
static __declspec(thread) unsigned recovery_reading;

static void recovery_departure_read(unsigned kind,uintptr_t record,uint32_t owner,uint32_t request,uint64_t caller,uintptr_t manager)
{
    if(!recovery_window_count||recovery_reading)return;
    RecoveryDepartureWindow* window=&recovery_windows[recovery_window_count-1];
    const uint64_t now=CAND_NOW();
    if(now-window->start>=RDR_WINDOW_MS||!pair_owner()||
       window->epoch!=pair_selection.epoch||
       (record&&record!=window->record)||(owner&&owner!=window->owner)||
       (manager&&manager!=eif_pair_actor.raw.inventory_manager))return;
    const InventoryMembershipRegistry* registry=cand_registry();
    if(!registry||window->incarnation!=registry->incarnation)return;
    if(window->count==RDR_EVENTS){++window->omitted;return;}
    RecoveryDepartureRead result={0};
    result.ms=now;
    result.caller=caller;
    result.kind=kind;
    result.request=request;
    result.guard=(uint32_t)InterlockedCompareExchange(&cand.bridge_failed,0,0);
    recovery_reading=1;
    __try {
        uint32_t words[8];
        uintptr_t held_manager=0;
        Reader reader={0};
        reader.api=cand_api;
        reader.slot=-1;
        if(pair_identity()&&window->record==pair_selection.record&&registry->owner.binding.owner==window->owner){
            for(unsigned i=0;i<eif_pair_actor.count;++i){
                const PickupMemberContext* pickup=pair_selection.members[i].pickup;
                if(pickup&&pickup->selector==window->selector){
                    result.departure=psh_departures[i].used;
                    result.empty=pickup->runtime.extra.phase==EXTRA_EMPTY;
                    break;
                }
            }
            if(cand_read_selector(NULL,registry->owner.binding.row,&result.selected))result.valid|=1u;
            if(get_ptr(&reader,cand_session.runtime.platform.game+0x3326420,&held_manager)&&
               eif_tmprd_held_member(extra_platform_read,&reader,held_manager,window->owner,&result.held))result.valid|=2u;
            if(!cand_api->read(window->record,words,sizeof words)&&words[0]==window->owner){
                result.mode=words[1];result.phase=words[4];result.pending=words[5];result.valid|=4u;
            }
            if(!pair_identity()||registry!=cand_registry())result.valid=0;
        }
    }__except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?
        EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){result.valid=0;}
    recovery_reading=0;
    window->events[window->count++]=result;
}

static void recovery_departure_arm(uint32_t owner,uint32_t selector,uint32_t entity,uintptr_t record)
{
    if(recovery_window_count==RDR_WINDOWS||!pair_identity()||record!=pair_selection.record||
       cand_registry()->owner.binding.owner!=owner)return;
    RecoveryDepartureWindow* window=&recovery_windows[recovery_window_count++];
    window->start=CAND_NOW();
    window->epoch=pair_selection.epoch;
    window->incarnation=cand_registry()->incarnation;
    window->record=record;
    window->owner=owner;
    window->selector=selector;
    window->entity=entity;
    recovery_departure_read(RDR_ARM,record,owner,selector,0,0);
}

static void recovery_departure_drain(void)
{
    if(GetCurrentThreadId()!=cand_session.thread||recovery_reading)return;
    for(unsigned i=0;i<recovery_window_count;++i){
        RecoveryDepartureWindow* window=&recovery_windows[i];
        while(window->drained<window->count){
            const RecoveryDepartureRead* e=&window->events[window->drained++];
            cand_log("RECOVERY-READ window=%u seq=%u ms=%llu kind=%u owner=%x outgoing=%x slot=%u caller=%llx request=%u valid=%u selected=%u held=%x mode=%u phase=%u pending=%u departure=%u empty=%u guard=%u",
                i+1,window->drained,(unsigned long long)e->ms,e->kind,window->owner,window->entity,window->selector,
                (unsigned long long)e->caller,e->request,e->valid,e->selected,e->held,e->mode,e->phase,e->pending,e->departure,e->empty,e->guard);
        }
        if(!window->reported&&(i+1<recovery_window_count||CAND_NOW()-window->start>=RDR_WINDOW_MS)){
            window->reported=1;
            cand_log("RECOVERY-READ end window=%u samples=%u omitted=%u",i+1,window->count,window->omitted);
        }
    }
}
