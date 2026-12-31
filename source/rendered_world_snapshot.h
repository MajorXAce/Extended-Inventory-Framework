/* Diagnostic-only last-render pose reader. No native calls, writes or unit scan.
 * Caller supplies fresh module/code, owner/session/thread authority and rechecks
 * its context before journaling. A stable result is not a current-mission proof.
 */
#ifndef EIF_RENDERED_WORLD_SNAPSHOT_H
#define EIF_RENDERED_WORLD_SNAPSHOT_H
#include <stdint.h>
#include <string.h>
enum { RW_WORLD_LIMIT=16, RW_MAX_READS=12+4*RW_WORLD_LIMIT,
       RW_MAX_BYTES=184+40*RW_WORLD_LIMIT };
enum { RW_ARGUMENT, RW_READ_FAILED, RW_LAYOUT, RW_NONFINITE,
       RW_NO_WORLD, RW_CHANGED, RW_OK };
typedef struct RwIo { void* user;int (*read)(void*,uint64_t,void*,unsigned); } RwIo;
typedef struct RwBudget { unsigned calls,bytes,reason; } RwBudget;
typedef struct RwKey { uint64_t world,stamp;uint32_t units; } RwKey;
typedef struct RwPass {
    uint64_t manager,array;uint32_t count,winner;
    RwKey keys[RW_WORLD_LIMIT];unsigned char pose[64];
} RwPass;
typedef struct RenderedWorldSnapshot {
    uint64_t world,stamp;unsigned char pose[64];uint32_t world_count,valid;
} RenderedWorldSnapshot;
static inline int rw_address(uint64_t p,unsigned n)
{ return n && p>=65536 && p<=UINT64_C(0x7fffffffffff)-n; }
static inline int rw_pointer(uint64_t p,unsigned n)
{ return (p&7)==0 && rw_address(p,n); }
static inline int rw_read(const RwIo* io,RwBudget* b,uint64_t at,void* out,unsigned n)
{
    if(!rw_address(at,n) || n>128 || b->calls>=RW_MAX_READS ||
       b->bytes>RW_MAX_BYTES || n>RW_MAX_BYTES-b->bytes){b->reason=RW_LAYOUT;return 0;}
    ++b->calls;b->bytes+=n; /* Even a failed/partial provider read costs its full request. */
    if(!io->read(io->user,at,out,n)){b->reason=RW_READ_FAILED;return 0;}
    return 1;
}
static inline int rw_finite64(uint64_t bits)
{ return ((bits>>52)&UINT64_C(0x7ff))!=UINT64_C(0x7ff); }
static inline int rw_pass(const RwIo* io,uint64_t exe,RwBudget* b,RwPass* p)
{
    uint64_t worlds[RW_WORLD_LIMIT]={0},after;uint32_t i,j,units=0;
    double best=0;
    p->winner=UINT32_MAX;
    if(!rw_read(io,b,exe+0x1a10208,&p->manager,8))return 0;
    if(!rw_pointer(p->manager,0x5a0)){b->reason=RW_LAYOUT;return 0;}
    if(!rw_read(io,b,p->manager+0x590,&p->count,4) ||
       !rw_read(io,b,p->manager+0x598,&p->array,8))return 0;
    if(!p->count || p->count>RW_WORLD_LIMIT || !rw_pointer(p->array,p->count*8)){
        b->reason=RW_LAYOUT;return 0;}
    if(!rw_read(io,b,p->array,worlds,p->count*8))return 0;
    for(i=0;i<p->count;++i){
        double score;RwKey* k=&p->keys[i];k->world=worlds[i];
        if(!rw_pointer(k->world,0x230968)){b->reason=RW_LAYOUT;return 0;}
        for(j=0;j<i;++j)if(worlds[j]==k->world){b->reason=RW_LAYOUT;return 0;}
        if(!rw_read(io,b,k->world+0x230960,&k->stamp,8) ||
           !rw_read(io,b,k->world+0x2305b8,&k->units,4))return 0;
        /* NaN/infinity are diagnostic refusals, not claims about stock policy. */
        if(!rw_finite64(k->stamp)){b->reason=RW_NONFINITE;return 0;}
        memcpy(&score,&k->stamp,8);
        if(score>best || (score==best && k->units>units)){
            best=score;units=k->units;p->winner=i;}
    }
    if(p->winner==UINT32_MAX){b->reason=RW_NO_WORLD;return 0;}
    if(!rw_read(io,b,p->keys[p->winner].world+0x230920,p->pose,64) ||
       !rw_read(io,b,p->keys[p->winner].world+0x230960,&after,8))return 0;
    if(after!=p->keys[p->winner].stamp){b->reason=RW_CHANGED;return 0;}
    for(i=0;i<16;++i){uint32_t bits;memcpy(&bits,p->pose+i*4,4);
        if((bits&UINT32_C(0x7f800000))==UINT32_C(0x7f800000)){
            b->reason=RW_NONFINITE;return 0;}}
    return 1;
}
static inline int rendered_world_snapshot(const RwIo* io,unsigned authorized,
    uint64_t exe,RenderedWorldSnapshot* out,RwBudget* b)
{
    RwPass first={0},last={0};uint32_t i;
    if(out)memset(out,0,sizeof(*out));
    if(!b)return 0;
    *b=(RwBudget){0};
    if(!out || authorized!=1 || !io || !io->read || !rw_pointer(exe,0x1a10210))return 0;
    if(!rw_pass(io,exe,b,&first) || !rw_pass(io,exe,b,&last))return 0;
    b->reason=RW_CHANGED;
    if(first.manager!=last.manager || first.array!=last.array ||
       first.count!=last.count || first.winner!=last.winner)return 0;
    for(i=0;i<first.count;++i)if(first.keys[i].world!=last.keys[i].world ||
        first.keys[i].stamp!=last.keys[i].stamp || first.keys[i].units!=last.keys[i].units)return 0;
    if(memcmp(first.pose,last.pose,64))return 0;
    out->world=first.keys[first.winner].world;out->stamp=first.keys[first.winner].stamp;
    memcpy(out->pose,first.pose,64);out->world_count=first.count;out->valid=1;b->reason=RW_OK;
    return 1;
}
#endif
