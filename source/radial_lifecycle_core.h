/* Private capture-only core. No SDK hooks, UI operations, original calls or input. */
#ifndef RADIAL_LIFECYCLE_CORE_H
#define RADIAL_LIFECYCLE_CORE_H
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

enum {RLO_INIT,RLO_ATTACH,RLO_UPDATE,RLO_RETIRE,RLO_KINDS};
enum {RLO_PRE,RLO_POST};
enum {RLO_NONE,RLO_READY,RLO_UNMATCHED,RLO_EXPIRED,RLO_READ_FAIL,RLO_IDENTITY,
      RLO_OVERLAP,RLO_CONTENTION,RLO_SESSION_END,RLO_ABORTED,RLO_BUDGET};
enum {RLO_EMPTY,RLO_INITIALIZED,RLO_ATTACHED,RLO_RETIRING,RLO_DEAD};
static const unsigned rlo_pair_caps[4]={2,2,8,2};
static const uint32_t rlo_callers[4]={0x12E9FC1,0x12E9FD0,0x12EC148,0x12EA8B3};

typedef struct RloFrame {
 uint64_t rcx,rdx,r8,r9,caller_sp,now_ms,update;
 uint32_t caller_rva,thread;
} RloFrame;
typedef struct RloRow {
 uint64_t seq,invocation,epoch,incarnation,now_ms,rcx,rdx,r8,r9,caller_sp;
 uint64_t child,parent,context,parent_context;
 uint32_t thread,caller_rva,kind,phase,depth,status,flags,read_mask;
 uint64_t head,next;
} RloRow;
_Static_assert(sizeof(RloRow)==160,"planned event ceiling");
typedef struct RloMeta {uint64_t seq,invocation;uint32_t kind,reason,thread,detail;} RloMeta;
_Static_assert(sizeof(RloMeta)==32,"planned metadata ceiling");
typedef int (*RloRead)(void*,uintptr_t,void*,size_t);
typedef struct RloServices {void* user;RloRead read;} RloServices;
typedef struct RloBinding {uint64_t epoch,run_nonce,start_ms,start_update;unsigned current_run_verified;} RloBinding;
typedef struct RloScope {
 volatile LONG finished;
 unsigned kind,pre_row,post_row;
 uint64_t id,epoch,child;
 RloFrame frame;
} RloScope;
typedef struct RloCore {
 volatile LONG published,writer,reason,inflight,active_updates;
 volatile LONG64 epoch;
 RloServices io;RloBinding binding;
 unsigned pairs[4],reserved,meta_used,reads,bytes,failures,state,normal_pairs;
 uint64_t sequence,incarnation,child,parent,context,capture_serial;
 uint32_t native_thread;
 RloScope scopes[14];RloRow rows[28];RloMeta meta[64];
} RloCore;

/* Same nonblocking Interlocked publication/writer discipline as the existing
 * observer. A guard never surrounds original execution and never holds a parent. */
static void rlo_end(RloCore* s,unsigned reason){
 InterlockedExchange(&s->published,0);
 InterlockedCompareExchange(&s->reason,(LONG)reason,0);
}
static int rlo_lock(RloCore* s){return InterlockedCompareExchange(&s->writer,1,0)==0;}
static void rlo_unlock(RloCore* s){InterlockedExchange(&s->writer,0);}
static void rlo_meta(RloCore* s,unsigned kind,unsigned reason,const RloFrame* f,unsigned detail){
 if(s->meta_used<64){RloMeta* m=&s->meta[s->meta_used++];
  m->seq=++s->sequence;m->invocation=0;m->kind=kind;m->reason=reason;
  m->thread=f?f->thread:0;m->detail=detail;}
}
static int rlo_ptr(uint64_t p,size_t extent){return p && !(p&7) && p<=0x00007fffffff0000ull-extent;}
static int rlo_read(RloCore* s,uint64_t at,void* out,size_t n){
 int result=1;
 if(!InterlockedCompareExchange(&s->published,0,0))return 0;
 if(s->reads>=48 || n>528-s->bytes){rlo_end(s,RLO_BUDGET);return 0;}
 ++s->reads;s->bytes+=(unsigned)n;
 __try{result=s->io.read(s->io.user,(uintptr_t)at,out,n);}
 __except(EXCEPTION_EXECUTE_HANDLER){result=1;}
 if(result){++s->failures;rlo_end(s,RLO_READ_FAIL);return 0;}return 1;
}
static int rlo_expired(RloCore* s,const RloFrame* f){
 return f->now_ms<s->binding.start_ms || f->update<s->binding.start_update ||
  f->now_ms-s->binding.start_ms>=120000 || f->update-s->binding.start_update>=36000;
}
static int rlo_begin(RloCore* s,const RloServices* io,const RloBinding* b){
 if(!s||!io||!io->read||!b||!b->epoch||!b->run_nonce||!b->current_run_verified)return 0;
 if(InterlockedCompareExchange(&s->published,0,0)||InterlockedCompareExchange(&s->inflight,0,0)||!rlo_lock(s))return 0;
 /* Called only after the previous resident protocol is drained. No callback may
  * clear storage; the host supplies real current-run identity, not this boolean. */
 if(b->run_nonce==s->binding.run_nonce){rlo_unlock(s);return 0;}
 if(s->capture_serial>=0x00ffffffffffffffull){rlo_unlock(s);return 0;}
 ++s->capture_serial;s->native_thread=0;
 memset(s->pairs,0,sizeof(s->pairs));memset(s->scopes,0,sizeof(s->scopes));
 memset(s->rows,0,sizeof(s->rows));memset(s->meta,0,sizeof(s->meta));
 s->io=*io;s->binding=*b;s->reserved=s->meta_used=s->reads=s->bytes=s->failures=s->normal_pairs=0;
 s->state=RLO_EMPTY;s->sequence=s->incarnation=s->child=s->parent=s->context=0;
 InterlockedExchange(&s->reason,0);InterlockedExchange(&s->active_updates,0);
 InterlockedExchange64(&s->epoch,(LONG64)b->epoch);InterlockedExchange(&s->published,1);rlo_unlock(s);return 1;
}
static void rlo_row(RloCore* s,RloRow* r,unsigned kind,unsigned phase,const RloFrame* f,uint64_t id,uint64_t child){
 memset(r,0,sizeof(*r));r->seq=++s->sequence;r->invocation=id;r->epoch=s->binding.epoch;
 r->incarnation=s->incarnation;r->now_ms=f->now_ms;r->rcx=f->rcx;r->rdx=f->rdx;r->r8=f->r8;r->r9=f->r9;
 r->caller_sp=f->caller_sp;r->thread=f->thread;r->depth=1;r->caller_rva=f->caller_rva;r->kind=kind;r->phase=phase;r->child=child;
}
static int rlo_sample(RloCore* s,RloRow* r,unsigned kind,unsigned phase,uint64_t child,uint64_t parent){
 unsigned char v[32];uint32_t flags=0;
 if((kind==RLO_INIT&&phase==RLO_PRE)
#ifndef RLO_TEST_POST_RETIRE_READ
 ||(kind==RLO_RETIRE&&phase==RLO_POST)
#endif
 )return 1;
 if(kind==RLO_INIT){
  if(!rlo_read(s,child,&flags,4)||!rlo_read(s,child+0xE0,v,32))return 0;
  memcpy(&r->head,v,8);memcpy(&r->next,v+8,8);memcpy(&r->parent,v+16,8);memcpy(&r->context,v+24,8);
 }else if(kind==RLO_ATTACH){
  if(!rlo_read(s,child+0xF0,v,16))return 0;
  memcpy(&r->parent,v,8);memcpy(&r->context,v+8,8);
  if(!rlo_read(s,parent+0xF8,&r->parent_context,8))return 0;
 }else{
  if(!rlo_read(s,child,&flags,4)||!rlo_read(s,child+0xF0,v,16))return 0;
  memcpy(&r->parent,v,8);memcpy(&r->context,v+8,8);
 }
 r->flags=flags;r->read_mask=3;return 1;
}
/* Return is a bounded resident scope index, not an object authority. The native
 * adapter must retain it only for this invocation and forward original once. */
static uint64_t rlo_pre(RloCore* s,unsigned kind,const RloFrame* f){
 unsigned slot,pre;uint64_t child,id;RloScope* q;RloRow scratch;
 if(!s||!f||kind>=RLO_KINDS||f->caller_rva!=rlo_callers[kind]||!InterlockedCompareExchange(&s->published,0,0))return 0;
 if(kind==RLO_INIT && (uint32_t)f->r9!=0)return 0;
 if(!rlo_lock(s)){rlo_end(s,RLO_CONTENTION);return 0;}
 __try{
  if(!InterlockedCompareExchange(&s->published,0,0))__leave;
  if(rlo_expired(s,f)){rlo_meta(s,kind,RLO_EXPIRED,f,0);rlo_end(s,RLO_EXPIRED);__leave;}
  if(s->pairs[kind]>=rlo_pair_caps[kind])__leave;
  child=kind==RLO_ATTACH?f->rdx:f->rcx;
  if(!rlo_ptr(child,0x110)||!f->caller_sp||!f->thread){rlo_meta(s,kind,RLO_IDENTITY,f,1);rlo_end(s,RLO_IDENTITY);__leave;}
  if(kind==RLO_INIT){
   if(s->state!=RLO_EMPTY&&s->state!=RLO_DEAD){rlo_meta(s,kind,RLO_IDENTITY,f,2);rlo_end(s,RLO_IDENTITY);__leave;}
  }else if(child!=s->child || (kind==RLO_ATTACH?(s->state!=RLO_INITIALIZED||!rlo_ptr(f->rcx,0x110)):
            s->state!=RLO_ATTACHED)){
   rlo_meta(s,kind,RLO_UNMATCHED,f,3);rlo_end(s,RLO_UNMATCHED);__leave;
  }
  if(kind!=RLO_INIT&&f->thread!=s->native_thread){
   rlo_meta(s,kind,RLO_IDENTITY,f,6);rlo_end(s,RLO_IDENTITY);__leave;
  }
  if(kind==RLO_RETIRE&&InterlockedCompareExchange(&s->active_updates,0,0)){
   rlo_meta(s,kind,RLO_OVERLAP,f,0);rlo_end(s,RLO_OVERLAP);__leave;
  }
  /* Single active invocation is enough for this first protocol. Detect overlap;
   * never wait, skip original, free objects or defer their pointer use. */
  if(InterlockedCompareExchange(&s->inflight,0,0)){
   rlo_meta(s,kind,RLO_OVERLAP,f,1);rlo_end(s,RLO_OVERLAP);__leave;
  }
  slot=s->reserved/2;pre=s->reserved;id=(s->capture_serial<<8)|((uint64_t)slot+1);
  if(slot>=14){rlo_end(s,RLO_BUDGET);__leave;}
  ++s->pairs[kind];s->reserved+=2;q=&s->scopes[slot];memset(q,0,sizeof(*q));
  q->kind=kind;q->pre_row=pre;q->post_row=pre+1;q->id=id;q->epoch=(uint64_t)InterlockedCompareExchange64(&s->epoch,0,0);q->child=child;q->frame=*f;
  rlo_row(s,&scratch,kind,RLO_PRE,f,id,child);
  if(!rlo_sample(s,&scratch,kind,RLO_PRE,child,f->rcx))__leave;
  if(!InterlockedCompareExchange(&s->published,0,0)||q->epoch!=(uint64_t)InterlockedCompareExchange64(&s->epoch,0,0))__leave;
  if((kind==RLO_UPDATE||kind==RLO_RETIRE)&&((scratch.flags>>18)&15)!=1){rlo_end(s,RLO_IDENTITY);__leave;}
  if(kind!=RLO_INIT && (scratch.context!=s->context || (kind!=RLO_ATTACH && scratch.parent!=s->parent))){
   rlo_meta(s,kind,RLO_IDENTITY,f,4);rlo_end(s,RLO_IDENTITY);__leave;
  }
  if(kind==RLO_INIT)s->child=child;
  if(kind==RLO_ATTACH)s->parent=f->rcx;
  if(kind==RLO_RETIRE)s->state=RLO_RETIRING;
  scratch.status=RLO_READY;s->rows[pre]=scratch;
  InterlockedIncrement(&s->inflight);if(kind==RLO_UPDATE)InterlockedIncrement(&s->active_updates);
  return id;
 }__finally{rlo_unlock(s);}
 return 0;
}
static void rlo_post(RloCore* s,uint64_t token,const RloFrame* f,int normal_return){
 RloScope* q;RloRow scratch;unsigned kind=0,consumed=0;uint64_t slot=token&255;
 if(!s||!f||!slot||slot>14)return;
 if(!rlo_lock(s)){rlo_end(s,RLO_CONTENTION);return;}
 __try{
  q=&s->scopes[slot-1];
  if(q->id!=token||InterlockedCompareExchange(&q->finished,1,0))__leave;
  consumed=1;kind=q->kind;
  #ifndef RLO_TEST_IGNORE_NORMAL_RETURN
  if(!normal_return){rlo_meta(s,kind,RLO_ABORTED,f,0);rlo_end(s,RLO_ABORTED);__leave;}
#else
  (void)normal_return;

#endif
  if(!InterlockedCompareExchange(&s->published,0,0)||q->epoch!=(uint64_t)InterlockedCompareExchange64(&s->epoch,0,0))__leave;
  if(f->thread!=q->frame.thread||f->caller_sp!=q->frame.caller_sp||f->caller_rva!=q->frame.caller_rva){
   rlo_meta(s,kind,RLO_UNMATCHED,f,5);rlo_end(s,RLO_UNMATCHED);__leave;}
  if(rlo_expired(s,f)){rlo_meta(s,kind,RLO_EXPIRED,f,0);rlo_end(s,RLO_EXPIRED);__leave;}
  rlo_row(s,&scratch,kind,RLO_POST,f,token,q->child);
  if(!rlo_sample(s,&scratch,kind,RLO_POST,q->child,s->parent))__leave;
  if(!InterlockedCompareExchange(&s->published,0,0)||q->epoch!=(uint64_t)InterlockedCompareExchange64(&s->epoch,0,0))__leave;
  if(kind==RLO_INIT){
   if(((scratch.flags>>18)&15)!=1||!scratch.context||scratch.parent){rlo_end(s,RLO_IDENTITY);__leave;}
   s->context=scratch.context;s->native_thread=f->thread;s->state=RLO_INITIALIZED;
  }else if(kind==RLO_ATTACH){
   if(scratch.parent!=s->parent||scratch.context!=s->context||scratch.parent_context!=s->rows[q->pre_row].parent_context){rlo_end(s,RLO_IDENTITY);__leave;}
   s->state=RLO_ATTACHED;++s->incarnation;scratch.incarnation=s->incarnation;
  }else if(kind==RLO_UPDATE){
   if(scratch.parent!=s->parent||scratch.context!=s->context||((scratch.flags>>18)&15)!=1){rlo_end(s,RLO_IDENTITY);__leave;}
  }else{
   /* No retired-object reads: copied metadata only. */
   scratch.parent=s->parent;scratch.context=s->context;s->state=RLO_DEAD;s->child=s->parent=s->context=0;
  }
  scratch.status=RLO_READY;s->rows[q->post_row]=scratch;++s->normal_pairs;
 }__finally{rlo_unlock(s);}
 if(consumed){if(kind==RLO_UPDATE)InterlockedDecrement(&s->active_updates);InterlockedDecrement(&s->inflight);}
}
static void rlo_tick(RloCore* s,uint64_t epoch,uint64_t now,uint64_t update){
 RloFrame f;
 if(!InterlockedCompareExchange(&s->published,0,0))return;
 if(!rlo_lock(s)){rlo_end(s,RLO_CONTENTION);return;}
 memset(&f,0,sizeof(f));f.now_ms=now;f.update=update;
 if(epoch!=s->binding.epoch)rlo_end(s,RLO_SESSION_END);
 else if(rlo_expired(s,&f))rlo_end(s,RLO_EXPIRED);
 rlo_unlock(s);
}
static int rlo_export_ready(const RloCore* s){
 return !InterlockedCompareExchange((volatile LONG*)&s->published,0,0)&&
  !InterlockedCompareExchange((volatile LONG*)&s->writer,0,0)&&!InterlockedCompareExchange((volatile LONG*)&s->inflight,0,0);
}
/* Export only copied evidence after observer drain, never a native pointer job.
 * The caller's existing journal owns persistence; no new logging platform. */
static int rlo_copy_capture(RloCore* s,void* output,size_t capacity,size_t* used,unsigned* row_count,unsigned* meta_count){
 unsigned i,rows=0;size_t need,at=0;
 if(!s||!output||!used||!row_count||!meta_count)return 0;
 *used=0;*row_count=*meta_count=0;
 if(!rlo_export_ready(s)||!rlo_lock(s))return 0;
 if(InterlockedCompareExchange(&s->published,0,0)||InterlockedCompareExchange(&s->inflight,0,0)){rlo_unlock(s);return 0;}
 for(i=0;i<s->reserved;++i)rows+=s->rows[i].status==RLO_READY;
 need=(size_t)rows*sizeof(RloRow)+(size_t)s->meta_used*sizeof(RloMeta);
 if(need>6528||need>capacity){rlo_unlock(s);return 0;}
 for(i=0;i<s->reserved;++i)if(s->rows[i].status==RLO_READY){memcpy((unsigned char*)output+at,&s->rows[i],sizeof(RloRow));at+=sizeof(RloRow);}
 memcpy((unsigned char*)output+at,s->meta,(size_t)s->meta_used*sizeof(RloMeta));
 *used=need;*row_count=rows;*meta_count=s->meta_used;rlo_unlock(s);return 1;
}


#endif