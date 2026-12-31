/* Current-presenter metadata admission only. Resident zero-initialized guard, initialized once before publication.
 * One atomic state combines count/closed/generation. No wait, allocation, retry loop or native-ID drain claim.
 * Owner initializes and opens; any thread may withdraw; keep guard/code resident even after readers drain.
 * Caller owns valid lifecycle construction/new identity and all other consumer drains. */
#ifndef EIF_CURRENT_PRESENTER_READERS_H
#define EIF_CURRENT_PRESENTER_READERS_H
#include <windows.h>
#include "member_presentation.h"
#define CPR_COUNT_MASK UINT64_C(0xffff)
#define CPR_CLOSED UINT64_C(0x10000)
#define CPR_BINDING UINT64_C(0x20000)
#define CPR_CANCEL UINT64_C(0x40000)
#define CPR_STEP UINT64_C(0x80000)
#define CPR_GEN_MAX (UINT64_MAX>>19)
enum {CPR_MAX_READERS=64};
typedef struct CurrentPresenterReaders {
 __declspec(align(8)) volatile LONG64 state;volatile LONG terminal;
 unsigned owner_thread;MemberPresentation* lifecycle;uint64_t epoch,registration,incarnation;uint32_t owner,selector;
} CurrentPresenterReaders;
typedef struct CurrentPresenterRead {MemberPresentation* lifecycle;uint64_t generation;unsigned held;} CurrentPresenterRead;
#ifdef CPR_TEST
static void (*cpr_test_after_sample)(uint64_t);
static void (*cpr_test_during_open)(void);
#endif
static inline uint64_t cpr_state(const CurrentPresenterReaders* g){return (uint64_t)InterlockedCompareExchange64((volatile LONG64*)&g->state,0,0);}
static inline void cpr_terminal(CurrentPresenterReaders* g){InterlockedExchange(&g->terminal,1);InterlockedOr64(&g->state,(LONG64)(CPR_CLOSED|CPR_CANCEL));}
static inline int cpr_init(CurrentPresenterReaders* g,unsigned thread){
 if(!g||!thread||thread!=GetCurrentThreadId()||g->owner_thread||cpr_state(g)||g->lifecycle||g->terminal)return 0;
 g->owner_thread=thread;InterlockedExchange64(&g->state,(LONG64)(CPR_CLOSED|CPR_CANCEL));return 1;
}
/* Closing and observing the old reader count are ONE atomic operation; stale open snapshots fail admission CAS. */
static inline int cpr_withdraw(CurrentPresenterReaders* g){uint64_t before;if(!g)return 0;before=(uint64_t)InterlockedOr64(&g->state,(LONG64)(CPR_CLOSED|CPR_CANCEL));return !(before&(CPR_COUNT_MASK|CPR_BINDING));}
static inline int cpr_drained(const CurrentPresenterReaders* g){uint64_t s;if(!g)return 0;s=cpr_state(g);return (s&CPR_CLOSED)&&!(s&(CPR_COUNT_MASK|CPR_BINDING));}
static inline int cpr_bind(CurrentPresenterReaders* g,MemberPresentation* p,unsigned thread,uint64_t epoch,uint64_t registration,int owner_rebind){
 uint64_t old,next,reserved;const InventoryRegistryEntry* entry;MemberPresentation* previous;
 if(!g||thread!=g->owner_thread||thread!=GetCurrentThreadId()||InterlockedCompareExchange(&g->terminal,0,0))return 0;
 old=cpr_state(g);if(!(old&CPR_CLOSED)||(old&(CPR_COUNT_MASK|CPR_BINDING)))return 0;
 if((old>>19)==CPR_GEN_MAX){cpr_terminal(g);return 0;}
 if(!p||!p->session||!p->session->registry||atomic_load(&p->session->shutdown)||!epoch||!registration||p->thread!=thread||p->epoch!=epoch||p->registration!=registration||!p->bound_once||!p->owner||
  atomic_load(&p->blocked)||atomic_load(&p->retired)||p->session->registry->retired||p->session->registry->thread!=thread||p->session->registry->session!=epoch||
  p->handle.session!=epoch||p->handle.incarnation!=p->session->registry->incarnation||p->handle.owner!=p->owner||p->handle.index>=IMR_CAPACITY)return 0;
 entry=&p->session->registry->entries[p->handle.index];if(!entry->used||entry->serial!=p->handle.serial||entry->registration!=registration)return 0;
 /* Per-object registration counters may both be 1. Successor admission uses
  * the stable registry's monotonic full-handle serial, not that local counter.
  * Both presentation objects/session bindings remain resident and immutable. */
 if(owner_rebind){
  if(!g->incarnation||p->handle.incarnation<=g->incarnation||epoch!=g->epoch||
     p->selector!=g->selector||(g->lifecycle&&(p==g->lifecycle||
     atomic_load(&g->lifecycle->ready)||!atomic_load(&g->lifecycle->retired))))return 0;
 }else if(g->epoch&&(epoch!=g->epoch||p->owner!=g->owner||!g->lifecycle||
    p->session!=g->lifecycle->session||p->session->registry!=g->lifecycle->session->registry||
    p->handle.incarnation!=g->incarnation||p->handle.serial<=g->lifecycle->handle.serial))return 0;
 /* Reserve while CLOSED; a concurrent withdraw sets CANCEL even though CLOSED was already set.
  * Failed reservation/commit never exposes partially written binding fields. Owner-only identity is committed last. */
 reserved=(old|CPR_BINDING)&~CPR_CANCEL;
 if((uint64_t)InterlockedCompareExchange64(&g->state,(LONG64)reserved,(LONG64)old)!=old)return 0;
#ifdef CPR_TEST
 if(cpr_test_during_open)cpr_test_during_open();
#endif
 previous=g->lifecycle;g->lifecycle=p;next=((old>>19)+1)*CPR_STEP;
 if(InterlockedCompareExchange(&g->terminal,0,0)||
    (uint64_t)InterlockedCompareExchange64(&g->state,(LONG64)next,(LONG64)reserved)!=reserved){
  g->lifecycle=previous;
  InterlockedAnd64(&g->state,(LONG64)~CPR_BINDING);return 0;
 }
 g->epoch=epoch;g->registration=registration;g->incarnation=p->handle.incarnation;g->owner=p->owner;g->selector=p->selector;
 if(InterlockedCompareExchange(&g->terminal,0,0)){(void)cpr_withdraw(g);return 0;}return 1;
}
static inline int cpr_open(CurrentPresenterReaders* g,MemberPresentation* p,unsigned thread,uint64_t epoch,uint64_t registration)
{return cpr_bind(g,p,thread,epoch,registration,0);}
/* Owner-only after exact owner withdrawal and new coherent owner publication.
 * The caller revokes the old HUD lease first and supplies a separately initialized
 * presentation. Keep the old backing valid through this call. The guard address
 * and atomic admission generation remain resident for the process. */
static inline int cpr_rebind_owner(CurrentPresenterReaders* g,MemberPresentation* p,unsigned thread,uint64_t epoch,uint64_t registration)
{return cpr_bind(g,p,thread,epoch,registration,1);}
#ifdef EIF_SPLIT_RESIDENT_OWNER
/* Detach only the already-retired publication after local admission drains.
 * Keep the guard, generation, selector and terminal bit in resident storage. */
static inline int cpr_detach_retired(CurrentPresenterReaders* g)
{
 if(!g||g->owner_thread!=GetCurrentThreadId()||!cpr_drained(g)||
    InterlockedCompareExchange(&g->terminal,0,0))return 0;
 if(g->lifecycle&&(!atomic_load(&g->lifecycle->retired)||atomic_load(&g->lifecycle->ready)))return 0;
 g->lifecycle=NULL;
 return 1;
}
#endif
static inline int cpr_enter(CurrentPresenterReaders* g,CurrentPresenterRead* read){uint64_t observed,now;
 if(!g||!read)return 0;read->held=0;read->lifecycle=NULL;observed=cpr_state(g);
 if(!(observed>>19)||(observed&CPR_CLOSED)||(observed&CPR_COUNT_MASK)>=CPR_MAX_READERS||InterlockedCompareExchange(&g->terminal,0,0))return 0;
#ifdef CPR_TEST
 if(cpr_test_after_sample)cpr_test_after_sample(observed);
#endif
#ifdef CPR_MUT_STALE_ADMIT
 observed=cpr_state(g);
#endif
#ifndef CPR_MUT_UNCOUNTED
 if((uint64_t)InterlockedCompareExchange64(&g->state,(LONG64)(observed+1),(LONG64)observed)!=observed)return 0;
#endif
 /* Once counted, reopen cannot change the binding. Check closure before reading any member-owned field. */
 now=cpr_state(g);if((now&CPR_CLOSED)||(now>>19)!=(observed>>19)||InterlockedCompareExchange(&g->terminal,0,0)){
#ifndef CPR_MUT_UNCOUNTED
  InterlockedDecrement64(&g->state);
#endif
  return 0;}
 read->lifecycle=g->lifecycle;read->generation=observed>>19;read->held=1;return 1;
}
static inline int cpr_current(const CurrentPresenterReaders* g,const CurrentPresenterRead* r){uint64_t now=cpr_state(g);return r->held&&!(now&CPR_CLOSED)&&(now>>19)==r->generation&&!InterlockedCompareExchange((volatile LONG*)&g->terminal,0,0);}
static inline void cpr_leave(CurrentPresenterReaders* g,CurrentPresenterRead* r){uint64_t now;if(!r->held)return;r->held=0;now=cpr_state(g);
#ifdef CPR_MUT_UNCOUNTED
 (void)now;return;
#else
 if(!(now&CPR_COUNT_MASK)||(now>>19)!=r->generation){cpr_terminal(g);return;}InterlockedDecrement64(&g->state);
#endif
}
#endif
