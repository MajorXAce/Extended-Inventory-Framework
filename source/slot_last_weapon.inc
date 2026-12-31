/* Native history eligibility and grenade-exhaustion vacancy, build 25480438. */
#if (!defined(EIF_MANUAL_DROP) || !defined(EIF_R765_HOST)) && !defined(USS_INVENTORY_CANDIDATE_TEST)
#error EIF_SLOT_TABLE_LAST_WEAPON needs the installed fixed-site and empty-slot providers
#endif
#ifndef EIF_EMPTY_SLOT_RETURN
#error EIF_SLOT_TABLE_LAST_WEAPON needs the empty-slot provider
#endif
#include "fixed_jmp_hooks.h"

volatile LONG lw_native_ready;
extern void lw_recent(void),lw_weapon(void),lw_return(void);
extern uintptr_t lw_distinct,lw_skip,lw_weapon_store,lw_support,lw_continue,lw_compare;
static Fji lw_sites;
static uintptr_t lw_empty_cell;

static int lw_departure_member(const FjiState* frame)
{
    const uint32_t outgoing=(uint32_t)frame->rcx;
    const HistoryRequestLifetime* l=&hic.lifetime;
    InventorySlotHandle handle;
    ExtraSlotEvidence evidence;
    if(!lw_native_ready||!pair_identity()||!l->active||l->failed||!l->scope.open||l->scope.busy||
       l->record!=frame->rdi||l->thread!=GetCurrentThreadId()||l->session!=ct_table.session||
       l->before.words.mode!=outgoing||l->before.identity.requested!=(uint32_t)frame->rsi||
       outgoing==(uint32_t)frame->rsi||outgoing<IMR_FIRST_EXTRA_SELECTOR||
       outgoing>EIF_LAST_EXTRA_SELECTOR)return 0;
    if(!hps_member(&hic.services,outgoing,&handle,&evidence))return 0;
    const CtEntry* entry=ct_find(&ct_table,l->owner,outgoing);
    return l->scope.open&&pair_identity()&&l->session==ct_table.session&&entry&&
        entry->item==evidence.member.entity&&entry->registry==evidence.member.registry&&
        entry->generation==evidence.member.generation&&entry->serial==handle.serial;
}

unsigned lw_admit_departure(FjiState* frame)
{
    __try {return (unsigned)lw_departure_member(frame);}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}

static int lw_vacancy(FjiState* frame)
{
    const uint32_t selector=(uint32_t)frame->r14,owner=(uint32_t)frame->rax;
    const InventoryMembershipRegistry* registry=cand_registry();
    uintptr_t manager=0,rows=0,closing_manager=0,closing_rows=0;
    uint32_t words[4],empty=0;
    Reader reader={0};reader.api=cand_api;reader.slot=-1;
    if(!lw_native_ready||!registry||!cand_session.thread||GetCurrentThreadId()!=cand_session.thread||
       !pair_identity()||frame->rdi!=pair_selection.record||
       selector<IMR_FIRST_EXTRA_SELECTOR||selector>EIF_LAST_EXTRA_SELECTOR||
       owner!=registry->owner.binding.owner||!err_slot_empty(selector)||ct_table.session!=registry->session)return 0;
    const uintptr_t row=registry->owner.binding.row;
    /* A successfully released item can still have a carried-table record.
     * The request path's vacancy proof already accounts for its departure. */
    if(!stg_readback_root(&reader,&manager,&rows)||manager!=frame->r11||
       !stg_readback_owner(&reader,manager,rows,row,owner)||
       !get(&reader,frame->rdi,words,sizeof words)||words[0]!=owner||words[1]!=selector||words[3]!=selector||
       !get(&reader,lw_empty_cell,&empty,sizeof empty)||
       !stg_readback_root(&reader,&closing_manager,&closing_rows)||closing_manager!=manager||closing_rows!=rows||
       !stg_readback_owner(&reader,manager,rows,row,owner)||!err_slot_empty(selector)||
       registry!=cand_registry()||ct_table.session!=registry->session||
       !get(&reader,frame->rdi,words,sizeof words)||words[0]!=owner||words[1]!=selector||words[3]!=selector)return 0;
    frame->rbx=empty;
    return 1;
}

unsigned lw_read_vacancy(FjiState* frame)
{
    unsigned result=0;
    if(stg_readback_busy)return 0;
    stg_readback_busy=1;
    __try {
        __try {result=(unsigned)lw_vacancy(frame);}
        __except(EXCEPTION_EXECUTE_HANDLER){result=0;}
    }__finally{stg_readback_busy=0;}
    return result;
}

static void* lw_near(uintptr_t at,size_t bytes){return gp_alloc_near(at,bytes);}

static int lw_install(uintptr_t image,size_t size)
{
    static const unsigned char recent[]={0x8d,0x41,0xff,0x83,0xf8,3,0x77,0x12};
    static const unsigned char weapon[]={0x83,0xf8,2,0x77,3};
    static const unsigned char fallback[]={0x41,0x83,0xfe,3,0x0f,0x85,0x61,1,0,0};
    static const unsigned char prior[]={0x8b,0x4f,4};
    static const unsigned char first_store[]={0x3b,0xce,0x74,0x0e,0x8d,0x41,0xff,0x89,0x4f,8};
    static const unsigned char second_store[]={0x89,0x4f,0x0c};
    static const unsigned char grenade_gate[]={0x83,0xfe,4,0x0f,0x85,0x9f,1,0,0};
    static const unsigned char pre_compare[]={0x44,0x8b,0x77,0x0c,0x44,0x89,0x77,4};
    static const unsigned char compare[]={0x3b,0x1d,0xcd,0xfa,0x9e,2,0x0f,0x85,1,1,0,0};
    static const FjiPin context[]={
        {0xa9401a,sizeof prior,prior,0}, {0xa94025,sizeof first_store,first_store,0},
        {0xa94034,sizeof second_store,second_store,0}, {0xa9409f,sizeof grenade_gate,grenade_gate,0},
        {0xa94123,sizeof pre_compare,pre_compare,0},
        {0xa94189,sizeof compare,compare,0},
    };
    const FjiSite sites[]={
        {0xa9401d,sizeof recent,recent,(void*)lw_recent,0xe9},
        {0xa9402f,sizeof weapon,weapon,(void*)lw_weapon,0xe9},
        {0xa9412b,sizeof fallback,fallback,(void*)lw_return,0xe9},
    };
    const FjiPlan plan={sites,sizeof sites/sizeof sites[0],context,sizeof context/sizeof context[0],cand_api->read_code};
    if(size<0x3483c60)return 1;
    lw_distinct=image+0xa94025;lw_skip=image+0xa94037;lw_weapon_store=image+0xa94034;
    lw_support=image+0xa94135;lw_continue=image+0xa94296;lw_compare=image+0xa94189;
    lw_empty_cell=image+0x3483c5c;
    const unsigned status=fji_install(&lw_sites,image,size,&plan,lw_near);
    if(status==FJI_APPLIED)InterlockedExchange(&lw_native_ready,1);
    if(lw_sites.pause.count||lw_sites.pause.release_failure||status==FJI_UNCERTAIN)return 0;
    cand_log("SLOT-HISTORY sites=%u status=%u why=%u",lw_sites.written,status,lw_sites.why);
    return 1;
}
