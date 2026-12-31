#ifndef EIF_SAMPLES_MATERIAL_IDENTITY_H
#define EIF_SAMPLES_MATERIAL_IDENTITY_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum { SAMPLES_MESH_LIMIT=32, SAMPLES_SLOT_LIMIT=64 };
typedef struct {
    uintptr_t mesh,token,render_context;
    uint32_t mesh_index,slot,material_index,render;
} SamplesMaterial;
typedef struct {
    SamplesMaterial items[SAMPLES_MESH_LIMIT*2];
    unsigned count,meshes;
} SamplesMaterials;
typedef struct {
    uint32_t (*meshes)(uint32_t);
    void* (*mesh)(uint32_t,int32_t);
    uint32_t (*material_count)(void*);
    int32_t (*slot)(void*,uint32_t);
    void* (*material)(void*,uint32_t);
    int (*read)(uintptr_t,void*,size_t);
} SamplesMaterialApi;

static const char* samples_material_collect(const SamplesMaterialApi* api,uint32_t unit,
                                            SamplesMaterials* result)
{
    static const uint32_t slots[]={0xbdf8ccd0u,0xfaef6646u};
    result->meshes=api->meshes(unit);
    if(!result->meshes||result->meshes>SAMPLES_MESH_LIMIT)return "mesh-count";
    for(uint32_t m=0;m<result->meshes;++m){
        void* mesh=api->mesh(unit,(int32_t)m);
        uint32_t slot_count=0;
        if(!mesh||!api->read((uintptr_t)mesh+0x58,&slot_count,sizeof slot_count)||
           slot_count>SAMPLES_SLOT_LIMIT)return "mesh-slot-count";
        const uint32_t count=api->material_count(mesh);
        if(count>SAMPLES_SLOT_LIMIT)return "material-count";
        for(unsigned i=0;i<2;++i){
            int32_t index=api->slot(mesh,slots[i]);
            if(index==-1)continue;
            if(index<0||(uint32_t)index>=count||(uint32_t)index>=slot_count)return "material-index";
            void* token=api->material(mesh,(uint32_t)index);
            unsigned char record[12];
            if(!token||!api->read((uintptr_t)token+4,record,sizeof record))return "material-read";
            SamplesMaterial* row=&result->items[result->count++];
            row->mesh=(uintptr_t)mesh;row->token=(uintptr_t)token;
            row->mesh_index=m;row->slot=slots[i];row->material_index=(uint32_t)index;
            memcpy(&row->render,record,4);
            memcpy(&row->render_context,record+4,8);
        }
    }
    return NULL;
}
#endif
