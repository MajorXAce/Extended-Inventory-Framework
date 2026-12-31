/* Scoped-entry diagnostic payload only. Outer journal proves/rechecks current
 * owner/session/thread/code and exact native phase; this primitive cannot do so.
 */
#ifndef EIF_ADS_RENDERED_SEED_SNAPSHOT_H
#define EIF_ADS_RENDERED_SEED_SNAPSHOT_H
#include "ads_dual_basis_snapshot.h"
#include "rendered_world_snapshot.h"
enum { ARS_MAX_READS=RW_MAX_READS+12, ARS_MAX_BYTES=RW_MAX_BYTES+528 };
enum { ARS_ARGUMENT,ARS_BEFORE,ARS_RENDER,ARS_AFTER,ARS_CHANGED,ARS_OK };
typedef struct AdsRenderedSeedSnapshot {
    AdsDualBasisSnapshot basis;RenderedWorldSnapshot rendered;unsigned valid;
} AdsRenderedSeedSnapshot;
typedef struct ArsResult {unsigned calls,bytes,stage,detail;} ArsResult;
typedef struct ArsWork {const RwIo* raw;ArsResult* result;} ArsWork;
static inline int ars_read(void* user,uint64_t at,void* out,unsigned bytes)
{
    ArsWork* w=user;ArsResult* r=w->result;
    if(r->calls>=ARS_MAX_READS || r->bytes>ARS_MAX_BYTES || bytes>ARS_MAX_BYTES-r->bytes)return 0;
    ++r->calls;r->bytes+=bytes;
    return w->raw->read(w->raw->user,at,out,bytes);
}
static inline int ars_basis_equal(const AdsDualBasisSnapshot* a,const AdsDualBasisSnapshot* b)
{
    return a->recipient==b->recipient && !memcmp(a->controller_cache,b->controller_cache,64) &&
        !memcmp(a->basis_cache,b->basis_cache,64);
}
/* No request argument: intended only BEFORE scoped construction. Returned valid
 * means payload coherence; outer journal must still accept its closing proof.
 */
static inline int ads_rendered_seed_snapshot(const RwIo* raw,unsigned authorized,
    uint64_t exe,uint64_t controller,AdsRenderedSeedSnapshot* out,ArsResult* result)
{
    ArsWork w;AdsEntryReadIo io;RwIo world_io;AdsEntryReadResult pr;
    AdsDualBasisSnapshot first={0},last={0};RenderedWorldSnapshot rendered={0};RwBudget br;
    if(out)memset(out,0,sizeof(*out));if(!result)return 0;
    *result=(ArsResult){0};
    if(!out || authorized!=1 || !raw || !raw->read || !rw_pointer(exe,0x1a10210) ||
        !rw_pointer(controller,0x8c))return 0;
    w=(ArsWork){raw,result};io=(AdsEntryReadIo){&w,ars_read};world_io=(RwIo){&w,ars_read};
    result->stage=ARS_BEFORE;
    if(!ads_dual_basis_snapshot(&io,1,controller,0,&first,&pr)){result->detail=pr.reason;return 0;}
    result->stage=ARS_RENDER;
    if(!rendered_world_snapshot(&world_io,1,exe,&rendered,&br)){result->detail=br.reason;return 0;}
    result->stage=ARS_AFTER;
    if(!ads_dual_basis_snapshot(&io,1,controller,0,&last,&pr)){result->detail=pr.reason;return 0;}
    result->stage=ARS_CHANGED;
    if(!ars_basis_equal(&first,&last))return 0;
    out->basis=first;out->rendered=rendered;out->valid=1;result->stage=ARS_OK;
    return 1;
}
#endif
