/* Combined scoped-entry diagnostic data. No native calls or game changes. */
#ifndef EIF_ADS_VIEW_CALIBRATION_SNAPSHOT_H
#define EIF_ADS_VIEW_CALIBRATION_SNAPSHOT_H
#include "ads_rendered_seed_snapshot.h"
#include "ads_context_row_snapshot.h"
enum { AVC_READS=ARS_MAX_READS+ACR_MAX_READS,AVC_BYTES=ARS_MAX_BYTES+ACR_MAX_BYTES };
enum { AVC_ARGUMENT,AVC_BEFORE,AVC_WORLD,AVC_CONTEXT,AVC_AFTER,AVC_CHANGED,AVC_OK };
typedef struct AdsViewCalibration {
    AdsDualBasisSnapshot basis;RenderedWorldSnapshot rendered;AdsContextRow context;
    uint64_t manager;unsigned valid;
} AdsViewCalibration;
typedef struct AvcResult {unsigned calls,bytes,stage,detail,root_changed;} AvcResult;
typedef struct AvcWork {const RwIo* raw;AvcResult* result;uint64_t root_cell,manager;unsigned seen;} AvcWork;
static inline int avc_read(void* user,uint64_t at,void* out,unsigned bytes)
{
    AvcWork* w=user;AvcResult* r=w->result;
    if(r->calls>=AVC_READS || r->bytes>AVC_BYTES || bytes>AVC_BYTES-r->bytes)return 0;
    ++r->calls;r->bytes+=bytes;
    if(!w->raw->read(w->raw->user,at,out,bytes))return 0;
    if(at==w->root_cell && bytes==8){uint64_t got;memcpy(&got,out,8);
        if(w->seen && got!=w->manager){r->root_changed=1;return 0;}
        w->manager=got;w->seen=1;}
    return 1;
}
/* Valid means payload coherence only. The outer journal must still close its
 * real owner/epoch/thread/module/queue proof; this sample proves none of those. */
static inline int ads_view_calibration_snapshot(const RwIo* raw,unsigned authorized,
    uint64_t exe,uint64_t controller,AdsViewCalibration* out,AvcResult* result)
{
    AvcWork w;AdsEntryReadIo io;RwIo wi;AcrIo ci;AdsEntryReadResult pr;RwBudget wr;AcrBudget cr;
    AdsDualBasisSnapshot first={0},last={0};RenderedWorldSnapshot world={0};AdsContextRow context={0};
    if(out)memset(out,0,sizeof(*out));if(!result)return 0;*result=(AvcResult){0};
    if(!out || authorized!=1 || !raw || !raw->read || !rw_pointer(exe,0x1a10210) || !rw_pointer(controller,0x8c))return 0;
    w=(AvcWork){raw,result,exe+0x1a10208,0,0};io=(AdsEntryReadIo){&w,avc_read};wi=(RwIo){&w,avc_read};ci=(AcrIo){&w,avc_read};
    result->stage=AVC_BEFORE;
    if(!ads_dual_basis_snapshot(&io,1,controller,0,&first,&pr)){result->detail=pr.reason;return 0;}
    result->stage=AVC_WORLD;
    if(!rendered_world_snapshot(&wi,1,exe,&world,&wr)){result->detail=wr.reason;return 0;}
    result->stage=AVC_CONTEXT;
    if(!ads_context_row_snapshot(&ci,1,exe,controller,&context,&cr)){result->detail=cr.reason;return 0;}
    result->stage=AVC_AFTER;
    if(!ads_dual_basis_snapshot(&io,1,controller,0,&last,&pr)){result->detail=pr.reason;return 0;}
    result->stage=AVC_CHANGED;
    if(!ars_basis_equal(&first,&last) || !w.seen || context.manager!=w.manager)return 0;
    out->basis=first;out->rendered=world;out->context=context;out->manager=w.manager;out->valid=1;result->stage=AVC_OK;return 1;
}
#endif
