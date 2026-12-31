/* One scoped-entry auxiliary sample linked to the existing native journal.
 * Diagnostic refusal never invokes, retries, suppresses or stops a native call.
 */
#ifndef EIF_ADS_VIEW_AUXILIARY_H
#define EIF_ADS_VIEW_AUXILIARY_H
#include "ads_correlated_sdk.h"
#include "ads_view_calibration_snapshot.h"
enum { AVX_READS=2*DCR_CONTEXT_READS+12+AVC_READS,
       AVX_BYTES=2*DCR_CONTEXT_BYTES+128+AVC_BYTES };
enum { AVX_NONE,AVX_EVENT,AVX_CONTEXT,AVX_QUEUE,AVX_PAYLOAD,AVX_BASIS,AVX_OK };
typedef struct AdsViewAux {
    unsigned attempted,valid,reason,calls,bytes;uint64_t token;
    AvcResult payload_result;AdsViewCalibration value;
} AdsViewAux;
static inline int ads_view_auxiliary_capture(DcrSdk* adapter,uint64_t token,AdsViewAux* out)
{
    DcrJournal* j;DcrEvent* e;DcrWork pre={0},post={0};ActQueue a={0},b={0};ActQueueIo qi;
    ActReadResult qr;RwIo ri;AdsViewCalibration value={0};unsigned why=AVX_EVENT;
    if(!adapter || !adapter->scope || !out || !adapter->scope->scope.thread_id ||
       adapter->scope->scope.thread_id(adapter->scope->scope.thread_user)!=adapter->scope->record.expected.thread)return 0;
    /* Only the owning thread may touch the journal or mutable output. */
    if(out->attempted)return 0;
    out->attempted=1;out->token=token;j=&adapter->journal;pre.io=post.io=&j->io;
    if(!token || !dcr_sdk_lifetime(adapter) || !j->armed || !j->depth || j->depth>DCR_DEPTH ||
       j->stack[j->depth-1]>=j->count)goto refused;
    e=&j->events[j->stack[j->depth-1]];
    if(e->token!=token || e->call.kind!=DCR_SCOPED || e->outcome!=DCR_PENDING || !e->before.payload.valid)goto refused;
    why=AVX_CONTEXT;if(!dcr_context(&pre,&j->expected))goto refused;
    why=AVX_QUEUE;qi=(ActQueueIo){&pre,j->io.game,dcr_read};
    if(!act_read_queue(&qi,j->expected.controller,e->before.queue.inspected_slot,&a,&qr) ||
       !dcr_same_queue(&a,&e->before.queue))goto refused;
    why=AVX_PAYLOAD;ri=(RwIo){adapter,dcr_sdk_read};
    if(!ads_view_calibration_snapshot(&ri,1,adapter->scope->scope.exe,j->expected.controller,&value,&out->payload_result))goto refused;
    why=AVX_BASIS;if(!ars_basis_equal(&e->before.payload,&value.basis))goto refused;
    why=AVX_QUEUE;qi=(ActQueueIo){&post,j->io.game,dcr_read};
    if(!act_read_queue(&qi,j->expected.controller,a.inspected_slot,&b,&qr) || !dcr_same_queue(&a,&b))goto refused;
    why=AVX_CONTEXT;if(!dcr_context(&post,&j->expected))goto refused;
    out->calls=pre.calls+out->payload_result.calls+post.calls;
    out->bytes=pre.bytes+out->payload_result.bytes+post.bytes;
    out->value=value;out->valid=1;out->reason=AVX_OK;return 1;
refused:
    out->calls=pre.calls+out->payload_result.calls+post.calls;
    out->bytes=pre.bytes+out->payload_result.bytes+post.bytes;
    out->reason=why;return 0;
}
#endif
