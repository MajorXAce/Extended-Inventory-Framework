/* History metadata reader admission/drain (DEPUTY-177), generation-aware handover (DEPUTY-183). Resident, zero-initialized, never freed.
 * ONE atomic word holds {count, OPEN, CLOSED, BINDING, TERMINAL, generation}. Admission is a compare-exchange FROM a sampled open word, so a reader that sampled "open" before a close
 * (or before a rebind) cannot increment afterwards: the CAS fails against the changed word, and the generation in the word is part of what it compared. Closing and reading the old count
 * are ONE atomic operation (InterlockedOr returns the prior word).
 * Handover (183): a CLOSED, DRAINED, non-terminal guard can move to generation+1 through BINDING (admission refused) and then OPEN. The old generation's readers must already be gone
 * (count 0 at the compare-exchange); a ticket remembers the generation it entered under and can neither be released into, nor act on, another generation. TERMINAL is sticky and refuses
 * every rebind. Nothing here is a native-ID drain and nothing here touches resident hook code, original slots or registration metadata. */
#ifndef EIF_HISTORY_READER_GUARD_H
#define EIF_HISTORY_READER_GUARD_H
#include <windows.h>
#define HRG_COUNT_MASK 0xffffL
#define HRG_OPEN 0x10000L
#define HRG_CLOSED 0x20000L
#define HRG_BINDING 0x40000L
#define HRG_TERMINAL 0x80000L
#define HRG_GEN_SHIFT 20
#define HRG_GEN_MAX 2000L
#define HRG_FLAGS (HRG_OPEN|HRG_CLOSED|HRG_BINDING|HRG_TERMINAL)
enum {HRG_MAX_READERS=64,HRG_CAS_ATTEMPTS=16};
typedef struct HistoryReaderGuard {volatile LONG state;} HistoryReaderGuard;
typedef struct HistoryReaderTicket {unsigned held;LONG generation;} HistoryReaderTicket;
#ifdef HRG_TEST
static void (*hrg_test_after_sample)(void);
#endif
static inline LONG hrg_state(const HistoryReaderGuard* g){return InterlockedCompareExchange((volatile LONG*)&g->state,0,0);}
static inline LONG hrg_generation(const HistoryReaderGuard* g){return g?(hrg_state(g)>>HRG_GEN_SHIFT):-1;}
/* Owner opens once history is bound and enabled. Idempotent; refuses after close, during a rebind and after a terminal fault. */
static inline int hrg_open(HistoryReaderGuard* g){LONG old;unsigned i;
 if(!g)return 0;
 for(i=0;i<HRG_CAS_ATTEMPTS;++i){old=hrg_state(g);if(old&(HRG_CLOSED|HRG_BINDING|HRG_TERMINAL))return 0;if(old&HRG_OPEN)return 1;
  if(InterlockedCompareExchange(&g->state,old|HRG_OPEN,old)==old)return 1;}
 return 0;}
/* Any thread. Returns the number of readers still inside at the instant of closure (0 = drained now). */
static inline unsigned hrg_close(HistoryReaderGuard* g){LONG before;if(!g)return HRG_COUNT_MASK;
 before=InterlockedOr(&g->state,HRG_CLOSED);return (unsigned)(before&HRG_COUNT_MASK);}
/* Accounting broke (a ticket released into another generation, or a count underflow): closed forever, no rebind. */
static inline void hrg_terminal(HistoryReaderGuard* g){if(g)InterlockedOr(&g->state,HRG_CLOSED|HRG_TERMINAL);}
static inline int hrg_drained(const HistoryReaderGuard* g){LONG s;if(!g)return 0;s=hrg_state(g);return (s&HRG_CLOSED)&&!(s&(HRG_COUNT_MASK|HRG_BINDING|HRG_TERMINAL));}
static inline unsigned hrg_in_flight(const HistoryReaderGuard* g){return g?(unsigned)(hrg_state(g)&HRG_COUNT_MASK):HRG_COUNT_MASK;}
/* Owner thread. Step 1 of a handover: only a CLOSED, DRAINED (count 0), non-terminal, not-already-binding guard moves, to generation+1 with admission still refused. Returns the new generation or -1. */
static inline LONG hrg_rebind_begin(HistoryReaderGuard* g){LONG old,next;
 if(!g)return -1;old=hrg_state(g);
 if(!(old&HRG_CLOSED)||(old&(HRG_COUNT_MASK|HRG_BINDING|HRG_TERMINAL))||(old>>HRG_GEN_SHIFT)>=HRG_GEN_MAX)return -1;
 next=(((old>>HRG_GEN_SHIFT)+1)<<HRG_GEN_SHIFT)|HRG_BINDING;
 return InterlockedCompareExchange(&g->state,next,old)==old?(next>>HRG_GEN_SHIFT):-1;}
/* Step 2: publish the new generation open, only from exactly the BINDING word begin produced. */
static inline int hrg_rebind_commit(HistoryReaderGuard* g,LONG generation){LONG expect=(generation<<HRG_GEN_SHIFT)|HRG_BINDING;
 return g&&InterlockedCompareExchange(&g->state,(generation<<HRG_GEN_SHIFT)|HRG_OPEN,expect)==expect;}
/* The handover failed after begin. If nothing else touched the word it stays CLOSED under the new generation and may be rebound later (returns 1). If the word changed meanwhile (an any-thread close added CLOSED to BINDING)
 * the exact compare-exchange cannot clear BINDING, so the guard is made TERMINAL: closed forever, no admission, no rebind, no retry (returns 0). Nothing here reopens. */
static inline int hrg_rebind_abort(HistoryReaderGuard* g,LONG generation){LONG expect=(generation<<HRG_GEN_SHIFT)|HRG_BINDING;
 if(!g)return 0;
 if(InterlockedCompareExchange(&g->state,(generation<<HRG_GEN_SHIFT)|HRG_CLOSED,expect)==expect)return 1;
 hrg_terminal(g);return 0;}
/* Enter BEFORE the first registration-metadata read. Refused (0) when not open, closed, binding, terminal or full: the caller forwards native without borrowing. */
static inline int hrg_enter(HistoryReaderGuard* g,HistoryReaderTicket* t){LONG observed;unsigned i;
 if(!g||!t)return 0;t->held=0;t->generation=-1;
 for(i=0;i<HRG_CAS_ATTEMPTS;++i){observed=hrg_state(g);
  if(!(observed&HRG_OPEN)||(observed&(HRG_CLOSED|HRG_BINDING|HRG_TERMINAL))||(observed&HRG_COUNT_MASK)>=HRG_MAX_READERS)return 0;
#ifdef HRG_TEST
  if(hrg_test_after_sample)hrg_test_after_sample();
#endif
#ifdef HRG_MUT_STALE_ADMIT
  /* mutant: a plain increment after the earlier open check (the insufficient protocol) */
  if(g->state!=(LONG)0x7fffffff){(void)observed;InterlockedIncrement(&g->state);t->held=1;t->generation=observed>>HRG_GEN_SHIFT;return 1;}
#else
  if(InterlockedCompareExchange(&g->state,observed+1,observed)==observed){t->held=1;t->generation=observed>>HRG_GEN_SHIFT;return 1;}
#endif
 }
 return 0;}
static inline void hrg_leave(HistoryReaderGuard* g,HistoryReaderTicket* t){
#ifndef HRG_MUT_NO_RELEASE
 LONG now;
#endif
 if(!g||!t||!t->held)return;t->held=0;
#ifndef HRG_MUT_NO_RELEASE
 now=hrg_state(g);
 if(!(now&HRG_COUNT_MASK)||(now>>HRG_GEN_SHIFT)!=t->generation){hrg_terminal(g);return;}   /* a ticket can only be released into the generation it entered */
 InterlockedDecrement(&g->state);
#endif
}
#endif
