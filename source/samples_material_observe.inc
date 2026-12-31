#include "samples_material_identity.h"

static const char mesh_count_pin[]="f7 81 d8 00 00 00 93 01 00 00 74 04 8b 41 18 c3 33 c0 c3";
static const char mesh_slot_pin[]="44 8b 41 58 33 c0 45 85 c0 74 12 4c 8b 49 60 90 41 3b 14 81 74 0c ff c0 41 3b c0 72 f3 b8 ff ff ff ff c3";
static const char mesh_material_pin[]="48 8b 41 20 8b d2 48 8b 04 d0 c3";

static uintptr_t pair_material_leaf(uintptr_t exe,uintptr_t table,unsigned offset,unsigned rva,
                                   const char* name,const char* pin)
{
    uintptr_t actual=0,target=exe+rva;
    MEMORY_BASIC_INFORMATION page;
    if(!pair_tmp_read(NULL,table+offset,&actual,8)||actual!=target||
       !VirtualQuery((const void*)target,&page,sizeof page)||page.AllocationBase!=(void*)exe||
       page.Type!=MEM_IMAGE||page.State!=MEM_COMMIT||(page.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !((page.Protect&0xffu)==PAGE_EXECUTE||(page.Protect&0xffu)==PAGE_EXECUTE_READ||
         (page.Protect&0xffu)==PAGE_EXECUTE_READWRITE||(page.Protect&0xffu)==PAGE_EXECUTE_WRITECOPY)||
       !cand_api->code_matches(target,pin))return 0;
    if(name){
        uintptr_t named=cand_api->function(cand_mod,name);
        if(named&&named!=target)return 0;
    }
    return target;
}

static int pair_material_read(uintptr_t address,void* out,size_t size)
{
    if(address<0x10000u||address>=UINT64_C(0x800000000000)||size>64)return 0;
    return pair_tmp_read(NULL,address,out,(unsigned)size);
}

static const char* pair_material_bind(SamplesMaterialApi* api)
{
    uintptr_t game=cand_session.runtime.platform.game,exe=cand_session.runtime.platform.exe;
    uintptr_t root=0,unit=0,mesh=0;
    size_t size=0;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    if(!cand_api->module_base||cand_api->module_base("helldivers2.exe",&size)!=exe||
       size!=0x39e8000u||exe>UINTPTR_MAX-size||!pair_material_read(exe,&dos,sizeof dos)||
       dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<(LONG)sizeof dos||
       (size_t)dos.e_lfanew>size-sizeof nt||
       !pair_tmp_read(NULL,exe+(size_t)dos.e_lfanew,&nt,(unsigned)sizeof nt)||
       nt.Signature!=IMAGE_NT_SIGNATURE||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
       nt.FileHeader.TimeDateStamp!=0x6ab382e4u||nt.OptionalHeader.SizeOfImage!=size)
        return "engine-image";
    if(!pair_tmp_read(NULL,game+0x3326308u,&root,8)||root!=exe+0x27c8d80u||
       !pair_tmp_read(NULL,root+0x18,&unit,8)||unit!=exe+0x27c8f10u||
       !pair_tmp_read(NULL,root+0xe8,&mesh,8)||mesh!=exe+0x27cb6b0u)return "engine-table";
    if(cand_api->size<offsetof(HfApi,function)+sizeof cand_api->function||!cand_api->function)
        return "stock-api";
    api->meshes=(uint32_t(*)(uint32_t))pair_material_leaf(exe,unit,0x1a8,0x200cd0u,"UnitNumMeshes",
        "48 83 ec 28 e8 e7 cb e9 ff 48 8b c8 48 8b 10 48 83 c4 28 48 ff a2 f8 00 00 00");
    api->mesh=(void*(*)(uint32_t,int32_t))pair_material_leaf(exe,unit,0x1b8,0x200d20u,"UnitMesh",
        "48 89 5c 24 08 57 48 83 ec 20 8b fa e8 8f cb e9 ff 48 8b c8 48 8b d8 4c 8b 00");
    if(!api->meshes||!api->mesh)return "unit-leaf";
    api->material_count=(uint32_t(*)(void*))pair_material_leaf(exe,mesh,8,0x344300u,NULL,mesh_count_pin);
    api->slot=(int32_t(*)(void*,uint32_t))pair_material_leaf(exe,mesh,0x10,0x344320u,NULL,mesh_slot_pin);
    api->material=(void*(*)(void*,uint32_t))pair_material_leaf(exe,mesh,0x18,0x344350u,NULL,mesh_material_pin);
    if(!api->material_count||!api->slot||!api->material)return "mesh-leaf";
    api->read=pair_material_read;
    return NULL;
}

static const char* pair_material_capture(const BlinkReader* reader,const BlinkScope* scope,
                                         SamplesMaterials* held,SamplesMaterials* hip,int log_scope)
{
    uintptr_t game=cand_session.runtime.platform.game,exe=cand_session.runtime.platform.exe;
    SamplesHipIdentity pouch={0},pouch_again={0};
    SamplesMaterialApi api={0};
    SamplesMaterials held_again={0},hip_again={0};
    unsigned char held_desc[16],closing[16];
    const char* why=pair_hip_locate(reader,scope,BL_EQUIP,&pouch);
    if(why)return why;
    why=pair_material_bind(&api);
    if(why)return why;
    PairSamplesDescriptor descriptor=(PairSamplesDescriptor)pair_samples_named("EntityDescriptor",game+0xfd9d40u);
    PairSamplesUnitFromHandle unit=(PairSamplesUnitFromHandle)pair_samples_named("UnitFromHandle",exe+0x9d8c0u);
    if(!descriptor||!unit)return "identity-bind";
    uintptr_t desc=(uintptr_t)descriptor(scope->member);
    if(!pair_material_read(desc,held_desc,sizeof held_desc)||blink_u64(held_desc)!=BLINK_RESOURCE)
        return "held-descriptor";
    uint32_t held_unit=blink_u32(held_desc+0xc);
    void* held_live=unit(held_unit);
    void* pouch_live=unit(pouch.unit);
    if(!held_live||!pouch_live||held_live==pouch_live)return "unit-lifetime";
    why=samples_material_collect(&api,held_unit,held);
    if(why)return why;
    why=samples_material_collect(&api,pouch.unit,hip);
    if(why)return why;
    if(unit(held_unit)!=held_live||unit(pouch.unit)!=pouch_live)return "unit-changed";
    if(samples_material_collect(&api,held_unit,&held_again)||
       samples_material_collect(&api,pouch.unit,&hip_again)||
       memcmp(held,&held_again,sizeof *held)||memcmp(hip,&hip_again,sizeof *hip))
        return "material-changed";
    if((uintptr_t)descriptor(scope->member)!=desc||!pair_material_read(desc,closing,sizeof closing)||
       memcmp(held_desc,closing,sizeof closing)||
       pair_hip_locate(reader,scope,BL_EQUIP,&pouch_again)||
       !entity_instance_same_lifetime(&pouch.life,&pouch_again.life)||
       pouch.unit!=pouch_again.unit||pouch.descriptor!=pouch_again.descriptor||
       !reader->current(reader->context,scope,BL_EQUIP))return "closing-scope";
    if(log_scope)cand_log("TMP-MATERIAL seq=%llu thread=%u held=%u.%llu unit=%u hip=%u.%u hip_unit=%u meshes=%u/%u",
             (unsigned long long)scope->sequence,scope->thread,scope->member,
             (unsigned long long)scope->member_generation,held_unit,pouch.life.entity,
             (unsigned)pouch.life.generation,pouch.unit,held->meshes,hip->meshes);
    return NULL;
}

static void pair_material_observe(const BlinkReader* reader,const BlinkScope* scope)
{
    static unsigned attempted;
    if(attempted||reader->build!=BLINK_BUILD||!reader->current(reader->context,scope,BL_EQUIP))return;
    attempted=1;
    SamplesMaterials held={0},hip={0};
    const char* why="guarded-read";
    __try { why=pair_material_capture(reader,scope,&held,&hip,1); }
    __except(EXCEPTION_EXECUTE_HANDLER){why="guarded-read";}
    if(why){
        cand_log("TMP-MATERIAL refused=%s",why);
        return;
    }
    const SamplesMaterials* rows[]={&held,&hip};
    for(unsigned side=0;side<2;++side){
        unsigned yellow=0;
        for(unsigned i=0;i<rows[side]->count;++i){
            const SamplesMaterial* m=&rows[side]->items[i];
            yellow+=m->slot==0xbdf8ccd0u;
            cand_log("TMP-MATERIAL seq=%llu side=%s mesh=%u slot=%08x index=%u token=%llx render=%08x context=%llx",
                (unsigned long long)scope->sequence,side?"hip":"held",m->mesh_index,m->slot,
                m->material_index,(unsigned long long)m->token,m->render,(unsigned long long)m->render_context);
        }
        if(!yellow)cand_log("TMP-MATERIAL side=%s yellow=absent",side?"hip":"held");
    }
}
