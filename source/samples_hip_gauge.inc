#include "samples_fill_count.h"
#include "samples_hip_gauge.h"

static SamplesGaugeTrial pair_gauge_trial={&pair_hip_ticket};
static SamplesHeldGauge pair_held_gauge;
static const char gauge_setter_pin[]=
    "48 89 5c 24 10 56 48 83 ec 40 48 8b 41 08 8b da 0f 29 74 24 30 0f 28 f2 48 8b f1 48 85 c0 0f 84";


static SamplesGaugeSetter pair_gauge_original;
static SamplesGaugeHook pair_gauge_hook;
static unsigned pair_gauge_install_checked;
static uintptr_t pair_gauge_hook_target;
static uintptr_t pair_gauge_stock_return;
static volatile LONG pair_gauge_owner_thread;
static unsigned pair_gauge_logged;
static const char gauge_stock_pin[]=
    "48 8b 0d 67 12 95 02 0f 28 d6 ba 98 6a 32 1c 48 8b f8 4c 8b 41 28 48 8b c8 41 ff 10";

static int pair_gauge_executable(uintptr_t target,uintptr_t image)
{
    MEMORY_BASIC_INFORMATION page;
    if(!target||!VirtualQuery((const void*)target,&page,sizeof page)||page.State!=MEM_COMMIT||
       (image&&(page.AllocationBase!=(void*)image||page.Type!=MEM_IMAGE))||
       (page.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return 0;
    DWORD access=page.Protect&0xffu;
    return access==PAGE_EXECUTE||access==PAGE_EXECUTE_READ||
           access==PAGE_EXECUTE_READWRITE||access==PAGE_EXECUTE_WRITECOPY;
}

static int pair_gauge_live_target(int slot,SamplesGaugeTargets* held_targets)
{
    const SamplesHipIdentity* old=&pair_hip_ticket.hidden;
    EifTmpAdapter* adapter=pair_tmp_adapter;
    if(!adapter||pair_blink_edges.closed||!blink_same_scope(old->scope,pair_blink_edges.equip))
        return 0;
    PairBlinkProof proof={adapter,0};
    const BlinkReader reader={&proof,pair_blink_scope,pair_blink_manager,pair_blink_read,pair_blink_build()};
    SamplesHipIdentity pouch={0};
    SamplesMaterials hip={0},held={0};
    SamplesGaugeTargets targets={0};
    if(pair_hip_locate(&reader,&old->scope,BL_EQUIP,&pouch)||
       !pair_hip_living(&reader,&old->scope)||
       !entity_instance_same_lifetime(&old->life,&pouch.life)||
       old->unit!=pouch.unit||old->descriptor!=pouch.descriptor||old->manager!=pouch.manager||
       old->index!=pouch.index||old->network!=pouch.network||
       pair_material_capture(&reader,&old->scope,&held,&hip,0)||
       !samples_gauge_targets(&hip,&held,&targets)||
       !samples_gauge_targets(&held,&hip,held_targets))return 0;
    return samples_gauge_material_same(&pair_gauge_trial.drawn.rows[slot],&targets.rows[slot]);
}

static void pair_gauge_detour(void* material,uint32_t variable,float value)
{
    SamplesGaugeSetter original=pair_gauge_original;
    if(pair_gauge_hook!=GAUGE_HOOK_ACCEPTED||!original||(uintptr_t)original==pair_gauge_hook_target||
       original==pair_gauge_detour)return;
    int suppress=0;
    if(samples_gauge_repaint_scope((uintptr_t)_ReturnAddress(),pair_gauge_stock_return,
       GetCurrentThreadId(),(DWORD)InterlockedCompareExchange(&pair_gauge_owner_thread,0,0),variable)){
        const int slot=samples_gauge_slot(&pair_gauge_trial,(uintptr_t)material,variable);
        if(slot>=0){
            SamplesGaugeTargets held={0};
            __try {
                if(pair_gauge_live_target(slot,&held)){
                    int changed=samples_held_gauge_refresh(&pair_held_gauge,&held,original,value);
                    suppress=changed>=0;
                    if(changed>0)
                        cand_log("TMP-HELD-FILL seq=%llu edge=stock value=%.9g lods=4",
                            (unsigned long long)pair_hip_ticket.hidden.scope.sequence,(double)value);
                }
            }
            __except(EXCEPTION_EXECUTE_HANDLER){suppress=0;}
            if(!pair_gauge_logged){
                pair_gauge_logged=1;
                cand_log("TMP-HIP-REPAINT seq=%llu accepted=%d mesh=%u stock=%.9g",
                         (unsigned long long)pair_hip_ticket.hidden.scope.sequence,suppress,
                         pair_gauge_trial.drawn.rows[slot].mesh_index,(double)value);
            }
            if(!suppress)InterlockedExchange(&pair_gauge_owner_thread,0);
        }
    }
    samples_gauge_forward(original,material,variable,value,suppress);
}

static void pair_gauge_install(HfMod* mod)
{
    size_t game_size=0,exe_size=0;
    const char* why="sdk";
    int result=-1;
    if(pair_gauge_install_checked)return;
    pair_gauge_install_checked=1;
    if(!cand_api->build_id||!cand_api->module_base||!cand_api->code_matches||
       cand_api->size<offsetof(HfApi,hook_function)+sizeof cand_api->hook_function||
       !cand_api->hook_function)goto receipt;
    why="build";
    const char* build=cand_api->build_id();
    if(!build||strcmp(build,"25480438"))goto receipt;
    why="modules";
    const uintptr_t game=cand_api->module_base("game.dll",&game_size);
    const uintptr_t exe=cand_api->module_base("helldivers2.exe",&exe_size);
    if(!game||game_size<0x9d50b6u||!exe||exe_size!=0x39e8000u)goto receipt;
    why="stock-caller";
    if(!cand_api->code_matches(game+0x9d509au,gauge_stock_pin))goto receipt;
    why="setter-name";
    const uintptr_t target=pair_samples_named("MaterialSetScalar",exe+0x4f33d0u);
    if(!target)goto receipt;
    why="setter-image-or-bytes";
    if(!pair_gauge_executable(target,exe)||!cand_api->code_matches(target,gauge_setter_pin))goto receipt;
    pair_gauge_hook_target=target;
    pair_gauge_stock_return=game+0x9d50b6u;
    pair_gauge_hook=GAUGE_HOOK_ACCEPTED;
    result=cand_api->hook_function(mod,"MaterialSetScalar",(void*)pair_gauge_detour,
                                  (void**)&pair_gauge_original,0);
    if(result==0){
        why=pair_gauge_original?"accepted-original":"accepted-pending";
    }else if(result==1&&!pair_gauge_original){
        pair_gauge_hook=GAUGE_HOOK_REFUSED;
        why="loader-refused";
    }else{
        pair_gauge_hook=GAUGE_HOOK_AMBIGUOUS;
        why="loader-ambiguous";
    }
receipt:
    cand_api->log(mod,"TMP-HIP-REPAINT install=%s result=%d",why,result);
}

static SamplesGaugeSetter pair_gauge_bind_setter(uintptr_t exe)
{
    const uintptr_t target=exe+0x4f33d0u;
    const SamplesGaugeSetter original=pair_gauge_original;
    if(!pair_gauge_executable(target,exe))return NULL;
    if(pair_gauge_hook==GAUGE_HOOK_ACCEPTED){
        if(target!=pair_gauge_hook_target||(uintptr_t)original==target||original==pair_gauge_detour||
           !pair_gauge_executable((uintptr_t)original,0))return NULL;
        return samples_gauge_setter(pair_gauge_hook,NULL,original);
    }
    if(pair_samples_named("MaterialSetScalar",target)!=target||
       !cand_api->code_matches(target,gauge_setter_pin))return NULL;
    return samples_gauge_setter(pair_gauge_hook,(SamplesGaugeSetter)target,original);
}

static const char* pair_gauge_prepare(const BlinkReader* reader,const BlinkScope* scope,BlinkEdge edge,
                                      const SamplesHipIdentity* pouch,SamplesGaugeTargets* targets,
                                      SamplesGaugeTargets* held_targets,SamplesGaugeSetter* setter,uint32_t* count)
{
    const uintptr_t game=cand_session.runtime.platform.game;
    const uintptr_t exe=cand_session.runtime.platform.exe;
    SamplesMaterialApi api={0};
    SamplesMaterials hip={0},again={0},held={0};
    SamplesHipIdentity closing={0};
    const char* why=pair_material_bind(&api);
    if(why)return why;
    const SamplesGaugeSetter prepared=pair_gauge_bind_setter(exe);
    if(!prepared)return "scalar-binding";
    PairSamplesUnitFromHandle unit=(PairSamplesUnitFromHandle)pair_samples_named("UnitFromHandle",exe+0x9d8c0u);
    void* live=unit?unit(pouch->unit):NULL;
    if(!live)return "hip-unit";
    if(edge==BL_EQUIP)why=pair_material_capture(reader,scope,&held,&hip,1);
    else why=samples_material_collect(&api,pouch->unit,&hip);
    if(why)return why;
    if(!samples_gauge_targets(&hip,edge==BL_EQUIP?&held:NULL,targets)||
       (edge==BL_EQUIP&&!samples_gauge_targets(&held,&hip,held_targets)))return "yellow-topology";

    uint64_t raw=0;
    unsigned char mode=0xff;
    if(!cand_api->code_matches(game+0x9d4901u,"4c 8b 1d a0 20 95 02 45 33 c9 45 8b c1")||
       !cand_api->code_matches(game+0x9d49bdu,"4c 6b c1 4c 4d 03 43 40 45 85 f6 75 25")||
       !cand_api->code_matches(game+0x9d4e01u,"80 7c 01 48 00")||
       samples_count_read_mode(reader,game+0x33269a8u,pouch->life.entity,&raw,&mode)==SAMPLES_UNKNOWN||
       raw>UINT32_MAX)return "stock-count";
    if(mode!=0)return "stock-mode";
    if(unit(pouch->unit)!=live||samples_material_collect(&api,pouch->unit,&again)||
       memcmp(&hip,&again,sizeof hip)||
       pair_hip_locate(reader,scope,edge,&closing)||
       !entity_instance_same_lifetime(&pouch->life,&closing.life)||
       pouch->unit!=closing.unit||pouch->descriptor!=closing.descriptor||
       pouch->manager!=closing.manager||pouch->index!=closing.index||pouch->network!=closing.network||
       !pair_hip_living(reader,scope))return "closing-identity";

    *setter=prepared;
    *count=(uint32_t)raw;
    return NULL;
}

static const char* pair_gauge_hip(const BlinkReader* reader,const BlinkScope* scope,BlinkEdge edge,
                                  int confirmed_throw,const SamplesHipIdentity* pouch,const char* why)
{
    SamplesGaugeTargets targets={0},held={0};
    SamplesGaugeSetter setter=NULL;
    uint32_t count=0,selector=UINT32_MAX;
    InterlockedExchange(&pair_gauge_owner_thread,0);
    memset(&pair_held_gauge,0,sizeof pair_held_gauge);
    if(pair_hip_ticket.disabled||(edge==BL_WITHDRAW&&!pair_hip_ticket.open))return "trial-closed";
    if(!why&&edge==BL_EQUIP&&!pair_hip_throw_ready())why="throw-witness-unavailable";
    if(!why&&edge==BL_WITHDRAW&&!confirmed_throw&&
       (!cand_read_selector(NULL,cand_registry()->owner.binding.row,&selector)||selector<1||selector>6))
        why="nonordinary-return";
    if(!why&&!pair_hip_living(reader,scope))why="owner-life";
    if(!why){
        __try { why=pair_gauge_prepare(reader,scope,edge,pouch,&targets,&held,&setter,&count); }
        __except(EXCEPTION_EXECUTE_HANDLER){why="guarded-preflight";}
    }
    if(!samples_gauge_edge(&pair_gauge_trial,scope,edge,why?NULL:pouch,&targets,setter,count))
        return why?why:"ticket-or-material-changed";
    if(edge==BL_EQUIP){
        samples_held_gauge_seed(&pair_held_gauge,&held,setter,(float)count);
        cand_log("TMP-HELD-FILL seq=%llu edge=seed value=%u lods=4",
                 (unsigned long long)scope->sequence,count);
    }
    if(edge==BL_EQUIP&&setter==pair_gauge_original&&
       pair_gauge_stock_return==cand_session.runtime.platform.game+0x9d50b6u&&
       cand_api->code_matches(cand_session.runtime.platform.game+0x9d509au,gauge_stock_pin)){
        pair_gauge_logged=0;
        InterlockedExchange(&pair_gauge_owner_thread,(LONG)scope->thread);
    }
    cand_log("TMP-HIP-GAUGE seq=%llu hip=%u.%u edge=%s count=%u submitted=%u lods=4 setter=%s",
        (unsigned long long)scope->sequence,pouch->life.entity,(unsigned)pouch->life.generation,
        confirmed_throw?"confirmed-throw":edge==BL_EQUIP?"equip":"ordinary",count,edge==BL_EQUIP?0:count,setter==pair_gauge_original?"original":"direct");
    return NULL;
}
