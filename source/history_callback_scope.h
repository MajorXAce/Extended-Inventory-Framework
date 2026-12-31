/* Owner-thread scope only. Caller must validate native provenance/readiness and
 * fresh registry identity independently. No memory access or effect permission. */
#ifndef EIF_HISTORY_CALLBACK_SCOPE_H
#define EIF_HISTORY_CALLBACK_SCOPE_H
/* Native mode/request0 is valid; it is not a remembered weapon/entity identity.
 * All owner, provenance, serial and publication checks remain independent. */
#include <stdint.h>
/* rel32 CALL is five bytes even when the patch span includes trailing NOPs. */
static inline uintptr_t hcs_site_return(uintptr_t site)
{return site&&site<=UINTPTR_MAX-5?site+5:0;}
typedef struct HistoryCallbackIdentity {
 uintptr_t record,manager;uint32_t owner,requested;unsigned thread;uint64_t session,serial;
} HistoryCallbackIdentity;
typedef struct HistoryCallbackScope {
 HistoryCallbackIdentity identity;uintptr_t returns[3];unsigned open,busy,failed,seen;
} HistoryCallbackScope;
static inline int hcs_equal(const HistoryCallbackIdentity* a,const HistoryCallbackIdentity* b)
{return a&&b&&a->record==b->record&&a->manager==b->manager&&a->owner==b->owner&&a->requested==b->requested&&a->thread==b->thread&&a->session==b->session&&a->serial==b->serial;}
static inline int hcs_open(HistoryCallbackScope* s,const HistoryCallbackIdentity* expected,const HistoryCallbackIdentity* actual,const uintptr_t returns[3],unsigned readiness)
{
 unsigned i;
 if(!s||!expected||!actual||!returns||s->open||s->failed||s->seen||s->busy||readiness!=1||!hcs_equal(expected,actual)||!expected->record||!expected->manager||!expected->owner||expected->requested==UINT32_MAX||!expected->thread||!expected->session||!expected->serial)return 0;
 for(i=0;i<3;++i)if(!returns[i]||(i&&returns[i]==returns[i-1]))return 0;
 if(returns[0]==returns[2])return 0;
 s->identity=*expected;for(i=0;i<3;++i)s->returns[i]=returns[i];s->open=1;return 1;
}
static inline int hcs_enter(HistoryCallbackScope* s,const HistoryCallbackIdentity* actual,unsigned kind,uintptr_t actual_return,unsigned readiness)
{
 unsigned bit;
 if(!s||!s->open||s->failed||s->busy||kind<1||kind>3||readiness!=1||!hcs_equal(&s->identity,actual)||s->returns[kind-1]!=actual_return)return 0;
 bit=1u<<(kind-1);
 if(s->seen&bit)return 0;
 /* A reset is only admitted after a completed main callback in this request. */
 if(kind!=1&&(!(s->seen&1u)||(s->seen&6u)||(kind==2&&actual->requested!=3)||(kind==3&&actual->requested!=4)))return 0;
 s->seen|=bit;s->busy=1;return 1;
}
static inline int hcs_leave(HistoryCallbackScope* s,const HistoryCallbackIdentity* actual,unsigned completed)
{
 if(!s||!s->busy||!hcs_equal(&s->identity,actual))return 0;
 /* Only this entered callback may drain busy, even after withdrawal. Keep
  * seen/failure receipts; closing the window does not undo an entered write. */
 s->busy=0;if(!s->open||completed!=1){s->failed=1;s->open=0;return 0;}return 1;
}
static inline int hcs_close(HistoryCallbackScope* s,const HistoryCallbackIdentity* actual)
{
 if(!s||!s->open||s->busy||s->failed||!(s->seen&1u)||!hcs_equal(&s->identity,actual))return 0;
 s->open=0;return 1;
}
#endif
