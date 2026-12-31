/* Finite read-only request correlation. Native forwarding is the wrapper's job. */
#ifndef USS_ADS_CORRELATED_JOURNAL_H
#define USS_ADS_CORRELATED_JOURNAL_H
#include "ads_creation_trace_reader.h"
#include "ads_dual_basis_snapshot.h"
enum { DCR_DISPATCH=1,DCR_CONSUMER=2,DCR_ORDINARY=4,DCR_SCOPED=6,
       DCR_EVENTS=5,DCR_DEPTH=4,DCR_CONTEXT_READS=192,DCR_CONTEXT_BYTES=4096,
       DCR_EDGE_READS=404,DCR_EDGE_BYTES=8616 };
enum { DCR_PENDING,DCR_RETURNED,DCR_APPENDED,DCR_NO_APPEND,DCR_READ_REFUSED,
       DCR_CONTEXT_LOST,DCR_QUEUE_CHANGED,DCR_REQUEST_LOST,DCR_TIMELINE_LOST,
       DCR_EXPIRED,DCR_STOPPED,DCR_PAYLOAD_CHANGED };
typedef struct DcrWork DcrWork;
typedef struct DcrIo {
    void* user;uint64_t game;
    int (*read)(void*,uint64_t,void*,unsigned);
    int (*current)(void*,DcrWork*,ActIdentity*);
    uint64_t immediate_caller,nested_caller; /* Qualified call-site identities. */
} DcrIo;
struct DcrWork {const DcrIo* io;unsigned calls,bytes,failed,in_context,context_calls,context_bytes;};
typedef struct DcrCall {
    ActIdentity identity;
    uint64_t caller,request; /* request is the FULL incoming RDX for consumer. */
    uint32_t kind,scalar_bits,member_argument; /* scalar copied at ENTRY only. */
} DcrCall;
typedef struct DcrEdge {ActQueue queue;AdsDualBasisSnapshot payload;unsigned calls,bytes;} DcrEdge;
typedef struct DcrEvent {
    DcrCall call;DcrEdge before,after;
    uint64_t token,parent,entered,returned,entry_order,return_order;
    unsigned outcome;
} DcrEvent;
typedef struct DcrJournal {
    DcrIo io;ActIdentity expected;uint64_t deadline,last_time,serial,order;
    unsigned attempted,armed,count,depth,stack[DCR_DEPTH],constructors,consumers,dispatches,reason;
    unsigned anchored,slot,tail,immediate_done,ignored_consumers;
    uint64_t request,append_token; /* Correlation tokens, NOT native allocation generations. */
    DcrEvent events[DCR_EVENTS];
} DcrJournal;
static inline int dcr_read(void* user,uint64_t at,void* out,unsigned bytes)
{
    DcrWork* w=user;
    if(!w || !w->io || !w->io->read || w->failed || !out || !ads_entry_address(at,bytes) ||
       w->calls>=DCR_EDGE_READS || bytes>DCR_EDGE_BYTES-w->bytes ||
       (w->in_context && (w->context_calls>=DCR_CONTEXT_READS || bytes>DCR_CONTEXT_BYTES-w->context_bytes))){if(w)w->failed=1;return 0;}
    ++w->calls;w->bytes+=bytes;
    if(w->in_context){++w->context_calls;w->context_bytes+=bytes;}
    if(!w->io->read(w->io->user,at,out,bytes)){w->failed=1;return 0;}return 1;
}
static inline int dcr_context(DcrWork* w,const ActIdentity* expected)
{
    ActIdentity got={0};int ok;w->in_context=1;w->context_calls=w->context_bytes=0;
    ok=w->io->current(w->io->user,w,&got);w->in_context=0;
    return ok && !w->failed && act_same(&got,expected);
}
static inline void dcr_stop(DcrJournal* j,unsigned reason)
{
    unsigned i;if(!j)return;j->armed=0;j->reason=reason;
    for(i=0;i<j->depth;++i){DcrEvent* e=&j->events[j->stack[i]];e->outcome=reason;e->returned=0;e->return_order=0;}
    j->depth=0;
}
static inline int dcr_arm(DcrJournal* j,const DcrIo* io,const ActIdentity* id,uint64_t now)
{
    if(!j || j->attempted)return 0;j->attempted=1;
    if(!io || !io->read || !io->current || !act_address(io->game,1) ||
       !ads_entry_address(io->immediate_caller,1) || !ads_entry_address(io->nested_caller,1) || io->immediate_caller==io->nested_caller ||
       !act_identity_valid(id) || !ads_entry_address(id->controller,0x2000) || now>UINT64_MAX-3000)return 0;
    j->io=*io;j->expected=*id;j->deadline=now+3000;j->last_time=now;j->armed=1;return 1;
}
static inline int dcr_prefix(const ActQueue* q,const ActIdentity* id)
{
    uint16_t kind;memcpy(&kind,q->prefix,2);
    return act_queue_valid(q) && kind==ACT_SCOPED && act_u32(q->prefix+4)==id->actor && act_u32(q->prefix+8)==id->member;
}
static inline int dcr_active(const ActQueue* q,unsigned slot)
{return (slot+32-q->head)%32 < (q->tail+32-q->head)%32;}
static inline int dcr_same_queue(const ActQueue* a,const ActQueue* b)
{return a->head==b->head && a->tail==b->tail && a->inspected_slot==b->inspected_slot && !memcmp(a->prefix,b->prefix,16);}
static inline int dcr_capture(DcrJournal* j,DcrEvent* e,unsigned post)
{
    DcrWork w={0};DcrEdge value={0};ActQueue end={0};ActQueueIo qi;ActReadResult qr;
    AdsEntryReadIo pi;AdsEntryReadResult pr;uint64_t request=0;unsigned slot=UINT32_MAX,why=DCR_READ_REFUSED;
    w.io=&j->io;
    if(!dcr_context(&w,&j->expected)){why=DCR_CONTEXT_LOST;goto refused;}
    if(e->call.kind==DCR_ORDINARY || e->call.kind==DCR_SCOPED){
        if(post)slot=e->before.queue.tail;
    }else slot=j->slot;
    qi=(ActQueueIo){&w,j->io.game,dcr_read};
    if(!act_read_queue(&qi,j->expected.controller,slot,&value.queue,&qr))goto refused;
    if(e->call.kind==DCR_ORDINARY && post){
        uint16_t type;memcpy(&type,value.queue.prefix,2);
        if((value.queue.tail+32-e->before.queue.tail)%32!=1 || type!=ACT_ORDINARY ||
           act_u32(value.queue.prefix+4)!=j->expected.actor || !dcr_active(&value.queue,e->before.queue.tail)){
            why=DCR_NO_APPEND;goto refused;
        }
    }
    if(e->call.kind==DCR_SCOPED && post){
        if((value.queue.tail+32-e->before.queue.tail)%32!=1 || !dcr_prefix(&value.queue,&j->expected) ||
           !dcr_active(&value.queue,e->before.queue.tail)){why=DCR_NO_APPEND;goto refused;}
        request=j->expected.controller+0x200+(uint64_t)e->before.queue.tail*0xe8;
    }else if(e->call.kind==DCR_CONSUMER || e->call.kind==DCR_DISPATCH){
        if(!j->anchored || value.queue.tail!=j->tail || !dcr_prefix(&value.queue,&j->expected) ||
           !dcr_active(&value.queue,j->slot)){why=DCR_REQUEST_LOST;goto refused;}
        request=j->request;
    }
    pi=(AdsEntryReadIo){&w,dcr_read};
    if(!ads_dual_basis_snapshot(&pi,1,j->expected.controller,request,&value.payload,&pr)){why=pr.reason==ADS_ENTRY_CHANGED?DCR_PAYLOAD_CHANGED:DCR_READ_REFUSED;goto refused;}
    if(!act_read_queue(&qi,j->expected.controller,value.queue.inspected_slot,&end,&qr))goto refused;
    if(!dcr_same_queue(&value.queue,&end)){why=DCR_QUEUE_CHANGED;goto refused;}
    if(!dcr_context(&w,&j->expected)){why=DCR_CONTEXT_LOST;goto refused;}
    value.calls=w.calls;value.bytes=w.bytes;
    if(post)e->after=value;else e->before=value;
    return 1;
refused:
    memset(&value,0,sizeof value);value.calls=w.calls;value.bytes=w.bytes;
    if(post)e->after=value;else e->before=value;
    e->outcome=why;return 0;
}
/* Always forward the original independently of this returned recording token. */
static inline uint64_t dcr_begin(DcrJournal* j,const DcrCall* call,uint64_t now)
{
    DcrEvent* e;unsigned constructor;
    if(!j || !call || call->identity.thread!=j->expected.thread || !j->armed)return 0;
    if(now>=j->deadline || now<j->last_time){dcr_stop(j,DCR_EXPIRED);return 0;}
    if(!act_same(&call->identity,&j->expected) || !call->caller){dcr_stop(j,DCR_CONTEXT_LOST);return 0;}
    constructor=call->kind==DCR_ORDINARY || call->kind==DCR_SCOPED;
    if(constructor){
        if(j->anchored || j->depth){dcr_stop(j,DCR_TIMELINE_LOST);return 0;}
        if(j->constructors>=2)return 0;
        if(call->kind==DCR_SCOPED && call->member_argument!=j->expected.member)return 0;
    }else if(call->kind==DCR_CONSUMER){
        if(!j->anchored)return 0;
        /* Other native requests may be processed before ours. Skip their calls;
         * they are not proof that this exact anchored request was retired. */
        if(call->request!=j->request){if(j->ignored_consumers<UINT32_MAX)++j->ignored_consumers;return 0;}
        if(j->consumers>=2){dcr_stop(j,DCR_REQUEST_LOST);return 0;}
        if(call->caller==j->io.immediate_caller){
            if(j->depth || j->consumers || call->scalar_bits){dcr_stop(j,DCR_TIMELINE_LOST);return 0;}
        }else if(call->caller==j->io.nested_caller){
            if(j->depth!=1 || j->events[j->stack[0]].call.kind!=DCR_DISPATCH || !j->immediate_done || j->consumers!=1){dcr_stop(j,DCR_TIMELINE_LOST);return 0;}
        }else{dcr_stop(j,DCR_TIMELINE_LOST);return 0;}
    }else if(call->kind==DCR_DISPATCH){
        if(!j->anchored || !j->immediate_done || j->depth || j->dispatches)return 0;
    }else return 0;
    if(j->count>=DCR_EVENTS || j->depth>=DCR_DEPTH)return 0;
    e=&j->events[j->count];memset(e,0,sizeof *e);e->call=*call;e->token=++j->serial;
    e->entered=now;e->entry_order=++j->order;
    if(j->depth)e->parent=j->events[j->stack[j->depth-1]].token;
    j->stack[j->depth++]=j->count++;j->last_time=now;
    if(constructor)++j->constructors;else if(call->kind==DCR_CONSUMER)++j->consumers;else ++j->dispatches;
    if(!dcr_capture(j,e,0)){dcr_stop(j,e->outcome);return 0;}return e->token;
}
static inline int dcr_finish(DcrJournal* j,uint64_t token,uint32_t thread,uint64_t now)
{
    DcrEvent* e;
    if(!j || thread!=j->expected.thread || !token || !j->depth)return 0;
    e=&j->events[j->stack[j->depth-1]];if(e->token!=token)return 0;
    if(now>=j->deadline || now<j->last_time){dcr_stop(j,DCR_EXPIRED);return 0;}
    if(!dcr_capture(j,e,1)){dcr_stop(j,e->outcome);return 0;}
    e->outcome=DCR_RETURNED;
    if(e->call.kind==DCR_SCOPED){
        j->slot=e->before.queue.tail;j->tail=e->after.queue.tail;
        j->request=j->expected.controller+0x200+(uint64_t)j->slot*0xe8;
        j->append_token=e->token;j->anchored=1;e->outcome=DCR_APPENDED;
    }else if(e->call.kind==DCR_ORDINARY){
        if((e->after.queue.tail+32-e->before.queue.tail)%32!=1){dcr_stop(j,DCR_NO_APPEND);return 0;}
        e->outcome=DCR_APPENDED;
    }else if(e->call.kind==DCR_CONSUMER && e->call.caller==j->io.immediate_caller)j->immediate_done=1;
    e->returned=now;e->return_order=++j->order;j->last_time=now;--j->depth;
    if(j->count==DCR_EVENTS && !j->depth)j->armed=0;
    return 1;
}
static inline int dcr_expire(DcrJournal* j,uint32_t thread,uint64_t now)
{if(!j || thread!=j->expected.thread || !j->armed || now<j->deadline)return 0;dcr_stop(j,DCR_EXPIRED);return 1;}
#endif
