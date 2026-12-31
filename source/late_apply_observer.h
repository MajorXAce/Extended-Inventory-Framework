/* R459 OBSERVATION ONLY. Default OFF: undefined or zero EIF_LATE_APPLY_OBSERVER makes every tap expand to NOTHING (not to an empty statement),
 * so the preprocessed gameplay code is token-for-token the sealed R442 source.
 * Question: after the state original of ONE native5 temporary-entry attempt returned, did a later selector5 callback reach the registered
 * apply receiver (nah_apply), which already-evaluated path handled it, how many originals were really called, and how did the callback close?
 * Derived from the R316-corrected R314 recorder: one atomic attempt counter whose high bit closes coverage; no waiting, retry, rearm or widening.
 * This header keeps ONLY copied scalars: no pointer to a scope, adapter, native object or SDK table, no permit, no gameplay state write.
 * Nothing here reads a target or calls the game. Every store happens under the recorder's own nonblocking lock. Not an identity or acceptance claim:
 * a same-value arrival is LOCAL correlation only; native5 means temporary/menu entry, not accepted named Resupply. */
#ifndef EIF_LATE_APPLY_OBSERVER_H
#define EIF_LATE_APPLY_OBSERVER_H
#if defined(EIF_LATE_APPLY_OBSERVER) && EIF_LATE_APPLY_OBSERVER
#include <windows.h>
#include <stdint.h>
#include <string.h>
enum {LAP_CAPACITY=32,LAP_WINDOW_MS=5000,LAP_DRAIN_PER_TICK=4};
enum {LAP_STATE_ENTER=1,LAP_STATE_RETURN,LAP_STATE_EXCEPTION,LAP_APPLY_ARRIVE,LAP_DISPOSITION,LAP_ORIG_CALL,LAP_ORIG_RETURN,LAP_APPLY_RETURN,LAP_INTERVAL_END,LAP_SESSION_DRIFT};
/* Relation of an arrival to the one state context. LATE_MATCH = same thread/owner/manager/selector/caller AFTER the state original returned (local correlation only). */
enum {LAP_REL_CONTEXT=0,LAP_REL_ON_TIME_MATCH=1,LAP_REL_LATE_MATCH,LAP_REL_FOREIGN};
/* Dispositions: the branch the existing code ACTUALLY evaluated, noted immediately before its own return/call. Never a re-evaluated predicate. */
enum {LAP_D_RETURN_DELEGATE=1,LAP_D_BASE_DELEGATE,LAP_D_EARLY_REFUSAL,LAP_D_CAPTURE_REFUSAL,LAP_D_ADMISSION_REFUSAL,LAP_D_BOUNDARY_REFUSAL,LAP_D_FORWARDED,
      LAP_D_PAIR_CONSUME_NO_PENDING,LAP_D_PAIR_CONSUME_IDENTITY,LAP_D_PAIR_CONSUME_BUSY,LAP_D_PAIR_DELEGATE_NO_PENDING,LAP_D_PAIR_DELEGATE_IDENTITY,LAP_D_PAIR_DELEGATE_OWNER,
      LAP_D_PAIR_REFUSED,LAP_D_PAIR_STOCK_FORWARDED,LAP_D_CAND_FAST,LAP_D_CAND_ADMITTED,LAP_D_CAND_REFUSED,LAP_D_CAND_SNAPSHOT,LAP_D_CAND_GUARD,LAP_D_CAND_RETIRED,LAP_D_CAND_PASSTHROUGH,
      LAP_D_PAIR_CLAIM_RETURN,LAP_D_PAIR_DELEGATE_NOT_OWNER};
/* Real original-call sites. An original is counted at its own call site, never inferred from a wrapper OUT row. */
enum {LAP_O_ARM_APPLY=1,LAP_O_RETURN_APPLY,LAP_O_PAIR_STOCK,LAP_O_FAST,LAP_O_ADMITTED,LAP_O_PASSTHROUGH};
enum {LAP_CALLBACK_EXCEPTION=1};
/* R460 event flag bits: 1 = arrival after the five-second interval (R459); 2 = the session drift had ALREADY been observed when this arrival was recorded (its association with the original session is then not claimed). */
enum {LAP_F_BEYOND_WINDOW=1,LAP_F_AFTER_SESSION_DRIFT=2};
typedef struct LapContext {
 uint64_t session,record,manager,apply_caller;
 uint32_t thread,owner;
} LapContext;
/* R460: the SDK session identity (role/version/host text), copied BY VALUE. Source: the SDK session value the owner code already compares in pair_session_current(); no target read. */
typedef struct LapSession {uint32_t valid,role,version;uint64_t host_hash;} LapSession;
typedef struct LapEvent {
 uint64_t manager,caller,record,session,at;
 uint32_t sequence,kind,ticket,relation,code,thread,owner,selection,flags;
} LapEvent;
typedef struct LapReport {
 LapContext context;LapEvent events[LAP_CAPACITY];
 uint64_t return_tick,end_tick;
 unsigned count,started,returned,closed,complete,overflow,missing,contended,clock_bad,exception,receiver_ok,
          open_callbacks,open_origs,arrivals,matching,late,beyond_window,foreign,ended_tickets,
          orig_enter,orig_normal,orig_abnormal,second_state,
          session_ref_valid,session_drift,session_unavailable,session_samples,session_close_ok;
 LapSession session_ref;
} LapReport;
_Static_assert(sizeof(LapEvent)<=80,"bounded copied event");
_Static_assert(sizeof(LapReport)<=3072,"bounded observation storage");

static struct {volatile LONG busy,lost,attempts,refused_after_close;LapReport report;} lap_recorder;
static __declspec(thread) unsigned lap_current_ticket;
static uint64_t lap_now(void);   /* defined in late_apply_emit.h once the owning code's clock exists */
static int lap_session_reference(LapSession* out);   /* defined in late_apply_emit.h: the armed session value the owner code already holds, copied */
static int lap_session_sample(LapSession* out);      /* defined in late_apply_emit.h: ONE public SDK session read, copied */
static unsigned lap_calls,lap_lock_failures,lap_clock_samples,lap_session_reads;   /* accounting of this recorder's own work (owner/hook threads; HOST totals) */
static int lap_lock(void)
{
 /* One atomic order for admission and closure: the high bit closes coverage, low bits count pending lock attempts (including a delayed loss store).
  * A failed pre-close attempt publishes loss BEFORE retiring its reservation. Post-close calls may snapshot/drain but cannot dirty coverage. */
 LONG admitted=InterlockedIncrement(&lap_recorder.attempts);
 if(InterlockedCompareExchange(&lap_recorder.busy,1,0)){
  if(admitted>0)InterlockedExchange(&lap_recorder.lost,1);
  InterlockedDecrement(&lap_recorder.attempts);++lap_lock_failures;return 0;
 }
 ++lap_calls;return 1;
}
static void lap_unlock(void)
{
 /* Release data ownership before the reservation: a close in between conservatively sees pending work and cannot claim completeness. */
 InterlockedExchange(&lap_recorder.busy,0);
 InterlockedDecrement(&lap_recorder.attempts);
}
static LapEvent* lap_event(unsigned kind)
{
 LapReport* r=&lap_recorder.report;
 if(r->count>=LAP_CAPACITY){r->overflow=1;r->complete=0;return NULL;}
 LapEvent* e=&r->events[r->count++];memset(e,0,sizeof(*e));e->kind=kind;e->sequence=r->count;return e;
}
static unsigned lap_state_enter(LapContext context,uint32_t selection,uint32_t flags,uint64_t at)
{
 unsigned ticket=0;LapSession reference={0};
 const int reference_ok=lap_session_reference(&reference);   /* a copy of a value the owner code already holds; taken before the recorder lock */
 if(!lap_lock())return 0;LapReport* r=&lap_recorder.report;
 /* One attempt only. A second native5 state is counted and never starts another window; if the first is still open it makes coverage incomplete. */
 if(r->started){++r->second_state;if(!r->closed){r->missing=1;r->complete=0;}lap_unlock();return 0;}
 if(selection!=5||!context.thread||!context.owner||!context.session||!context.record||!context.manager||!context.apply_caller){r->missing=1;lap_unlock();return 0;}
 r->started=1;r->context=context;
 if(reference_ok){r->session_ref=reference;r->session_ref_valid=1;}else r->session_unavailable=1;   /* no reference session: an absence claim about the ORIGINAL session is impossible */
 LapEvent* e=lap_event(LAP_STATE_ENTER);
 if(e){e->session=context.session;e->record=context.record;e->manager=context.manager;e->owner=context.owner;e->thread=context.thread;e->selection=selection;e->flags=flags;e->at=at;ticket=e->sequence;}
 lap_unlock();return ticket;
}
static void lap_state_end(unsigned ticket,uint64_t tick,unsigned normal)
{
 if(!lap_lock())return;LapReport* r=&lap_recorder.report;
 if(r->closed){lap_unlock();return;}
 if(!r->started||!ticket||ticket!=1||r->returned){r->missing=1;r->complete=0;lap_unlock();return;}
 r->returned=1;r->return_tick=tick;r->exception=!normal;
 LapEvent* e=lap_event(normal?LAP_STATE_RETURN:LAP_STATE_EXCEPTION);
 if(e){e->ticket=ticket;e->thread=GetCurrentThreadId();e->at=tick;}
 lap_unlock();
}
static unsigned lap_apply_enter(uint64_t manager,uint32_t owner,uint32_t selection,uint64_t caller,uint64_t at)
{
 unsigned ticket=0;
 /* Reads of closure state need the lock too; a failed lock is a lost event, which makes coverage incomplete unless the interval is already closed. */
 if(!lap_lock())return 0;LapReport* r=&lap_recorder.report;
 /* Before the first native5 state and after closure are outside the interval: counted, never recorded. */
 if(!r->started){lap_unlock();return 0;}
 if(r->closed){InterlockedIncrement(&lap_recorder.refused_after_close);lap_unlock();return 0;}
 LapEvent* e=lap_event(LAP_APPLY_ARRIVE);
 if(e){
  e->manager=manager;e->owner=owner;e->selection=selection;e->caller=caller;e->thread=GetCurrentThreadId();e->at=at;
  e->record=r->context.record;e->session=r->context.session;
  const unsigned match=e->thread==r->context.thread&&owner==r->context.owner&&manager==r->context.manager&&selection==5&&caller==r->context.apply_caller;
  e->relation=match?(r->returned?LAP_REL_LATE_MATCH:LAP_REL_ON_TIME_MATCH):LAP_REL_FOREIGN;
  /* An arrival after the five-second interval but before the closing tick is recorded and labelled; it does not count as inside the verified interval. */
  if(r->returned&&at>=r->return_tick&&at-r->return_tick>LAP_WINDOW_MS){e->flags|=LAP_F_BEYOND_WINDOW;++r->beyond_window;}
  if(r->session_drift)e->flags|=LAP_F_AFTER_SESSION_DRIFT;   /* association with the original session no longer claimed */
  ticket=e->sequence;e->ticket=ticket;++r->arrivals;++r->open_callbacks;
  if(match){++r->matching;if(r->returned)++r->late;}else ++r->foreign;
 }
 lap_unlock();return ticket;
}
static int lap_valid_open_ticket(const LapReport* r,unsigned ticket)
{
 return ticket&&ticket<=r->count&&r->events[ticket-1].kind==LAP_APPLY_ARRIVE&&r->events[ticket-1].thread==GetCurrentThreadId()&&!(r->ended_tickets&(1u<<(ticket-1)));
}
static void lap_disposition(unsigned code)
{
 if(!lap_current_ticket)return;   /* not inside an observed arrival: nothing to attribute (before the state, after closure, or admission lost) */
 if(!lap_lock())return;LapReport* r=&lap_recorder.report;
 if(!r->started||r->closed){lap_unlock();return;}
 if(!lap_valid_open_ticket(r,lap_current_ticket)){r->missing=1;r->complete=0;lap_unlock();return;}
 LapEvent* e=lap_event(LAP_DISPOSITION);
 if(e){e->ticket=lap_current_ticket;e->code=code;e->thread=GetCurrentThreadId();}
 lap_unlock();
}
static unsigned lap_orig_begin(unsigned site)
{
 unsigned ticket=lap_current_ticket;
 if(!ticket)return 0;
 if(!lap_lock())return 0;LapReport* r=&lap_recorder.report;
 if(!r->started||r->closed){lap_unlock();return 0;}
 if(!lap_valid_open_ticket(r,ticket)){r->missing=1;r->complete=0;lap_unlock();return 0;}
 LapEvent* e=lap_event(LAP_ORIG_CALL);
 if(e){e->ticket=ticket;e->code=site;e->thread=GetCurrentThreadId();++r->orig_enter;++r->open_origs;}
 lap_unlock();return e?ticket:0;
}
static void lap_orig_end(unsigned ticket,unsigned site,unsigned normal)
{
 if(!ticket)return;
 if(!lap_lock())return;LapReport* r=&lap_recorder.report;
 if(r->closed){lap_unlock();return;}
 if(!r->open_origs){r->missing=1;r->complete=0;lap_unlock();return;}
 LapEvent* e=lap_event(LAP_ORIG_RETURN);
 if(e){e->ticket=ticket;e->code=site;e->flags=normal?0u:1u;e->thread=GetCurrentThreadId();}
 --r->open_origs;if(normal)++r->orig_normal;else ++r->orig_abnormal;
 lap_unlock();
}
static void lap_apply_end(unsigned ticket,unsigned normal)
{
 if(!ticket)return;
 if(!lap_lock())return;LapReport* r=&lap_recorder.report;
 if(r->closed){lap_unlock();return;}
 if(!lap_valid_open_ticket(r,ticket)||!r->open_callbacks){r->missing=1;r->complete=0;lap_unlock();return;}
 r->ended_tickets|=1u<<(ticket-1);
 LapEvent* e=lap_event(LAP_APPLY_RETURN);
 if(e){e->ticket=ticket;e->code=normal?0:LAP_CALLBACK_EXCEPTION;e->thread=GetCurrentThreadId();}
 --r->open_callbacks;
 lap_unlock();
}
/* The receiver flag is the hook-ready evidence the owning code ALREADY holds (cand.hooks_ok and the installed-status word), copied by value. */
static void lap_receiver_note(unsigned ok)
{
 if(!lap_lock())return;
 if(!lap_recorder.report.started&&!lap_recorder.report.closed)lap_recorder.report.receiver_ok=ok?1u:0u;
 lap_unlock();
}
static int lap_session_equal(const LapSession* a,const LapSession* b){return a->valid&&b->valid&&a->role==b->role&&a->version==b->version&&a->host_hash==b->host_hash;}
static void lap_tick(uint64_t now)
{
 /* One public SDK session read per tick while the window is open, taken BEFORE the recorder lock (a slow read must not look like lock contention). The unlocked
  * pre-check can only cause one extra or one missing sample; a missing sample at closure is recorded as session UNAVAILABLE, never as unchanged. */
 LapSession current={0};int sampled=0;
 if(lap_recorder.report.started&&!lap_recorder.report.closed&&lap_recorder.report.returned&&GetCurrentThreadId()==lap_recorder.report.context.thread){sampled=lap_session_sample(&current);++lap_session_reads;}
 if(!lap_lock())return;LapReport* r=&lap_recorder.report;
 if(!r->started||r->closed||GetCurrentThreadId()!=r->context.thread||!r->returned){lap_unlock();return;}
 ++lap_clock_samples;
 if(sampled){
  ++r->session_samples;
  if(r->session_ref_valid&&!lap_session_equal(&r->session_ref,&current)&&!r->session_drift){r->session_drift=1;r->complete=0;LapEvent* d=lap_event(LAP_SESSION_DRIFT);if(d){d->at=now;d->thread=GetCurrentThreadId();d->code=current.version;}}
 }
 if(now<r->return_tick){r->clock_bad=1;r->complete=0;lap_unlock();return;}
 if(now-r->return_tick<LAP_WINDOW_MS){lap_unlock();return;}
 /* Closing tick: the session must have been sampled in THIS call and equal to the reference; otherwise the original session is not verified over the window. */
 r->session_close_ok=sampled&&r->session_ref_valid&&!r->session_drift;
 if(!r->session_close_ok&&!r->session_drift)r->session_unavailable=1;
 /* Never close across a callback or original that has entered and not returned: in-flight work makes coverage incomplete, then the interval closes. */
 if(r->open_callbacks||r->open_origs)r->missing=1;
 /* This tick owns exactly one reservation. Every earlier admitted attempt must already have retired. No wait, no retry. */
 LONG pending=InterlockedOr(&lap_recorder.attempts,(LONG)0x80000000u);
 if(pending!=1)r->missing=1;
 r->closed=1;r->end_tick=now;(void)lap_event(LAP_INTERVAL_END);
 r->contended=(unsigned)InterlockedCompareExchange(&lap_recorder.lost,0,0);
 r->complete=r->returned&&r->receiver_ok&&!r->overflow&&!r->missing&&!r->contended&&!r->clock_bad&&!r->exception&&!r->second_state&&r->session_close_ok;
 lap_unlock();
}
static int lap_snapshot(LapReport* output)
{
 if(!output||!lap_lock())return 0;*output=lap_recorder.report;
 output->contended|=(unsigned)InterlockedCompareExchange(&lap_recorder.lost,0,0);
 if(output->contended)output->complete=0;lap_unlock();return 1;
}
static const char* lap_verdict(const LapReport* r)
{
 if(!r->started)return "NOT_STARTED";
 if(!r->closed)return "UNKNOWN_NOT_CLOSED";
 /* R460: a changed or unavailable session never yields an original-session absence claim; positively recorded arrivals keep their rows (flag 2 marks later ones). */
 if(r->session_drift)return r->arrivals?"ARRIVAL_RECORDED_SESSION_DRIFT":"UNKNOWN_SESSION_DRIFT";
 if(r->session_unavailable||!r->session_close_ok)return r->arrivals?"ARRIVAL_RECORDED_SESSION_UNAVAILABLE":"UNKNOWN_SESSION_UNAVAILABLE";
 if(!r->complete)return "UNKNOWN_INCOMPLETE";
 if(!r->arrivals)return "ZERO_ARRIVAL_COMPLETE_IN_WINDOW";
 return r->arrivals==r->beyond_window?"ARRIVAL_ONLY_AFTER_WINDOW":"ARRIVAL_RECORDED";
}
/* Taps. Statement taps carry their own trailing semicolon so the OFF form is NOTHING, not an empty statement. */
#define LAP_STATE_DECL(a,selection,flags) const unsigned lap_st=lap_state_enter((LapContext){(a)->scope.identity.session,(a)->scope.identity.record,(a)->scope.identity.manager,(a)->scope.identity.apply_caller,(a)->scope.identity.thread,(a)->scope.identity.owner},(selection),(flags),lap_now());
#define LAP_STATE_ABNORMAL_IF(failed) if(failed)lap_state_end(lap_st,0,0);
/* The caller's clock is evaluated EXACTLY ONCE, at the same place the original expression evaluates it: the tap receives the value and returns it. */
static uint64_t lap_state_clock(unsigned ticket,uint64_t tick){lap_state_end(ticket,tick,1);return tick;}
#define LAP_CLOCK(clock,user) lap_state_clock(lap_st,(clock)(user))
/* A condition whose value is returned unchanged; the code is noted only when the condition (evaluated ONCE, by the existing code) is true. */
static int lap_note_if(int value,unsigned code){if(value)lap_disposition(code);return value;}
#define LAP_NOTE_IF(value,code) lap_note_if((value),(code))
#define LAP_RETV(code,value) {lap_disposition(code);return (value);}
#define LAP_RECEIVER(ok) lap_receiver_note((ok)?1u:0u);
#define LAP_APPLY_DECL(manager,owner,selection,caller) const unsigned lap_ticket=lap_apply_enter((uint64_t)(uintptr_t)(manager),(owner),(selection),(caller),lap_now()),lap_prior=lap_current_ticket;lap_current_ticket=lap_ticket;
#define LAP_APPLY_FINISH() lap_apply_end(lap_ticket,!AbnormalTermination());lap_current_ticket=lap_prior;
#define LAP_NOTE(code) lap_disposition(code);
#define LAP_ORIG(site,call) {const unsigned lap_ot=lap_orig_begin(site);__try{call;}__finally{lap_orig_end(lap_ot,(site),!AbnormalTermination());}}
#define LAP_TICK(now) lap_tick(now);lap_emit();
/* An expression-valued return: note the code the already-evaluated value selects, then return the same value. */
#define LAP_RET2(code_true,code_false,value) {const int lap_rv=(value);lap_disposition(lap_rv?(code_true):(code_false));return lap_rv;}
#else
#define LAP_STATE_DECL(a,selection,flags)
#define LAP_STATE_ABNORMAL_IF(failed)
#define LAP_CLOCK(clock,user) clock(user)
#define LAP_NOTE_IF(value,code) value
#define LAP_RETV(code,value) return value;
#define LAP_RECEIVER(ok)
#define LAP_APPLY_DECL(manager,owner,selection,caller)
#define LAP_APPLY_FINISH()
#define LAP_NOTE(code)
#define LAP_ORIG(site,call) call
#define LAP_TICK(now)
#define LAP_RET2(code_true,code_false,value) return value;
#endif
#endif
