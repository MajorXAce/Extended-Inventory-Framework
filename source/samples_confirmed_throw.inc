#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
static void pair_gauge_install(HfMod*);
#endif
#include <intrin.h>
#ifdef EIF_LINKED_MOTION_007
#include "linked_motion_private.h"
#else
static void (*pair_throw_retire_original)(uintptr_t,uint32_t,uint8_t);
#endif
static struct {
    BlinkScope scope;
    unsigned active,returned,departed;
} pair_throw_close;

#ifndef EIF_LINKED_MOTION_007
typedef struct {
    DWORD stamp;
    uintptr_t return_rva;
    unsigned char caller[30];
} PairThrowCallerPin;

static const PairThrowCallerPin pair_throw_caller_pins[]={
    /* Standalone Motion 045.4, then joined Motion 007. */
    {0x38fdeaebu, 0x1e6cu,
     {0x8b, 0x13, 0x48, 0x8b, 0x4b, 0x20, 0x85, 0xff, 0x74, 0x14, 0x48, 0x8b, 0x05, 0x97, 0x9c,
      0x02, 0x00, 0x41, 0xb0, 0x01, 0x48, 0x05, 0x40, 0xb7, 0x9a, 0x00, 0xff, 0xd0, 0xeb, 0x15}},
    {0x665e5fd7u, 0x1e5cu,
     {0x8b, 0x13, 0x48, 0x8b, 0x4b, 0x20, 0x85, 0xff, 0x74, 0x14, 0x48, 0x8b, 0x05, 0xa7, 0x9c,
      0x02, 0x00, 0x41, 0xb0, 0x01, 0x48, 0x05, 0x40, 0xb7, 0x9a, 0x00, 0xff, 0xd0, 0xeb, 0x15}},
};
static const char pair_throw_retire_pin[]=
    "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 41 56 41 57 48 83 ec 30 3b 15 c2 84 ad 02 45 8b";

/* A zero caller asks for readiness at the pinned return site. The detour supplies
 * its actual return address and must prove that same site in the loaded image. */
static int pair_throw_caller(uintptr_t caller)
{
    size_t size=0;
    if(!cand_api->module_base)return 0;
    uintptr_t base=cand_api->module_base("hand_origin_prototype.dll",&size);
    MEMORY_BASIC_INFORMATION info;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    if(!base||size!=0x39000u||base>UINTPTR_MAX-size||
       !pair_tmp_read(NULL,base,&dos,(unsigned)sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||
       dos.e_lfanew<(LONG)sizeof dos||(size_t)dos.e_lfanew>size-sizeof nt||
       !pair_tmp_read(NULL,base+(size_t)dos.e_lfanew,&nt,(unsigned)sizeof nt)||
       nt.Signature!=IMAGE_NT_SIGNATURE||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
       nt.OptionalHeader.SizeOfImage!=size)return 0;
    for(unsigned i=0;i<sizeof pair_throw_caller_pins/sizeof pair_throw_caller_pins[0];++i){
        const PairThrowCallerPin* pin=&pair_throw_caller_pins[i];
        if(nt.FileHeader.TimeDateStamp!=pin->stamp)continue;
        const uintptr_t site=base+pin->return_rva;
        unsigned char bytes[sizeof pin->caller];
        if((caller&&caller!=site)||!VirtualQuery((const void*)site,&info,sizeof info)||
           info.AllocationBase!=(void*)base||info.Type!=MEM_IMAGE||info.State!=MEM_COMMIT||
           (info.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
           !((info.Protect&0xffu)==PAGE_EXECUTE||(info.Protect&0xffu)==PAGE_EXECUTE_READ||
             (info.Protect&0xffu)==PAGE_EXECUTE_READWRITE||(info.Protect&0xffu)==PAGE_EXECUTE_WRITECOPY)||
           !pair_tmp_read(NULL,site-28u,bytes,(unsigned)sizeof bytes))return 0;
        return !memcmp(bytes,pin->caller,sizeof bytes);
    }
    return 0;
}

static int pair_hip_throw_ready(void)
{
    return pair_throw_retire_original&&pair_throw_caller(0);
}

#else
static int pair_hip_throw_ready(void);
#endif

/* Both orders close on the owner lane. The normal stow path has no throw
 * bracket. A generic nonordinary return cannot open one. */
static void pair_hip_close_departure(const BlinkReader* reader,const BlinkScope* scope)
{
    if(!pair_hip_ticket.open)return;
    if(pair_throw_close.active&&blink_same_scope(pair_throw_close.scope,*scope)){
        pair_throw_close.departed=1;
        if(!pair_throw_close.returned)return;
        pair_throw_close.active=0;
        pair_samples_hip(reader,scope,BL_WITHDRAW,1);
        return;
    }
    pair_samples_hip(reader,scope,BL_WITHDRAW,0);
}

static void pair_hip_retire_returned(EifTmpAdapter* adapter,const BlinkScope* scope)
{
    if(!pair_throw_close.active||!blink_same_scope(pair_throw_close.scope,*scope))return;
    pair_throw_close.returned=1;
    if(pair_throw_close.departed){
        PairBlinkProof proof={adapter,eif_tmprd_departure_witnessed(adapter->departure)};
        const BlinkReader reader={&proof,pair_blink_scope,pair_blink_manager,pair_blink_read,pair_blink_build()};
        pair_hip_close_departure(&reader,scope);
    }
}

#ifndef EIF_LINKED_MOTION_007
static void pair_hip_retire_detour(uintptr_t manager,uint32_t player,uint8_t publish)
{
    EifTmpAdapter* adapter=NULL;
    BlinkScope scope={0};
    int tracked=0,normal=0;
    if(pair_owner()&&publish==1&&pair_hip_ticket.open&&!pair_throw_close.active&&
       pair_tmp_adapter&&pair_throw_caller((uintptr_t)_ReturnAddress())){
        adapter=pair_tmp_adapter;
        scope=pair_hip_ticket.hidden.scope;
        PairBlinkProof proof={adapter,0};
        if(player==scope.actor&&blink_same_scope(scope,pair_blink_edges.equip)&&
           pair_blink_scope(&proof,&scope,BL_EQUIP)){
            pair_throw_close.scope=scope;
            pair_throw_close.active=1;
            pair_throw_close.returned=pair_throw_close.departed=0;
            tracked=1;
        }
    }
    __try {
        pair_throw_retire_original(manager,player,publish);
        normal=1;
    } __finally {
        if(tracked&&!normal)pair_throw_close.active=0;
    }
    if(tracked)pair_hip_retire_returned(adapter,&scope);
}

#else
#include "linked_motion_core.inc"
static int pair_hip_throw_ready(void)
{
    return InterlockedCompareExchange(&linked_motion_retire_route,0,0) && eif_linked_motion_ready();
}
static const char pair_throw_retire_pin[]=
    "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 41 56 41 57 48 83 ec 30 3b 15 c2 84 ad 02 45 8b";

#endif

void eif_hip_throw_loaded(HfMod* mod,HfEvent event,void* user)
{
    (void)user;
    if(event!=HF_EVENT_GAME_LOADED)return;
#ifdef EIF_SAMPLES_HIP_GAUGE_TRIAL
    pair_gauge_install(mod);
#endif
    size_t bytes=0;
    uintptr_t game=cand_api->module_base?cand_api->module_base("game.dll",&bytes):0;
#ifdef EIF_LINKED_MOTION_007
    if(!eif_utility_has_samples() || InterlockedExchange(&linked_motion_entered,1) ||
       !game || bytes<=0x9ab760u || !cand_api->code_matches ||
       !cand_api->code_matches(game+0x9ab740u,pair_throw_retire_pin) ||
       eif_slots_api->on(mod,HF_EVENT_ENTITIES_READY,eif_linked_motion_entities_ready,&eif_utility_registration))
        return;
    InterlockedExchange(&linked_motion_retire_route,1);
    if(eif_linked_motion_start(eif_slots_api,mod))
        InterlockedExchange(&linked_motion_retire_route,0);
#else
    if(!game||bytes<=0x9ab760u||!cand_api->build_id||!cand_api->build_id()||
       strcmp(cand_api->build_id(),"25480438")||!cand_api->hook||!cand_api->code_matches||
       !cand_api->code_matches(game+0x9ab740u,pair_throw_retire_pin)||
       cand_api->hook(mod,game+0x9ab740u,(void*)pair_hip_retire_detour,(void**)&pair_throw_retire_original))
        cand_api->log(mod,"TMP-HIP-THROW hook-refused");
#endif
}
