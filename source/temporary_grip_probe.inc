#ifdef EIF_TEST_TMP_GRIP_OBSERVE
/* Passive comparison at the native grip classifier. Its consumed result is never changed. */
#include <intrin.h>

typedef uint32_t (*TmpGripProbeFn)(void*,uint32_t,uint32_t);
static TmpGripProbeFn tmp_grip_original;
/* Up to two distinct samples per phase: stock, published draw, settled hold, pre-publication draw. */
static unsigned tmp_grip_seen[4];
static uint32_t tmp_grip_input[4],tmp_grip_value[4];
static uintptr_t tmp_grip_game;
static uintptr_t tmp_grip_caller[4];

typedef struct TmpGripDirectory {
    uint64_t rows;
    uint32_t capacity, empty_key, multiplier;
} TmpGripDirectory;

static unsigned tmp_grip_lookup(uint64_t directory, uint32_t member)
{
    TmpGripDirectory layout, after;
    uint32_t row[2];
    unsigned result=3u;
    if(directory>UINT64_MAX-0x2cu||
       !pair_tmp_read(NULL,directory+0x18u,&layout,20u))return 0u;
    if(!layout.capacity)return 1u;
    if(!layout.rows||(layout.capacity&(layout.capacity-1u)))return 0u;
    for(uint32_t probe=0;probe<layout.capacity&&probe<32u;++probe){
        uint32_t slot=(probe+layout.multiplier*member)&(layout.capacity-1u);
        uint64_t offset=(uint64_t)slot*8u;
        if(layout.rows>UINT64_MAX-offset-7u||
           !pair_tmp_read(NULL,layout.rows+offset,row,sizeof row))return 0u;
        if(row[0]==member){result=row[1]==UINT32_MAX?4u:2u;break;}
        if(row[0]==layout.empty_key){result=1u;break;}
        if(probe+1u==layout.capacity)result=1u;
    }
    if(!pair_tmp_read(NULL,directory+0x18u,&after,20u)||memcmp(&layout,&after,20u))return 0u;
    return result;
}

static uint32_t tmp_grip_probe(void* context,uint32_t input,uint32_t owner)
{
    const uintptr_t site=(uintptr_t)_ReturnAddress();
    const uintptr_t caller=tmp_grip_game&&site>=tmp_grip_game?site-tmp_grip_game:0;
    uint64_t directory=0;
    unsigned lookup=0;
    const uint32_t grip=tmp_grip_original(context,input,owner);
    const InventoryMembershipRegistry* registry;
    EifTmpAdapter* adapter;
    uint32_t selector=0,member=0,observed_selector,observed_member,admitted_key=0;
    unsigned phase;
    if(eif_pair_actor.thread!=GetCurrentThreadId()||cand.stopped||
       !pair_session_current()||!pair_identity())return grip;
    registry=cand_registry();
    if(!registry||owner!=(uint32_t)registry->owner.binding.owner||
       !pair_tmp_read(NULL,registry->owner.binding.row+28u,&selector,4)||
       !pair_tmp_read(NULL,registry->owner.binding.row+16u,&member,4))return grip;
    observed_selector=selector;
    observed_member=member;
    adapter=pair_tmp_adapter;
    if(adapter&&adapter->begun&&adapter->state_taken&&!adapter->bad&&
       adapter->hook.spawn_armed&&adapter->hook.current_record&&adapter->hook.bound_valid)
        admitted_key=eif_tmpad_event_member(adapter,adapter->cfg.sample_selector,member);
    if(admitted_key){
        selector=adapter->cfg.sample_selector;
        member=admitted_key;
        phase=(selector==observed_selector&&member==observed_member)?1u:3u;
    }else if(!member||member==UINT32_MAX)return grip;
    else if(selector==4u)phase=0;
    else if(adapter&&adapter->cfg.valid&&selector==adapter->cfg.sample_selector&&
            adapter->hold_open&&adapter->tok.active&&adapter->tok.phase==EIF_SMP_PHASE_HELD&&
            eif_tmpad_joined(adapter))phase=2;
    else return grip;
    if(!pair_identity()||tmp_grip_seen[phase]>=2u||
       (tmp_grip_seen[phase]&&tmp_grip_input[phase]==input&&tmp_grip_value[phase]==grip&&tmp_grip_caller[phase]==caller))return grip;
    ++tmp_grip_seen[phase];
    tmp_grip_input[phase]=input;
    tmp_grip_value[phase]=grip;
    tmp_grip_caller[phase]=caller;
    if(tmp_grip_game&&pair_tmp_read(NULL,tmp_grip_game+0x3326730u,&directory,8u)&&directory)
        lookup=tmp_grip_lookup(directory,member);
    cand_log("TMP-GRIP selector=%u owner=%u item=%u classifier_input=%u weapon_selected=%u phase=%u sample=%u observed_selector=%u observed_member=%u caller=%llx directory_status=%u",
             selector,owner,member,input,grip,phase,tmp_grip_seen[phase],observed_selector,observed_member,(unsigned long long)caller,lookup);
    return grip;
}
static void tmp_grip_probe_install(uintptr_t game,size_t game_size)
{
    static const uint8_t pin[]={0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48, 0x89, 0x4c, 0x24, 0x08, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x2d, 0x10, 0xb8, 0xb8, 0x02};
    static const uint8_t directory_pin[]={0x40,0x53,0x41,0x56,0x48,0x83,0xec,0x48,0x3b,0x15,0x92,0x87,0xce,0x02,0x41,0x8b,0xd8,0x4c,0x8b,0x35,0x98,0xb2,0xb8,0x02,0x0f,0x84,0xcb,0x03,0x00,0x00,0x45,0x8b,0x4e,0x20,0x45,0x33,0xc0,0x45,0x8b,0x5e,0x28,0x44,0x0f,0xaf,0xda,0x48,0x89,0x6c,0x24,0x60,0x41,0x8d,0x69,0xff,0x45,0x85,0xc9,0x0f,0x84,0xa5,0x03,0x00,0x00,0x48,0x89,0x74,0x24,0x70,0x41,0x8b,0x76,0x24,0x48,0x89,0x7c,0x24,0x40,0x49,0x8b,0x7e,0x18,0x0f,0x1f,0x40,0x00,0x66,0x66,0x66,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00,0x8b,0xc5,0x43,0x8d,0x0c,0x18,0x48,0x23,0xc8,0x8b,0x04,0xcf,0x4c,0x8d,0x14,0xcf,0x3b,0xc6,0x74,0x11,0x3b,0xc2,0x74,0x15,0x41,0xff,0xc0,0x45,0x3b,0xc1,0x72,0xe0,0xe9,0x55,0x03,0x00,0x00,0x3b,0xc2,0x0f,0x85,0x4d,0x03,0x00,0x00,0x41,0x8b,0x7a,0x04,0x83,0xff,0xff,0x0f,0x84,0x40,0x03,0x00,0x00};
    const uintptr_t rva=0x79AF00u;
    uint8_t actual[sizeof pin];
    if(game_size<=rva+sizeof pin||!cand_api->read_code||!cand_api->hook||
       cand_api->read_code(game+rva,actual,sizeof actual)||memcmp(actual,pin,sizeof pin)){
        cand_log("TMP-GRIP startup=pin_refused");return;
    }
    if(cand_api->hook(cand_mod,game+rva,(void*)tmp_grip_probe,(void**)&tmp_grip_original)||!tmp_grip_original){
        cand_log("TMP-GRIP startup=hook_refused");return;
    }
    {
        uint8_t actual_directory[sizeof directory_pin];
        if(game_size>0x3326730u+8u&&
           !cand_api->read_code(game+0x79b480u,actual_directory,sizeof actual_directory)&&
           !memcmp(actual_directory,directory_pin,sizeof directory_pin))tmp_grip_game=game;
    }
    cand_log("TMP-GRIP startup=ready route_pin=%u",tmp_grip_game!=0);
}
#endif
