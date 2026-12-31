/* Bounded queue snapshots and journal adapter. No hooks, logging or native calls. */
#ifndef USS_ADS_CREATION_TRACE_READER_H
#define USS_ADS_CREATION_TRACE_READER_H
#include "ads_creation_trace.h"
typedef struct ActQueueIo {
 void* user;uint64_t game;
 int (*read)(void*,uint64_t,void*,unsigned);
} ActQueueIo;
typedef struct ActReadResult {unsigned calls,bytes;const char* reason;} ActReadResult;
static inline int act_address(uint64_t at,unsigned bytes)
{return bytes&&bytes<=64&&at>=65536&&at<=UINT64_C(0x7fffffffffff)-bytes;}
static inline int act_read(const ActQueueIo* io,ActReadResult* result,uint64_t at,void* out,unsigned bytes)
{
 if(!io||!io->read||!result||!act_address(at,bytes)||result->calls>=6||bytes>64-result->bytes){if(result)result->reason="READ_BOUNDS";return 0;}
 ++result->calls;result->bytes+=bytes;
 if(!io->read(io->user,at,out,bytes)){result->reason="READ_UNAVAILABLE";return 0;}return 1;
}
/* UINT32_MAX selects the entry tail; return snapshots inspect THAT same slot.
 * Identity/mission/thread/registration admission belongs to the outer adapter.
 * Stable metadata is not a globally atomic snapshot or native execution trace. */
static inline int act_read_queue(const ActQueueIo* io,uint64_t controller,unsigned slot,ActQueue* out,ActReadResult* result)
{
 uint64_t root=0,again=0;uint32_t pair[2],check[2];unsigned char prefix[16];ActQueue value={0};
 if(!out||!result)return 0;
 memset(out,0,sizeof(*out));memset(result,0,sizeof(*result));result->reason="ARGUMENT";
 if(!io||!act_address(io->game,1)||io->game>UINT64_C(0x7fffffffffff)-0x346d568u||!act_address(controller,64)||controller>UINT64_C(0x7fffffffffff)-0x2000u)return 0;
 result->reason="CONTROLLER_ROOT";
 if(!act_read(io,result,io->game+0x346d560,&root,8)||root!=controller)return 0;
 if(!act_read(io,result,controller+0x1f8,pair,8))return 0;
 result->reason="QUEUE_INDEX";
 if(pair[0]>=32||pair[1]>=32)return 0;
 if(slot==UINT32_MAX)slot=pair[1];if(slot>=32)return 0;
 if(!act_read(io,result,controller+0x200+(uint64_t)slot*0xe8,value.prefix,16)||
    !act_read(io,result,controller+0x1f8,check,8))return 0;
 result->reason="QUEUE_CHANGED";if(memcmp(pair,check,8))return 0;
 if(!act_read(io,result,controller+0x200+(uint64_t)slot*0xe8,prefix,16))return 0;
 result->reason="PREFIX_CHANGED";if(memcmp(value.prefix,prefix,16))return 0;
 if(!act_read(io,result,io->game+0x346d560,&again,8))return 0;
 result->reason="ROOT_CHANGED";if(again!=root)return 0;
 value.head=pair[0];value.tail=pair[1];value.inspected_slot=slot;value.valid=1;*out=value;result->reason="OK";return 1;
}
typedef struct ActAdapter {
 ActTrace trace;ActQueueIo io;
 struct {ActReadResult before,after;} reads[ACT_EVENTS];
} ActAdapter;
/* Call identity must come from a separately admitted, current game-thread scope.
 * Always forward the original once regardless of returned observation token. */
static inline uint64_t act_adapter_pre(ActAdapter* a,const ActCall* call,uint64_t now)
{
 ActQueue before={0};unsigned index;
 if(!a||!act_wants(&a->trace,call,now))return 0;
 index=a->trace.count;
 (void)act_read_queue(&a->io,call->identity.controller,UINT32_MAX,&before,&a->reads[index].before);
 return act_begin(&a->trace,call,now,&before);
}
static inline int act_adapter_post(ActAdapter* a,uint64_t token,const ActIdentity* current,uint64_t now)
{
 ActQueue after={0};ActEvent* event;unsigned index;
 if(!a||!a->trace.busy||a->trace.count>=ACT_EVENTS)return 0;
 index=a->trace.count;event=&a->trace.events[index];if(event->token!=token)return 0;
 if(act_same(current,&a->trace.expected)&&event->before.valid&&!event->nested)
  (void)act_read_queue(&a->io,current->controller,event->before.tail,&after,&a->reads[index].after);
 return act_finish(&a->trace,token,current,now,&after);
}
#endif
