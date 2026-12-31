/* Current shared avatar storage. Constructor proof: EntityManager+40 reaches
 * the owner bundle+1400. Callers must also prove that equality NOW, not infer
 * it from the old F31AD8/F32F18 offset arithmetic. Observation-local only. */
#ifndef EIF_AVATAR_RECORD_LAYOUT_H
#define EIF_AVATAR_RECORD_LAYOUT_H
#include "entity_layout.h"
typedef struct AvatarRecordLayout {
    EelRead read;void* user;uint64_t game,size,manager;
    int32_t records;unsigned site,checking,valid;unsigned char code[8][20];
} AvatarRecordLayout;
static int arl_source_read(void* user,uint64_t at,void* out,unsigned bytes)
{
    AvatarRecordLayout* v=user;unsigned site=v->site++;
    if(site>=8 || bytes>sizeof(v->code[site]) || !v->read(v->user,at,out,bytes))return 0;
    if(v->checking)return !memcmp(v->code[site],out,bytes);
    memcpy(v->code[site],out,bytes);return 1;
}
static int arl_begin(AvatarRecordLayout* v,EelRead read,void* user,uint64_t game,uint64_t size)
{
    memset(v,0,sizeof(*v));v->read=read;v->user=user;v->game=game;v->size=size;
    if(!read || size<0x346BFA0 || !eel_records(arl_source_read,v,game,size,&v->records) ||
       !read(user,game+0x346BF98,&v->manager,8) || v->manager<0x10000 ||
       v->manager>UINT64_C(0x800000000000)-0x1440-24 || (v->manager&7))return 0;
    v->valid=1;return 1;
}
static int arl_record(const AvatarRecordLayout* v,uint64_t owner,uint32_t index,uint64_t* record,uint64_t* array)
{
    uint64_t start,at;
    if(!v || !v->valid || owner!=v->manager+0x1440 ||
       !eel_record_address(v->manager,v->records,0,&start) ||
       !eel_record_address(v->manager,v->records,index,&at))return 0;
    if(array)*array=start;*record=at;return 1;
}
static int arl_final(AvatarRecordLayout* v)
{
    int32_t records;uint64_t manager=0,owner=0;
    if(!v || !v->valid)return 0;
    v->valid=0;v->checking=1;v->site=0;
    return eel_records(arl_source_read,v,v->game,v->size,&records) && records==v->records &&
        v->read(v->user,v->game+0x346BF98,&manager,8) && manager==v->manager &&
        v->read(v->user,v->game+0x3326B90,&owner,8) && owner==v->manager+0x1440;
}
#endif
