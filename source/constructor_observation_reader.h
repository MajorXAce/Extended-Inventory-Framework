/* Bounded read-only request sampler. No SDK/native entry or fixed process identity. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_READER_H
#define USS_CONSTRUCTOR_OBSERVATION_READER_H
#include "constructor_observation_record.h"
#include "avatar_record_layout.h"
enum { CTOR_READ_LIMIT=192,CTOR_BYTE_LIMIT=4096 };
typedef struct ConstructorReadBudget ConstructorReadBudget;
typedef struct ConstructorReadIo {
    void* user;uint64_t game;
    int (*read)(void*,uint64_t,void*,unsigned); /* 1=read succeeded; future SDK adapter converts its convention. */
    int (*context)(ConstructorReadBudget*,ConstructorIdentity*); /* Must use the same budget; fresh identity/selection proof. */
} ConstructorReadIo;
struct ConstructorReadBudget {const ConstructorReadIo* io;unsigned calls,bytes,failed;AvatarRecordLayout avatar;
    /* Observation-local metadata borrow, installed by a qualified SDK scope.
     * Never use a copied budget as reusable proof after its IO owner returns. */
    void* scope_user;int (*scope_final)(void*,uint64_t,uint32_t);
};
static inline int constructor_read(ConstructorReadBudget* b,uint64_t address,void* output,unsigned bytes)
{
    if(!b || !b->io || !b->io->read || b->failed || !output || !address || !bytes ||
       b->calls>=CTOR_READ_LIMIT || bytes>CTOR_BYTE_LIMIT-b->bytes || address>UINT64_MAX-(bytes-1)){
        if(b)b->failed=1;return 0;}
    ++b->calls;b->bytes+=bytes;
    if(!b->io->read(b->io->user,address,output,bytes)){b->failed=1;return 0;}return 1;
}
/* Complete owners call once, after their final context. Intermediate scope
 * readers only acquire/reuse. Generic non-SDK readers have no metadata borrow. */
static inline int constructor_budget_final(ConstructorReadBudget* b,uint64_t epoch,uint32_t thread)
{
 if(!b||b->failed||(b->avatar.valid&&b->avatar.user!=b)||(b->scope_final&&!b->avatar.valid))return 0;
 if(b->avatar.valid&&!arl_final(&b->avatar))return 0;
 return !b->failed&&(!b->scope_final||b->scope_final(b->scope_user,epoch,thread));
}
static inline int constructor_memory_snapshot(const ConstructorReadIo* io,const ConstructorIdentity* expected,
    ConstructorSnapshot* out,ConstructorReadBudget* budget)
{
    ConstructorIdentity first={0},last={0};uint64_t controller=0,admission=0,c2=0,a2=0;
    uint32_t indices[2]={0},again[2]={0};unsigned char adm_again[8],prefix_again[16];unsigned j,index;
    if(!out || !budget)return 0;
    memset(out,0,sizeof(*out));*budget=(ConstructorReadBudget){0};budget->io=io;
    if(!io || !io->context || !expected || !io->game || io->game>UINT64_MAX-0x347ce78u)return 0;
    if(!io->context(budget,&first) || budget->failed || !constructor_identity_equal(&first,expected))return 0;
    if(!constructor_read(budget,io->game+0x346d560,&controller,8) || !constructor_read(budget,io->game+0x347ce70,&admission,8) ||
       controller!=expected->controller || !admission || controller>UINT64_MAX-0x1f08u || admission>UINT64_MAX-7)return 0;
    if(!constructor_read(budget,controller+0x1f8,indices,8) || indices[0]>=32 || indices[1]>=32)return 0;
    out->identity=first;out->head=indices[0];out->tail=indices[1];out->count=(out->tail+32-out->head)%32;
    if(!constructor_read(budget,admission,out->admission,8))return 0;
    for(j=0;j<out->count;++j){index=(out->head+j)%32;
        if(!constructor_read(budget,controller+0x200+(uint64_t)index*0xe8,out->prefix[j],16))return 0;}
    if(!constructor_read(budget,io->game+0x346d560,&c2,8) || !constructor_read(budget,io->game+0x347ce70,&a2,8) || c2!=controller || a2!=admission ||
       !constructor_read(budget,controller+0x1f8,again,8) || memcmp(indices,again,8) ||
       !constructor_read(budget,admission,adm_again,8) || memcmp(out->admission,adm_again,8))return 0;
    for(j=0;j<out->count;++j){index=(out->head+j)%32;
        if(!constructor_read(budget,controller+0x200+(uint64_t)index*0xe8,prefix_again,16) || memcmp(out->prefix[j],prefix_again,16))return 0;}
    if(!io->context(budget,&last) || budget->failed || !constructor_identity_equal(&first,&last))return 0;
    /* SDK avatar scopes share only THIS complete observation budget. Generic
     * non-SDK fixtures leave avatar.valid zero. Finalize before proof acceptance. */
    if(!constructor_budget_final(budget,expected->epoch,expected->thread))return 0;
    out->valid=1;return 1;
}
#endif
