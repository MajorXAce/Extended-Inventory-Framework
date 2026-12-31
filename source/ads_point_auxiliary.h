/* Finite arm/immediate-consumer point sample. No native forwarding or hooks here.
 * A refusal is diagnostic only; caller always forwards originals independently. */
#ifndef EIF_ADS_POINT_AUXILIARY_H
#define EIF_ADS_POINT_AUXILIARY_H
#include "ads_correlated_sdk.h"
#include "ads_point_layout_detail.h"
enum { APA_ARM,APA_ENTRY,APA_RETURN,APA_PHASES };
enum { APA_EVENT,APA_CONTEXT,APA_QUEUE,APA_PAYLOAD,APA_OK };
enum { APA_READS=2*DCR_CONTEXT_READS+12+APS_READS,APA_BYTES=2*DCR_CONTEXT_BYTES+128+APS_BYTES };
typedef struct AdsPointAux {unsigned attempted,valid,reason,calls,bytes,phase;uint64_t token;ApsBudget payload_result;AdsPointLayoutDetail layout;AdsPointSnapshot value;} AdsPointAux;
static inline int ads_point_auxiliary_capture(DcrSdk* adapter,unsigned phase,uint64_t token,AdsPointAux* out)
{
 DcrJournal* j;DcrEvent* e=0;const DcrEdge* edge=0;DcrWork pre={0},post={0};ActQueue a={0},b={0};ActQueueIo qi;ActReadResult qr;ApsIo pi;AdsPointSnapshot value={0};uint64_t request=0;unsigned i,slot=UINT32_MAX,why=APA_EVENT;
 if(!adapter||!adapter->scope||!out||!adapter->scope->scope.thread_id||adapter->scope->scope.thread_id(adapter->scope->scope.thread_user)!=adapter->scope->record.expected.thread)return 0;
 /* Touch mutable journal/output only on the admitted owner thread. */
 if(out->attempted)return 0;out->attempted=1;out->phase=phase;out->token=token;j=&adapter->journal;pre.io=post.io=&j->io;
 if(phase>=APA_PHASES||!dcr_sdk_lifetime(adapter)||!j->armed||j->count>DCR_EVENTS)goto refused;
 if(phase==APA_ARM){if(token||j->count||j->depth||j->anchored)goto refused;}
 else{
  if(!token||!j->anchored||!j->request)goto refused;
  for(i=0;i<j->count;++i)if(j->events[i].token==token){e=&j->events[i];break;}
  if(!e||e->call.kind!=DCR_CONSUMER||e->call.caller!=j->io.immediate_caller||e->parent||e->call.request!=j->request)goto refused;
  if(phase==APA_ENTRY){if(!j->depth||j->depth>DCR_DEPTH||j->stack[j->depth-1]>=j->count||&j->events[j->stack[j->depth-1]]!=e||e->outcome!=DCR_PENDING)goto refused;edge=&e->before;}
  else{if(j->depth||e->outcome!=DCR_RETURNED||!j->immediate_done)goto refused;edge=&e->after;}
  if(!edge->payload.valid||!dcr_prefix(&edge->queue,&j->expected))goto refused;slot=edge->queue.inspected_slot;request=j->request;
 }
 why=APA_CONTEXT;if(!dcr_context(&pre,&j->expected))goto refused;
 why=APA_QUEUE;qi=(ActQueueIo){&pre,j->io.game,dcr_read};
 if(!act_read_queue(&qi,j->expected.controller,slot,&a,&qr)||(edge&&!dcr_same_queue(&a,&edge->queue)))goto refused;
 why=APA_PAYLOAD;pi=(ApsIo){adapter,dcr_sdk_read};
 if(!ads_point_capture_detailed(&pi,j->io.game,j->expected.actor,j->expected.member,request,&value,&out->payload_result,&out->layout))goto refused;
 why=APA_QUEUE;qi=(ActQueueIo){&post,j->io.game,dcr_read};
 if(!act_read_queue(&qi,j->expected.controller,a.inspected_slot,&b,&qr)||!dcr_same_queue(&a,&b))goto refused;
 why=APA_CONTEXT;if(!dcr_context(&post,&j->expected))goto refused;
 out->value=value;out->valid=1;out->reason=APA_OK;out->calls=pre.calls+out->payload_result.calls+post.calls;out->bytes=pre.bytes+out->payload_result.bytes+post.bytes;return 1;
refused:out->reason=why;out->calls=pre.calls+out->payload_result.calls+post.calls;out->bytes=pre.bytes+out->payload_result.bytes+post.bytes;return 0;
}
#endif
