#ifndef EIF_SAMPLES_HIP_GAUGE_H
#define EIF_SAMPLES_HIP_GAUGE_H

#include "samples_material_identity.h"
#include "samples_hip_trial.h"

#define SAMPLES_GAUGE_SLOT 0xbdf8ccd0u
#define SAMPLES_GAUGE_SCALAR 0x1c326a98u

typedef void (*SamplesGaugeSetter)(void*,uint32_t,float);
typedef enum { GAUGE_HOOK_NONE, GAUGE_HOOK_REFUSED, GAUGE_HOOK_ACCEPTED, GAUGE_HOOK_AMBIGUOUS } SamplesGaugeHook;

static SamplesGaugeSetter samples_gauge_setter(SamplesGaugeHook hook,SamplesGaugeSetter direct,
                                                SamplesGaugeSetter original)
{
    if(hook==GAUGE_HOOK_ACCEPTED)return original;
    if((hook==GAUGE_HOOK_NONE||hook==GAUGE_HOOK_REFUSED)&&!original)return direct;
    return NULL;
}

static int samples_gauge_repaint_scope(uintptr_t caller,uintptr_t stock,uint32_t thread,uint32_t owner,
                                       uint32_t variable)
{
    return stock&&caller==stock&&owner&&thread==owner&&variable==SAMPLES_GAUGE_SCALAR;
}
typedef struct {
    SamplesMaterial rows[4];
} SamplesGaugeTargets;
typedef struct {
    SamplesHipTicket* ticket;
    SamplesGaugeTargets drawn;
} SamplesGaugeTrial;

static int samples_gauge_alias(const SamplesMaterial* a,const SamplesMaterial* b)
{
    return a->token==b->token||(a->render==b->render&&a->render_context==b->render_context);
}

static int samples_gauge_targets(const SamplesMaterials* hip,const SamplesMaterials* held,
                                 SamplesGaugeTargets* out)
{
    static const uint32_t yellow_indices[]={1,1,2,1};
    static const uint32_t ring_indices[]={2,2,1,2};
    if(hip->meshes!=6||hip->count!=8||(held&&(held->meshes!=6||held->count!=8)))return 0;
    for(unsigned i=0;i<4;++i){
        const SamplesMaterial* yellow=&hip->items[2*i];
        const SamplesMaterial* ring=&hip->items[2*i+1];
        if(yellow->slot!=SAMPLES_GAUGE_SLOT||yellow->mesh_index!=i+2||
           yellow->material_index!=yellow_indices[i]||!yellow->token||
           !yellow->render_context||yellow->render>=0xffffffu||
           ring->slot!=0xfaef6646u||ring->mesh_index!=i+2||ring->material_index!=ring_indices[i])
            return 0;
        for(unsigned j=0;j<hip->count;++j)
            if(j!=2*i&&samples_gauge_alias(yellow,&hip->items[j]))return 0;
        if(held)
            for(unsigned j=0;j<held->count;++j)
                if(samples_gauge_alias(yellow,&held->items[j]))return 0;
        out->rows[i]=*yellow;
    }
    return 1;
}

typedef struct {
    const SamplesGaugeTargets* targets;
    SamplesGaugeSetter setter;
    float restore;
} SamplesGaugeWrite;

static void samples_gauge_submit(void* context,uint32_t unit,unsigned returning)
{
    const SamplesGaugeWrite* write=context;
    (void)unit;
    for(unsigned i=0;i<4;++i)
        write->setter((void*)write->targets->rows[i].token,SAMPLES_GAUGE_SCALAR,
                      returning?write->restore:0.0f);
}

static int samples_gauge_edge(SamplesGaugeTrial* trial,const BlinkScope* scope,BlinkEdge edge,
                              const SamplesHipIdentity* hip,const SamplesGaugeTargets* targets,
                              SamplesGaugeSetter setter,uint32_t count)
{
    int permitted=hip&&targets&&setter;
    if(permitted&&edge==BL_WITHDRAW){
        for(unsigned i=0;i<4;++i){
            const SamplesMaterial* a=&trial->drawn.rows[i];
            const SamplesMaterial* b=&targets->rows[i];
            if(a->mesh!=b->mesh||a->token!=b->token||a->render!=b->render||
               a->render_context!=b->render_context||a->material_index!=b->material_index||
               a->mesh_index!=b->mesh_index||a->slot!=b->slot)permitted=0;
        }
    }
    SamplesGaugeWrite write={targets,setter,(float)count};
    const int issued=samples_hip_trial_edge(trial->ticket,scope,edge,hip,permitted,
                                            samples_gauge_submit,&write);
    if(issued&&edge==BL_EQUIP)trial->drawn=*targets;
    else if(!trial->ticket->open)memset(&trial->drawn,0,sizeof trial->drawn);
    return issued;
}
/* The caller/owner gate is evaluated before reading an engine-owned receiver. */
static int samples_gauge_slot(const SamplesGaugeTrial* trial,uintptr_t token,uint32_t variable)
{
    if(!trial->ticket->open||trial->ticket->disabled||variable!=SAMPLES_GAUGE_SCALAR)return -1;
    for(int i=0;i<4;++i)
        if(trial->drawn.rows[i].token==token)return i;
    return -1;
}

static int samples_gauge_material_same(const SamplesMaterial* a,const SamplesMaterial* b)
{
    return a->mesh==b->mesh&&a->token==b->token&&a->render==b->render&&
           a->render_context==b->render_context&&a->material_index==b->material_index&&
           a->mesh_index==b->mesh_index&&a->slot==b->slot;
}

typedef struct {
    SamplesGaugeTargets drawn;
    float value;
} SamplesHeldGauge;

static void samples_held_gauge_seed(SamplesHeldGauge* fill,const SamplesGaugeTargets* held,
                                    SamplesGaugeSetter setter,float value)
{
    fill->drawn=*held;
    fill->value=value;
    for(unsigned i=0;i<4;++i)
        setter((void*)held->rows[i].token,SAMPLES_GAUGE_SCALAR,value);
}

static int samples_held_gauge_refresh(SamplesHeldGauge* fill,const SamplesGaugeTargets* held,
                                      SamplesGaugeSetter setter,float value)
{
    if(!(value>=0.0f&&value<=4294967296.0f))return -1;
    for(unsigned i=0;i<4;++i)
        if(!samples_gauge_material_same(&fill->drawn.rows[i],&held->rows[i]))return -1;
    if(value==fill->value)return 0;
    samples_held_gauge_seed(fill,held,setter,value);
    return 1;
}

static void samples_gauge_forward(SamplesGaugeSetter original,void* material,uint32_t variable,
                                  float value,int suppress)
{
    original(material,variable,suppress?0.0f:value);
}
#endif
