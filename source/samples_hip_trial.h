#ifndef EIF_SAMPLES_HIP_TRIAL_H
#define EIF_SAMPLES_HIP_TRIAL_H
#include "entity_instance.h"
#include "native_layout.h"

static inline int samples_hip_code(void* user,uint64_t at,void* out,unsigned size)
{
    return blink_read(user,at,0,out,size);
}

static inline int samples_hip_compact_base(const BlinkReader* reader,uint64_t game,
                                          size_t size,uint32_t* out)
{
    static const EifLayoutSite site={0x11ABBCF,4,{0x42,0x8b,0x94,0x28}};
    static const unsigned char stride[]={0x48,0x6b,0xc1,0x78};
    static const unsigned char suffix[]={0x81,0xfa,0xff,0x7f,0x00,0x00,0x74,0x16,0x48,
        0x8d,0x4c,0x24,0x30,0xe8,0xb7,0xdf,0xe2,0xff};
    unsigned char actual_stride[sizeof stride],actual_suffix[sizeof suffix];
    uint32_t base;
    if(size<site.rva+8+sizeof suffix ||
       !eif_layout_displacement(samples_hip_code,(void*)reader,game,size,&site,&base) ||
       (base&3u) || base>0x2000000u ||
       !blink_read(reader,game,site.rva-4,actual_stride,sizeof actual_stride) ||
       memcmp(actual_stride,stride,sizeof stride) ||
       !blink_read(reader,game,site.rva+8,actual_suffix,sizeof actual_suffix) ||
       memcmp(actual_suffix,suffix,sizeof suffix))return 0;
    *out=base;
    return 1;
}

typedef struct { uint32_t index,network; } SamplesHipLink;

static const char* samples_hip_index(const BlinkReader* reader,uint64_t manager,uint64_t offset,
                                     uint32_t owner,uint32_t* index)
{
    unsigned char header[0x14],entry[8];
    if(!blink_read(reader,manager,offset,header,sizeof header))return "map-header";
    const uint64_t map=blink_u64(header);
    const uint32_t cap=blink_u32(header+8),empty=blink_u32(header+12);
    const uint32_t start=owner*blink_u32(header+16);
    if(!cap||cap>65536u||(cap&(cap-1u))||!owner||owner==empty)return "map-layout";
    for(uint32_t n=0;n<cap&&n<64u;++n){
        uint32_t bucket=(start+n)&(cap-1u);
        if(!blink_read(reader,map,(uint64_t)bucket*8,entry,sizeof entry))return "map-read";
        uint32_t key=blink_u32(entry),row=blink_u32(entry+4);
        if(key==empty)return "map-miss";
        if(key!=owner)continue;
        if(row>=cap)return "map-index";
        *index=row;
        return NULL;
    }
    return cap>64u?"map-budget":"map-miss";
}

static const char* samples_hip_link(const BlinkReader* reader,uint64_t manager,uint32_t owner,
                                    uint32_t base,SamplesHipLink* link)
{
    uint32_t index=0,network=0,count=0;
    const char* why=samples_hip_index(reader,manager,0xf8,owner,&index);
    if(why)return why;
    if(!blink_read(reader,manager,0x70u,&count,4)||index>=count)return "compact-index";
    if(!blink_read(reader,manager,base+(uint64_t)index*0x78u,&network,4))return "compact-read";
    if(network==0x7fffu)return "compact-none";
    if(network>0x7fffu)return "compact-range";
    *link=(SamplesHipLink){index,network};
    return NULL;
}

typedef struct {
    BlinkScope scope;
    EntityInstance life;
    uint64_t manager,descriptor;
    uint32_t index,network,unit;
} SamplesHipIdentity;

typedef struct {
    SamplesHipIdentity hidden;
    unsigned open,disabled;
} SamplesHipTicket;
typedef void (*SamplesHipVisibility)(void*,uint32_t,unsigned);

/* Only identity is retained. The stock call is queued and has no acknowledgment. */
static int samples_hip_trial_edge(SamplesHipTicket* ticket,const BlinkScope* scope,BlinkEdge edge,
                                 const SamplesHipIdentity* current,int permitted,
                                 SamplesHipVisibility set,void* context)
{
    if(ticket->disabled)return 0;
    if(edge==BL_EQUIP){
        if(ticket->open||!current||!permitted||!set||!blink_same_scope(*scope,current->scope)){
            ticket->open=0;
            ticket->disabled=1;
            return 0;
        }
        ticket->hidden=*current;
        ticket->open=1;
        set(context,current->unit,0);
        return 1;
    }
    if(edge!=BL_WITHDRAW||!ticket->open)return 0;
    ticket->open=0;
    const SamplesHipIdentity* old=&ticket->hidden;
    if(!permitted||!set||!current||!blink_same_scope(old->scope,*scope)||
       !blink_same_scope(*scope,current->scope)||
       !entity_instance_same_lifetime(&old->life,&current->life)||
       old->manager!=current->manager||old->descriptor!=current->descriptor||
       old->index!=current->index||old->network!=current->network||old->unit!=current->unit){
        ticket->disabled=1;
        return 0;
    }
    set(context,current->unit,1);
    return 1;
}
#endif
