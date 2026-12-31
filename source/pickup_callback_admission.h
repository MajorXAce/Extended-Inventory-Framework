/* Owner-local bookkeeping, not native-effect authority. Resident, init once.
 * No wait, inventory/unbounded scan, retry, unchecked reopen or generation mutation. Foreign entries refuse
 * before mutable fields. Ticket storage is owned by the actual C call scope. */
#ifndef EIF_PICKUP_CALLBACK_ADMISSION_H
#define EIF_PICKUP_CALLBACK_ADMISSION_H
#include <windows.h>
#include "native_pickup_invocation_bridge.h"
#include "direct_pickup_call_bridge.h"
#include <string.h>
enum {NPA_CAPACITY=32,NPA_CALLBACK=1,NPA_CONTINUATION=2,NPA_FRAME=3};
enum {NPA_REFUSED=0,NPA_DRAINED=1,NPA_BUSY=2,NPA_UNCERTAIN=3};
typedef struct NpaGuard NpaGuard;
typedef struct NpaTicket {NpaGuard* guard;uint64_t serial;unsigned slot,held;} NpaTicket;
typedef struct NpaFrameRef {NpaGuard* guard;uint64_t serial;unsigned slot;} NpaFrameRef;
typedef struct NpaBorrow {
 const NpaTicket* ticket;uint64_t serial;unsigned kind,used;
 const NpiFrame* frame;NpiFrame original;NpaFrameRef parent;
} NpaBorrow;
struct NpaGuard {unsigned thread,closed,lost;uint64_t epoch,next_serial;NpaBorrow borrows[NPA_CAPACITY];};
static __declspec(thread) NpaFrameRef npa_top;
static inline int npa_owner(const NpaGuard* g){return g&&g->thread&&g->thread==GetCurrentThreadId();}
static inline int npa_init(NpaGuard* g,unsigned thread,uint64_t epoch)
{
 if(!g||!thread||thread!=GetCurrentThreadId()||!epoch||g->thread)return 0;
 memset(g,0,sizeof *g);g->thread=thread;g->epoch=epoch;g->next_serial=1;return 1;
}
static inline int npa_continuation(const NpaGuard* g)
{
 const NpaBorrow* b;
 if(npa_top.guard!=g||npa_top.slot>=NPA_CAPACITY)return 0;
 b=&g->borrows[npa_top.slot];return b->used&&b->kind==NPA_FRAME&&b->serial==npa_top.serial;
}
static inline int npa_frame_matches(const NpaGuard* g,const NpiFrame* frame)
{const NpaBorrow* b;if(!npa_owner(g)||!frame||!npa_continuation(g))return 0;
 b=&g->borrows[npa_top.slot];return b->frame==frame&&!memcmp(&b->original,frame,offsetof(NpiFrame,scope));}
static inline int npa_inner_matches(const NpaGuard* g,const DpPickupCallFrame* frame)
{const NpaBorrow* b;if(!npa_owner(g)||!frame||!npa_continuation(g))return 0;
 b=&g->borrows[npa_top.slot];return (uint32_t)b->original.args[2]==(uint32_t)frame->member&&(uint32_t)b->original.args[3]==(uint32_t)frame->actor;}
static inline int npa_enter(NpaGuard* g,NpaTicket* t,unsigned kind)
{
 unsigned i;
 if(!npa_owner(g)||!t||t->held)return 0;
 if(g->lost||(kind!=NPA_CALLBACK&&kind!=NPA_CONTINUATION&&kind!=NPA_FRAME)||
    (g->closed&&(kind!=NPA_CONTINUATION||!npa_continuation(g))))return 0;
 if(!g->next_serial||g->next_serial==UINT64_MAX){g->lost=g->closed=1;return 0;}
 for(i=0;i<NPA_CAPACITY;++i)if(!g->borrows[i].used)break;
 if(i==NPA_CAPACITY){g->lost=g->closed=1;return 0;} /* retain all existing tickets */
 g->borrows[i]=(NpaBorrow){0};g->borrows[i].used=1;g->borrows[i].ticket=t;
 g->borrows[i].serial=g->next_serial++;g->borrows[i].kind=kind;
 t->guard=g;t->slot=i;t->serial=g->borrows[i].serial;t->held=1;return 1;
}
static inline NpaBorrow* npa_match(NpaTicket* t)
{
 NpaGuard* g;NpaBorrow* b;
 if(!t||!(g=t->guard)||!npa_owner(g)||!t->held||t->slot>=NPA_CAPACITY)return NULL;
 b=&g->borrows[t->slot];return b->used&&b->serial==t->serial&&b->ticket==t?b:NULL;
}
/* Keep cleanup out of line: the optimized SEH path is validated at this boundary. */
static __declspec(noinline) int npa_leave(NpaTicket* t)
{
 NpaBorrow* b=npa_match(t);if(!b||b->kind==NPA_FRAME)return 0;
 b->used=0;t->held=0;return 1;
}
static inline unsigned npa_close(NpaGuard* g)
{
 unsigned i;if(!npa_owner(g))return NPA_REFUSED;g->closed=1;
 if(g->lost)return NPA_UNCERTAIN;
 for(i=0;i<NPA_CAPACITY;++i)if(g->borrows[i].used)return NPA_BUSY;
 return NPA_DRAINED;
}
static inline int npa_frame_enter(NpaGuard* g,const NpiFrame* frame,NpaTicket* t)
{
 NpaBorrow* b;if(!frame||!npa_enter(g,t,NPA_FRAME))return 0;
 b=&g->borrows[t->slot];b->frame=frame;b->original=*frame;b->parent=npa_top;
 npa_top=(NpaFrameRef){g,t->serial,t->slot};return 1;
}
/* completed is produced solely by the wrapper's actual structured lifetime.
 * Abnormal, mismatched or out-of-order exit retains the record and closes. */
static inline int npa_frame_leave(const NpiFrame* frame,NpaTicket* t,unsigned completed)
{
 NpaBorrow* b=npa_match(t);NpaGuard* g;
 if(!b||b->kind!=NPA_FRAME)return 0;g=t->guard;
 if(npa_top.guard!=g||npa_top.serial!=t->serial||npa_top.slot!=t->slot||b->frame!=frame||
    !frame||memcmp(&b->original,frame,offsetof(NpiFrame,scope))){g->lost=g->closed=1;return 0;}
 npa_top=b->parent;
 if(!completed){g->lost=g->closed=1;return 0;}
 b->used=0;t->held=0;return 1;
}
#endif
