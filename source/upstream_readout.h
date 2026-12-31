/* R399 schema revision 5 (paired disposition): adds PAIR_RESULT, PREP_CAPTURE, APPLY_CAPTURE, ORIGINAL_IN/OUT/EXC rows, a latched first trigger and a saved status
 * snapshot on raw STATE_IN/APPLY_IN. Store, drain, footer, READY and 32-row/68-record bounds are unchanged from revision 4.
 * R386 default-OFF upstream readout recorder, schema revision 4 (R386 finality + tick-polled 30 s ambiguity marked UNKNOWN) (HOST qualification; not a runnable live observer).
 *
 * Copies the RAW incoming arguments of the already-owned state/apply entry callbacks BEFORE any EIF routing or admission, plus the already-evaluated
 * EIF history helper outcome, into one bounded store for one exact registered-member envelope. Observation only.
 *
 * Changes from the R382 revision (R383 gaps 1-3):
 *  - the immutable envelope is a padding-free 80-byte value; its full content and a 32-bit FNV digest are emitted in each window footer, and every row carries the digest;
 *  - rows are formatted per kind with truthful names: an APPLY row has NO record argument (the record shown is the envelope's, labelled CORRELATED); the history
 *    reference row is EIF's own memory copy (recent/weapon SELECTOR values and the recent reference's handle fields), never a native readback or a member identity;
 *  - the sink returns a handoff result; PRESERVED means only "every row was handed to the sink and its result counted". Delivery/receipt/durability stay UNKNOWN;
 *  - rows are formatted under the lock but the sink is called OUTSIDE it, so a slow sink cannot make callbacks contend.
 * Same bounds as R382: 32 rows x 80 B, <= 3072 B store, two windows, <= 4 rows per owner tick (+ the footer on the final tick = at most 5 sink calls), 640 B lines.
 * undefined/0 EIF_UPSTREAM_READOUT: every tap macro expands to nothing (arguments are NEVER evaluated). */
#ifndef EIF_UPSTREAM_READOUT_H
#define EIF_UPSTREAM_READOUT_H
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hud_draw_profile.h"

enum {UPR_CAPACITY=32,UPR_WINDOW_MS=5000,UPR_NO_TRIGGER_MS=30000,UPR_DRAIN_PER_TICK=4,UPR_WINDOWS=2,UPR_LINE_MAX=640,UPR_BATCH=UPR_DRAIN_PER_TICK+1};
enum {UPR_W_ARM=0,UPR_W_CANCEL=1};
enum {UPR_S_EMPTY=0,UPR_S_OPEN,UPR_S_SEALED,UPR_S_DRAINED,UPR_S_PRESERVED,UPR_S_REFUSED};
enum {UPR_STATE_IN=1,UPR_STATE_OUT,UPR_STATE_EXC,UPR_APPLY_IN,UPR_APPLY_OUT,UPR_APPLY_EXC,UPR_ROUTE,
      UPR_HIST_IN,UPR_HIST_NOTE,UPR_HIST_REF,UPR_HIST_OUT,UPR_HIST_EXC,UPR_END,
      UPR_PAIR_RESULT,UPR_PREP_CAPTURE,UPR_APPLY_CAPTURE,UPR_ORIG_IN,UPR_ORIG_OUT,UPR_ORIG_EXC,UPR_GUARD_REFUSAL};
/* Closed pair_state exit labels (one per source return branch), closed original-call path ids (one per actual call expression) and status bits. */
enum {UPR_X_DELEGATE=1,UPR_X_RETURN_CLAIM,UPR_X_RETURN_REFUSE,UPR_X_RETURN_EXPIRED,UPR_X_IDENTITY_CONSUME,UPR_X_RESUPPLY_CLAIM,UPR_X_BUSY_CONSUME,
      UPR_X_NO_PENDING_EXTRA_CONSUME,UPR_X_STOCK_DELEGATE,UPR_X_STOCK_REFUSE,UPR_X_SELECTION_CONSUME,UPR_X_PAIR_FORWARD_RETURN,UPR_X_LAST=UPR_X_PAIR_FORWARD_RETURN};
enum {UPR_P_RO_STATE_FAST=1,UPR_P_RO_STATE_OBS,UPR_P_ARM_STATE,UPR_P_ARM_APPLY,UPR_P_RETURN_STATE,UPR_P_RETURN_APPLY,UPR_P_APPLY_FAST,UPR_P_APPLY_ADMITTED,
      UPR_P_APPLY_PASSTHROUGH,UPR_P_PAIR_STOCK_APPLY,UPR_P_LAST=UPR_P_PAIR_STOCK_APPLY};
enum {UPR_B_REASON_KNOWN=1,UPR_B_PREPARED=2,UPR_B_APPLY_OPEN=4,UPR_B_APPLY_FINISHED=8,UPR_B_FAILED=16,UPR_B_COMPLETED=32,UPR_B_ASSOC_KNOWN=64};
/* Copied scalars of already-owned adapter state (no native read, no pointer kept). */
typedef struct UprStatus {uint64_t token;unsigned bits,claims,state_calls,apply_calls;} UprStatus;
typedef struct UprMark {unsigned window,seq,invocation;} UprMark;
enum {UPR_REL_FOREIGN=0,UPR_REL_MATCH=1};
enum {UPR_R_EARLY_FALLBACK=1,UPR_R_OWNER_REFUSED=2,UPR_R_ROUTED=3};
enum {UPR_H_ENABLED=1,UPR_H_RESULT,UPR_H_GATE};
/* R413: why an entered history helper was NOT admitted before the EIF history writer ran (gate 1 reader guard refused; gate 2 history suspended). Disabled keeps UPR_H_ENABLED=0. */
enum {UPR_HG_READER=1,UPR_HG_SUSPENDED};
enum {UPR_F_CORRELATED_RECORD=1,UPR_F_NESTED=2,UPR_F_TRIGGER=4};
enum {UPR_SRC_RESUPPLY_ARM_CANCEL=1};
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
enum {UPR_ACTION_QUERY=40};   /* R515: appended row kind, outside the HUD kind range */
/* result codes copied from extra_runtime_bridge.h XR_NATIVE=0 XR_EXTRA=1 XR_REFUSE=2 (that enum is not visible in every unit that includes this header) */
enum {UPR_AQ_SEL_KNOWN=1,UPR_AQ_MEMBER_SELECTED=2,UPR_AQ_RBX_WRITTEN=4};
#endif
#if UPR_HUD_DRAW
/* R431: the HUD_DRAW profile's own immutable source label and four row kinds (appended; the existing kinds keep their values). It has no Resupply/READY/cancel authority. */
enum {UPR_SRC_HUD_DRAW=2};
enum {UPR_HUD_BIND=UPR_GUARD_REFUSAL+1,UPR_HUD_DEFER,UPR_HUD_PRODUCER,UPR_HUD_CONSUMER};
enum {UPR_HP_PUBLISHED=1,UPR_HP_MP_REFUSED,UPR_HP_WITHDRAWN_BEFORE_PUBLISH,UPR_HP_WITHDRAWN_AFTER_CAPTURE};
enum {UPR_HC_COMMITTED=1,UPR_HC_NOT_ADMITTED,UPR_HC_CONSUME_REFUSED,UPR_HC_TARGET_NULL,UPR_HC_POST_CHECK_REFUSED,UPR_HC_ABNORMAL};
#endif
enum {UPR_REFUSE_PENDING=1,UPR_REFUSE_NOT_EMPTY,UPR_REFUSE_FIRST_NOT_PRESERVED,UPR_REFUSE_ENVELOPE_DIFFERS,UPR_REFUSE_OPEN_SCOPE,UPR_REFUSE_INCOMPLETE_ENVELOPE,UPR_REFUSE_BAD_THREAD,UPR_REFUSE_CONTENDED,UPR_REFUSE_ARM_NOT_SETTLED,UPR_REFUSE_SLOT_NOT_ACTIVE,UPR_REFUSE_NO_ENVELOPE,UPR_REFUSE_FIRST_NOT_FINAL,UPR_REFUSE_IDENTITY_LOST,UPR_REFUSE_CUE_NOT_READY};
/* One registered-member envelope, assembled by the OWNER from already-owned admitted identity (no padding: all 80 bytes are named; a caller zero-initialises first). */
typedef struct UprEnvelope {
 uint64_t session,incarnation,serial,registration,record,manager,apply_caller;
 uint32_t owner,index,member,thread,attempt,source;
} UprEnvelope;
typedef struct UprRow {
 uint64_t a,b,caller,aux;
 uint32_t sequence,kind,ticket,parent,relation,code,thread,selector,flags,owner,extra;
} UprRow;
typedef struct UprPreserved {
 unsigned valid,count,complete,flags,hash,arrivals,handed,sink_refused,env_hash,rows_handed,rows_refused,footer_ok;uint64_t return_tick,end_tick;
} UprPreserved;
typedef struct UprStore {
 UprEnvelope envelope;unsigned env_hash,window,state,trigger,count,returned,complete,overflow,missing,contended,clock_bad,exception,format_trunc,
  open_state,open_apply,open_hist,arrivals,matching,foreign,nested,history_attempts,drained,hash,refused_reason,open_refusals,handed,sink_refused,footer_done,identity_lost,rows_handed,rows_refused,footer_ok,timing_unknown,trigger_latched,open_orig;
 uint64_t open_tick,return_tick,end_tick;
 UprPreserved preserved[UPR_WINDOWS];
 UprRow rows[UPR_CAPACITY];
UPR_LEASE_STORE_FIELD
} UprStore;
_Static_assert(sizeof(UprEnvelope)==80,"envelope has no padding");
_Static_assert(sizeof(UprRow)<=80,"bounded copied row");
_Static_assert(sizeof(UprStore)<=3072,"bounded observation storage");

#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
static struct {volatile LONG busy,lost,attempts;UprStore s;} upr;
static char upr_batch[UPR_BATCH][UPR_LINE_MAX];               /* owner-thread only; outside the store; formatted under the lock, handed off after releasing it */
static __declspec(thread) unsigned upr_current;
/* R403: the pair_return_reason of each open recorded STATE invocation, written at the branch that produced it. The shared gameplay global pair_return_reason is untouched: a nested invocation
 * overwrites that global, so reading it after an effectful call attributes the inner reason to the outer invocation (R402 mode 910). Entries are keyed by the invocation's own ticket, live in
 * thread-local scalars outside the 3072-byte store, and are removed when that invocation exits (normal or unwind). Capacity overflow or a missing entry means "reason unknown", which the validator denies. */
#define UPR_REASON_SLOTS 8
static __declspec(thread) unsigned upr_rsn_ticket[UPR_REASON_SLOTS],upr_rsn_value[UPR_REASON_SLOTS],upr_rsn_count;
static void upr_reason_set(unsigned value)
{
 unsigned ticket=upr_current,i;
 if(!ticket)return;                                   /* unrecorded invocation: nothing to attribute, and it must not touch a recorded outer entry */
 for(i=0;i<upr_rsn_count;++i)if(upr_rsn_ticket[i]==ticket){upr_rsn_value[i]=value;return;}
 if(upr_rsn_count<UPR_REASON_SLOTS){upr_rsn_ticket[upr_rsn_count]=ticket;upr_rsn_value[upr_rsn_count]=value;++upr_rsn_count;}
}
static unsigned upr_reason_get(unsigned ticket,unsigned* value)
{
 unsigned i;
 if(!ticket)return 0;
 for(i=0;i<upr_rsn_count;++i)if(upr_rsn_ticket[i]==ticket){*value=upr_rsn_value[i];return 1;}
 return 0;
}
static void upr_reason_drop(unsigned ticket)
{
 unsigned i;
 if(!ticket)return;
 for(i=0;i<upr_rsn_count;++i)if(upr_rsn_ticket[i]==ticket){for(;i+1<upr_rsn_count;++i){upr_rsn_ticket[i]=upr_rsn_ticket[i+1];upr_rsn_value[i]=upr_rsn_value[i+1];}--upr_rsn_count;return;}
}
static int upr_lock(void)
{
 LONG admitted=InterlockedIncrement(&upr.attempts);
 if(InterlockedCompareExchange(&upr.busy,1,0)){if(admitted>0)InterlockedExchange(&upr.lost,1);InterlockedDecrement(&upr.attempts);return 0;}
 return 1;
}
static void upr_unlock(void){InterlockedExchange(&upr.busy,0);InterlockedDecrement(&upr.attempts);}
static UprRow* upr_row(unsigned kind)
{
 UprStore* s=&upr.s;
 if(s->count>=UPR_CAPACITY){s->overflow=1;s->complete=0;return NULL;}
 {UprRow* r=&s->rows[s->count++];memset(r,0,sizeof(*r));r->kind=kind;r->sequence=s->count;return r;}
}
static unsigned upr_fnv(unsigned h,const void* data,size_t size)
{const unsigned char* p=(const unsigned char*)data;size_t i;for(i=0;i<size;++i){h^=p[i];h*=16777619u;}return h;}
static int upr_envelope_complete(const UprEnvelope* e)
{return e&&e->session&&e->incarnation&&e->serial&&e->registration&&e->record&&e->manager&&e->apply_caller&&e->owner&&e->member&&e->thread&&e->attempt&&e->source;}
/* Owner-thread, tick context only. Window 1 needs window 0 PRESERVED and COMPLETE and a byte-identical envelope. A refusal changes nothing else and is never retried here. */
static int upr_open(unsigned window,const UprEnvelope* env,unsigned trigger,uint64_t now)
{
 UprStore* s=&upr.s;LONG pending;int ok=0;
 if(window>=UPR_WINDOWS||!env)return 0;
 if(!upr_envelope_complete(env)){upr.s.refused_reason=UPR_REFUSE_INCOMPLETE_ENVELOPE;return 0;}
 if(GetCurrentThreadId()!=env->thread){upr.s.refused_reason=UPR_REFUSE_BAD_THREAD;return 0;}
 if(!upr_lock()){upr.s.refused_reason=UPR_REFUSE_CONTENDED;return 0;}
 pending=(InterlockedCompareExchange(&upr.attempts,0,0)&0x7fffffff)-1;
 if(pending>0){s->open_refusals++;s->refused_reason=UPR_REFUSE_PENDING;goto done;}
 if(window==UPR_W_ARM){if(s->state!=UPR_S_EMPTY){s->refused_reason=UPR_REFUSE_NOT_EMPTY;goto done;}}
 else{
  if(s->state!=UPR_S_PRESERVED||s->window!=UPR_W_ARM||!s->preserved[UPR_W_ARM].valid||!s->preserved[UPR_W_ARM].complete){s->refused_reason=UPR_REFUSE_FIRST_NOT_PRESERVED;goto done;}
  if(memcmp(&s->envelope,env,sizeof(*env))){s->refused_reason=UPR_REFUSE_ENVELOPE_DIFFERS;goto done;}
  if(s->open_state||s->open_apply||s->open_hist||s->open_orig){s->refused_reason=UPR_REFUSE_OPEN_SCOPE;goto done;}
 }
 {UprPreserved keep[UPR_WINDOWS];memcpy(keep,s->preserved,sizeof(keep));
  memset(s,0,sizeof(*s));memcpy(s->preserved,keep,sizeof(keep));}
 InterlockedExchange(&upr.lost,0);
 s->envelope=*env;s->env_hash=upr_fnv(2166136261u,env,sizeof(*env));s->window=window;s->trigger=trigger;s->open_tick=now;s->state=UPR_S_OPEN;s->hash=2166136261u;
 InterlockedAnd(&upr.attempts,0x7fffffff);
 ok=1;
done:
 upr_unlock();return ok;
}
/* Owner tick only: the identity the window was opened for can no longer be rebuilt from owned state (session/registration/member/record/manager changed or vanished).
 * The window cannot be certified: it is flagged and stays incomplete forever; nothing is recaptured or rebound. */
static void upr_invalidate_identity(void)
{
 if(!upr_lock())return;
 if(upr.s.state==UPR_S_OPEN){upr.s.identity_lost=1;upr.s.complete=0;}
 upr_unlock();
}
static unsigned upr_prior_ticket(void){return upr_current;}
static void upr_push(unsigned t){upr_current=t;}
static int upr_is_match_state(const UprStore* s,uint64_t record){return GetCurrentThreadId()==s->envelope.thread&&record==s->envelope.record;}
static void upr_status_fill(UprStatus* st);   /* defined by the owning composition from already-owned state */
static void upr_row_status(UprRow* r,const UprStatus* st)
{if(st){r->b=(uint64_t)st->state_calls|((uint64_t)st->apply_calls<<32);r->aux=st->token;r->extra=st->bits;}}
static unsigned upr_state_in(uint64_t record,uint32_t requested,uint32_t flags,uint64_t caller,const UprStatus* st)
{
 unsigned ticket=0;UprStore* s;UprRow* r;
 if(!upr_lock())return 0;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return 0;}
 r=upr_row(UPR_STATE_IN);
 if(r){r->a=record;r->caller=caller;r->selector=requested;r->flags=flags;r->thread=GetCurrentThreadId();r->ticket=r->sequence;r->parent=upr_current;
  r->relation=upr_is_match_state(s,record)?UPR_REL_MATCH:UPR_REL_FOREIGN;if(r->parent)r->code|=UPR_F_NESTED;
  if(requested==s->trigger&&r->relation==UPR_REL_MATCH&&!s->trigger_latched){r->code|=UPR_F_TRIGGER;s->trigger_latched=1;}
  upr_row_status(r,st);if(st)r->owner=st->claims;
  ticket=r->sequence;++s->arrivals;++s->open_state;if(r->relation==UPR_REL_MATCH)++s->matching;else ++s->foreign;if(r->parent)++s->nested;}
 upr_unlock();return ticket;
}
static void upr_state_route(unsigned ticket,unsigned code)
{
 UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_STATE_IN){s->missing=1;s->complete=0;upr_unlock();return;}
 r=upr_row(UPR_ROUTE);if(r){r->ticket=ticket;r->code=code;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
static void upr_state_out(unsigned ticket,unsigned normal)
{
 UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_STATE_IN||!s->open_state||s->rows[ticket-1].thread!=GetCurrentThreadId()){s->missing=1;s->complete=0;upr_unlock();return;}
 --s->open_state;if(!normal)s->exception=1;
 if((s->rows[ticket-1].code&UPR_F_TRIGGER)&&!s->returned)s->returned=1;
 r=upr_row(normal?UPR_STATE_OUT:UPR_STATE_EXC);if(r){r->ticket=ticket;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
static unsigned upr_apply_in(uint64_t manager,uint32_t owner,uint32_t selection,uint64_t caller,const UprStatus* st)
{
 unsigned ticket=0;UprStore* s;UprRow* r;
 if(!upr_lock())return 0;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return 0;}
 r=upr_row(UPR_APPLY_IN);
 if(r){r->a=manager;r->b=s->envelope.record;r->caller=caller;r->owner=owner;r->selector=selection;r->thread=GetCurrentThreadId();r->ticket=r->sequence;r->parent=upr_current;
  r->flags=UPR_F_CORRELATED_RECORD;if(r->parent)r->flags|=UPR_F_NESTED;
  upr_row_status(r,st);if(st)r->code=st->claims;
  r->relation=(r->thread==s->envelope.thread&&owner==s->envelope.owner&&manager==s->envelope.manager&&caller==s->envelope.apply_caller)?UPR_REL_MATCH:UPR_REL_FOREIGN;
  ticket=r->sequence;++s->arrivals;++s->open_apply;if(r->relation==UPR_REL_MATCH)++s->matching;else ++s->foreign;if(r->parent)++s->nested;}
 upr_unlock();return ticket;
}
static void upr_apply_out(unsigned ticket,unsigned normal)
{
 UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_APPLY_IN||!s->open_apply||s->rows[ticket-1].thread!=GetCurrentThreadId()){s->missing=1;s->complete=0;upr_unlock();return;}
 --s->open_apply;if(!normal)s->exception=1;
 r=upr_row(normal?UPR_APPLY_OUT:UPR_APPLY_EXC);if(r){r->ticket=ticket;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
static unsigned upr_hist_in(uint64_t record,uint32_t requested,uint32_t reset,unsigned kind,uint64_t observed_return)
{
 unsigned ticket=0;UprStore* s;UprRow* r;
 if(!upr_lock())return 0;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return 0;}
 r=upr_row(UPR_HIST_IN);
 if(r){r->a=record;r->caller=observed_return;r->selector=requested;r->flags=reset;r->extra=kind;r->thread=GetCurrentThreadId();r->ticket=r->sequence;r->parent=upr_current;
  r->relation=upr_is_match_state(s,record)?UPR_REL_MATCH:UPR_REL_FOREIGN;ticket=r->sequence;++s->history_attempts;++s->open_hist;}
 upr_unlock();return ticket;
}
static void upr_hist_note(unsigned code,unsigned result,uint32_t first,uint32_t second)
{
 unsigned ticket=upr_current;UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_HIST_IN||s->rows[ticket-1].thread!=GetCurrentThreadId()){upr_unlock();return;}
 r=upr_row(UPR_HIST_NOTE);if(r){r->ticket=ticket;r->code=code;r->flags=result;r->owner=first;r->selector=second;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
/* Copy of EIF's OWN memory after the helper's result: the recent reference's handle fields and the recent/weapon SELECTOR values. Not a native readback; not a member identity. */
static void upr_hist_ref(uint64_t serial,uint64_t incarnation,uint64_t registration,uint32_t recent_selector,uint32_t weapon_selector)
{
 unsigned ticket=upr_current;UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_HIST_IN||s->rows[ticket-1].thread!=GetCurrentThreadId()){upr_unlock();return;}
 r=upr_row(UPR_HIST_REF);if(r){r->ticket=ticket;r->a=serial;r->b=incarnation;r->aux=registration;r->owner=recent_selector;r->selector=weapon_selector;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
static void upr_hist_out(unsigned ticket,unsigned normal)
{
 UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_HIST_IN||!s->open_hist||s->rows[ticket-1].thread!=GetCurrentThreadId()){s->missing=1;s->complete=0;upr_unlock();return;}
 --s->open_hist;if(!normal)s->exception=1;
 r=upr_row(normal?UPR_HIST_OUT:UPR_HIST_EXC);if(r){r->ticket=ticket;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
/* R399. One PAIR_RESULT per pair-visited raw state invocation: the CURRENT scope must be that invocation's open STATE_IN (any other linkage is ambiguous: missing=1, window denied).
 * Nothing here evaluates a gate predicate: the exit label and the already-produced pair_return reason are passed in by the source branch that actually returned. */
static void upr_pair_result(unsigned exit_label,unsigned reason_known,unsigned reason,unsigned result,const UprStatus* st)
{
 unsigned ticket=upr_current;UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_STATE_IN||s->rows[ticket-1].thread!=GetCurrentThreadId()||!s->open_state){s->missing=1;s->complete=0;upr_unlock();return;}
 r=upr_row(UPR_PAIR_RESULT);
 if(r){r->ticket=ticket;r->code=exit_label;r->relation=reason_known?reason:0;r->flags=result?1u:0u;r->thread=GetCurrentThreadId();
  if(st){r->owner=st->bits|(reason_known?UPR_B_REASON_KNOWN:0);r->selector=st->claims;r->extra=st->state_calls;r->parent=st->apply_calls;r->aux=st->token;}}
 upr_unlock();
}
/* PREP_CAPTURE / APPLY_CAPTURE: a scalar phase tag whose parent is the open raw invocation. The returned mark is saved beside the existing diagnostic snapshot; seq 0 = association unavailable. */
static UprMark upr_phase_mark(unsigned kind,const UprStatus* st)
{
 UprMark m={0,0,0};unsigned parent=upr_current;UprStore* s;UprRow* r;
 if(!parent||!upr_lock())return m;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return m;}
 if(parent>s->count||(s->rows[parent-1].kind!=UPR_STATE_IN&&s->rows[parent-1].kind!=UPR_APPLY_IN)||s->rows[parent-1].thread!=GetCurrentThreadId()){s->missing=1;s->complete=0;upr_unlock();return m;}
 r=upr_row(kind);
 if(r){r->ticket=r->sequence;r->parent=parent;r->thread=GetCurrentThreadId();
  if(st){r->owner=st->bits;r->extra=st->state_calls;r->selector=st->apply_calls;r->aux=st->token;}
  m.window=s->window;m.seq=r->sequence;m.invocation=parent;}
 upr_unlock();return m;
}
/* ORIGINAL boundary: IN immediately precedes the unchanged call expression; the matching OUT/EXC is written from the same finally. An exception also flags the window (existing rule). */
static unsigned upr_orig_in(unsigned path,uint32_t selection)
{
 unsigned ticket=0;UprStore* s;UprRow* r;
 if(!upr_lock())return 0;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return 0;}
 r=upr_row(UPR_ORIG_IN);
 if(r){r->ticket=r->sequence;r->parent=upr_current;r->code=path;r->selector=selection;r->thread=GetCurrentThreadId();ticket=r->sequence;++s->open_orig;}
 upr_unlock();return ticket;
}
static void upr_orig_out(unsigned ticket,unsigned normal)
{
 UprStore* s;UprRow* r;if(!ticket||!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 if(ticket>s->count||s->rows[ticket-1].kind!=UPR_ORIG_IN||!s->open_orig||s->rows[ticket-1].thread!=GetCurrentThreadId()){s->missing=1;s->complete=0;upr_unlock();return;}
 --s->open_orig;if(!normal)s->exception=1;
 r=upr_row(normal?UPR_ORIG_OUT:UPR_ORIG_EXC);if(r){r->ticket=ticket;r->thread=GetCurrentThreadId();}
 upr_unlock();
}
/* R421: ONE kind7 refusal record. Recorded only when the existing guard branch returned XR_REFUSE for XR_APPLY_CURRENT while the window is OPEN. ticket = the innermost recorder ticket open on this
 * thread at that moment (0 = none); the first record per (ticket,thread) wins and later refusals under the same ticket are NOT recorded (the saved text says so). stage = the last producer predicate
 * marked before the refusal was returned; member/registration are copied only when a unique member was selected. No clock, read, SDK call or log is added. */
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
#define UPR_IDENT_STORE(r) ((r)->aux=ident_site,(r)->b=ident_last)
static void upr_guard_refusal(unsigned stage,unsigned member_plus_one,uint64_t registration,uint32_t requested,unsigned ident_site,unsigned ident_last)
#else
#define UPR_IDENT_STORE(r) ((void)0)
static void upr_guard_refusal(unsigned stage,unsigned member_plus_one,uint64_t registration,uint32_t requested)
#endif
{
 unsigned ticket=upr_current,i,thread=GetCurrentThreadId();UprStore* s;UprRow* r;
 if(!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 for(i=0;i<s->count;++i)if(s->rows[i].kind==UPR_GUARD_REFUSAL&&s->rows[i].ticket==ticket&&s->rows[i].thread==thread){upr_unlock();return;}
 r=upr_row(UPR_GUARD_REFUSAL);
 if(r){r->ticket=ticket;r->code=stage;r->selector=requested;r->thread=thread;UPR_IDENT_STORE(r);if(member_plus_one){r->flags=1;r->owner=member_plus_one-1u;r->a=registration;}}
 upr_unlock();
}
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
/* R515: ONE row per (ticket,thread) for the existing A95007/XR_ACTION query (pair_bridge_prepare kind XR_ACTION), written after the query's result is final and only while the window is OPEN. ticket = the innermost recorder
 * ticket open on this thread when the query returned (0 = none): inside the native state original that is the ORIGINAL_IN ticket (UPR_ORIG_CALL pushes it), whose parent is the raw STATE_IN. The writer copies scalars the production code
 * already evaluated: result (the value pair_bridge_prepare returns), the last marked stage, the selector the existing pair read returned, the selected member index/registration, EIF's own memory copies of the member identity
 * (the registered evidence entity and the selection entry's captured member), and RBX before/after. It reads no game memory, clock or SDK, takes no action and feeds no decision. Later queries under the same ticket are NOT recorded. */
static void upr_action_query(unsigned stage,unsigned member_plus_one,uint64_t registration,unsigned sel_known,unsigned sel,uint32_t expected_registered,uint32_t expected_entry,uint64_t rbx_in,uint64_t rbx_out,unsigned result)
{
 unsigned ticket=upr_current,i,thread=GetCurrentThreadId();UprStore* s;UprRow* r;
 if(!upr_lock())return;s=&upr.s;
 if(s->state!=UPR_S_OPEN){upr_unlock();return;}
 for(i=0;i<s->count;++i)if(s->rows[i].kind==UPR_ACTION_QUERY&&s->rows[i].ticket==ticket&&s->rows[i].thread==thread){upr_unlock();return;}
 r=upr_row(UPR_ACTION_QUERY);
 if(r){r->ticket=ticket;r->code=stage;r->relation=result;r->selector=sel;r->thread=thread;r->flags=(sel_known?UPR_AQ_SEL_KNOWN:0u)|(member_plus_one?UPR_AQ_MEMBER_SELECTED:0u)|(rbx_in!=rbx_out?UPR_AQ_RBX_WRITTEN:0u);
  r->owner=member_plus_one?member_plus_one-1u:0xffffffffu;r->a=(uint64_t)expected_registered|((uint64_t)expected_entry<<32);r->b=rbx_in;r->caller=rbx_out;r->aux=registration;}
 upr_unlock();
}
#endif
#if UPR_HUD_DRAW
/* R431 HUD_DRAW rows. Every function copies caller-supplied scalars that the production code ALREADY evaluated; none reads game memory, the clock, the SDK or any other state, and none feeds a decision.
 * Rows are written only while the window is OPEN, only for the member the BIND row named (row 0), and each of DEFER / PRODUCER / CONSUMER is recorded at most once. A lock failure is the existing
 * lost-store signal (the window cannot certify). The four added rows share the existing 32-row cap. */
static volatile LONG upr_hud_live;   /* 1 only while a bound HUD_DRAW scope can still record a row; read with one interlocked load by every tap */
static int upr_hud_find(const UprStore* s,unsigned kind){unsigned i;for(i=0;i<s->count;++i)if(s->rows[i].kind==kind)return 1;return 0;}
static int upr_hud_bound(const UprStore* s,uint32_t selector){return s->state==UPR_S_OPEN&&s->count&&s->rows[0].kind==UPR_HUD_BIND&&s->rows[0].selector==selector;}
static int upr_hud_bind(const UprEnvelope* env,uint64_t token,uint64_t request_tick,uint32_t requested,uint32_t outgoing,uint64_t expected_caller)
{
 UprRow* r;
 if(!upr_open(UPR_W_ARM,env,requested,request_tick))return 0;       /* trigger = the requested selector: the existing MATCH state bracket latches it */
 if(!upr_lock())return 1;
 r=upr_row(UPR_HUD_BIND);
 if(r)InterlockedExchange(&upr_hud_live,1);
 if(r){r->ticket=r->sequence;r->a=token;r->b=request_tick;r->caller=expected_caller;r->aux=env->registration;r->selector=requested;r->owner=outgoing;r->code=1;r->thread=GetCurrentThreadId();}
 upr_unlock();return 1;
}
static void upr_hud_defer(uint32_t selector,uint64_t token,unsigned selection_state)
{
 UprRow* r;if(!InterlockedCompareExchange(&upr_hud_live,0,0)||!upr_lock())return;
 if(upr_hud_bound(&upr.s,selector)&&!upr_hud_find(&upr.s,UPR_HUD_DEFER)&&!upr_hud_find(&upr.s,UPR_HUD_PRODUCER)){
  r=upr_row(UPR_HUD_DEFER);if(r){r->ticket=r->sequence;r->a=token;r->selector=selector;r->flags=selection_state;r->code=1;r->thread=GetCurrentThreadId();}
 }
 upr_unlock();
}
static void upr_hud_producer(uint32_t selector,uint64_t incarnation,uint64_t serial,uint32_t owner_id,unsigned outcome,int mp_ret,uint64_t rev_before,uint64_t rev_after,uint64_t captured,uint64_t finished,uint32_t max_age,uint64_t registration,unsigned ev,unsigned ps UPR_LEASE_PPARAM)
{
 UprRow* r;if(!InterlockedCompareExchange(&upr_hud_live,0,0)||!upr_lock())return;   /* the live check comes BEFORE the lock: an early return must never leave the recorder try-lock held */
 (void)rev_before;(void)max_age;
 if(upr_hud_bound(&upr.s,selector)&&incarnation==upr.s.envelope.incarnation&&serial==upr.s.envelope.serial){
  unsigned i;UprRow* first=NULL;
  for(i=0;i<upr.s.count;++i)if(upr.s.rows[i].kind==UPR_HUD_PRODUCER){first=&upr.s.rows[i];break;}
  if(!first){
   r=upr_row(UPR_HUD_PRODUCER);
   /* first evaluated outcome (frozen) + the latest one (updated in place until the first consumer decision is recorded): ticket = later evaluations counted, caller = latest revision word, relation = latest outcome */
   if(r){r->ticket=0;r->a=rev_after;r->b=captured;r->caller=rev_after;r->aux=registration;r->selector=selector;r->owner=owner_id;r->code=outcome;r->relation=outcome;r->flags=mp_ret<0?0u:(1u|(mp_ret?2u:0u));
         r->parent=(uint32_t)(finished>=captured?finished-captured:0);r->extra=(ev<<16)|(ps&0xffffu);r->thread=GetCurrentThreadId();UPR_LEASE_PRODUCER_FIRST()}
  }else if(!upr_hud_find(&upr.s,UPR_HUD_CONSUMER)){++first->ticket;first->caller=rev_after;first->relation=outcome;UPR_LEASE_PRODUCER_LATEST()}
 }
 upr_unlock();
}
static void upr_hud_consumer(uint32_t mode,uint32_t owner,unsigned ev,unsigned ps,const UprHudSnap* hs,uint32_t selected,unsigned target_nonnull,unsigned commit,unsigned abnormal,unsigned phase,uint32_t confirmed UPR_LEASE_CPARAM)
{
 UprRow* r;unsigned outcome;if(!InterlockedCompareExchange(&upr_hud_live,0,0)||!upr_lock())return;
 if(upr_hud_bound(&upr.s,mode)&&owner==upr.s.envelope.owner&&upr_hud_find(&upr.s,UPR_HUD_PRODUCER)&&!upr_hud_find(&upr.s,UPR_HUD_CONSUMER)){   /* a lookup for another owner is not this identity: it neither records nor spends the row */
  outcome=abnormal?UPR_HC_ABNORMAL:commit?UPR_HC_COMMITTED:!hs->consumed?UPR_HC_NOT_ADMITTED:!hs->result?UPR_HC_CONSUME_REFUSED:phase<4u?UPR_HC_TARGET_NULL:UPR_HC_POST_CHECK_REFUSED;   /* R433: phase 4 (post-check entered) is reached only with a record from the original */
  r=upr_row(UPR_HUD_CONSUMER);
  /* R433 field reuse (see mk433.py): ticket = low 32 bits of the post-check revision, selector = member the post-check confirmed (mode is rows[0].selector by the filter), relation = consume code | post code << 8. */
  if(r){r->ticket=(uint32_t)hs->post_seq;r->a=hs->seq;r->b=hs->captured;r->caller=hs->now;r->aux=hs->max;r->selector=confirmed;r->owner=owner;r->code=outcome;r->relation=(hs->code&0xffu)|((hs->post_code&0xffu)<<8);r->parent=selected;
        r->flags=(hs->consumed?1u:0)|(hs->result?2u:0)|(target_nonnull?8u:0)|(commit?16u:0)|(abnormal?32u:0)|(hs->post_called?64u:0)|(hs->post_result?128u:0)|((phase&7u)<<8);r->extra=(ev<<16)|(ps&0xffffu);r->thread=GetCurrentThreadId();InterlockedExchange(&upr_hud_live,0);UPR_LEASE_CONSUMER_SIDE(ev)}   /* the single consumer row is written: nothing more to record */
 }
 upr_unlock();
}
#endif
/* ---- owner tick: seal, format (under the lock), hand off (outside it), preserve ---- */
typedef int (*UprSink)(void*,const char*);                      /* returns nonzero when the line was handed off; says nothing about delivery */
#if UPR_HUD_LEASE
/* R440: lease suffix appended to the existing producer/consumer row line. Fixed grammar; NONE/NOT_EVALUATED/NOT_REACHED are explicit, never blank. The lease generation is NOT the publication revision. */
static const char* upr_lease_grant_name(unsigned v){return v==UPR_LG_NEW?"NEW_GENERATION":v==UPR_LG_KEPT?"KEPT_GENERATION":v==UPR_LG_GUARD_REFUSED?"GUARD_REFUSED":v==UPR_LG_RACED_REVOKE?"RACED_REVOKE":v==UPR_LG_REVOKED?"REVOKED":v==UPR_LG_NOT_EVALUATED?"NOT_EVALUATED":"?";}
static int upr_lease_format(char* out,size_t size,const UprStore* s,unsigned kind)
{
 const UprLeaseSide* z=&s->lease;char g1[24],g2[24];
 if(kind==UPR_HUD_PRODUCER){
  if(z->first_state==UPR_LG_NEW||z->first_state==UPR_LG_KEPT||z->first_state==UPR_LG_RACED_REVOKE)_snprintf_s(g1,sizeof g1,_TRUNCATE,"%llu",(unsigned long long)z->first_gen);else strcpy_s(g1,sizeof g1,"NONE");
  if(z->latest_state==UPR_LG_NEW||z->latest_state==UPR_LG_KEPT||z->latest_state==UPR_LG_RACED_REVOKE)_snprintf_s(g2,sizeof g2,_TRUNCATE,"%llu",(unsigned long long)z->latest_gen);else strcpy_s(g2,sizeof g2,"NONE");
  return _snprintf_s(out,size,_TRUNCATE," lease_grant_first=%s lease_generation_first=%s lease_grant_latest=%s lease_generation_latest=%s",upr_lease_grant_name(z->first_state),g1,upr_lease_grant_name(z->latest_state),g2);
 }
 if(z->admit_sampled)_snprintf_s(g1,sizeof g1,_TRUNCATE,"%llu",(unsigned long long)z->admit_gen);else strcpy_s(g1,sizeof g1,"NONE");
 if(z->post_evaluated&&z->branch==UPR_LB_FOREIGN_LEASE)_snprintf_s(g2,sizeof g2,_TRUNCATE,"%llu",(unsigned long long)z->post_gen);else strcpy_s(g2,sizeof g2,"NONE");
 return _snprintf_s(out,size,_TRUNCATE," lease_branch=%s lease_admit_result=%s lease_admit_generation=%s lease_post=%s lease_post_result=%s lease_post_generation=%s",
  z->branch==UPR_LB_OWNER_FULL?"OWNER_FULL":z->branch==UPR_LB_FOREIGN_LEASE?"FOREIGN_LEASE":"NOT_REACHED",z->branch?(z->admit_result?"1":"0"):"NONE",g1,z->post_evaluated?"EVALUATED":"NOT_EVALUATED",z->post_evaluated?(z->post_result?"1":"0"):"NONE",g2);
}
#endif
static const char* upr_kind_name(unsigned k)
{
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
 if(k==UPR_ACTION_QUERY)return "ACTION_QUERY";
#endif
 static const char* const n[]={"?","STATE_IN","STATE_OUT","STATE_EXC","APPLY_IN","APPLY_OUT","APPLY_EXC","STATE_ROUTE","HISTORY_IN","HISTORY_NOTE","HISTORY_EIF_MEMORY_COPY","HISTORY_OUT","HISTORY_EXC","END","PAIR_RESULT","PREP_CAPTURE","APPLY_CAPTURE","ORIGINAL_IN","ORIGINAL_OUT","ORIGINAL_EXC","GUARD_REFUSAL"};
#if UPR_HUD_DRAW
 if(k>=UPR_HUD_BIND&&k<=UPR_HUD_CONSUMER){static const char* const h[]={"HUD_BIND","HUD_DEFER","HUD_PRODUCER","HUD_CONSUMER"};return h[k-UPR_HUD_BIND];}
#endif
 return k<sizeof(n)/sizeof(n[0])?n[k]:"?";
}
static const char* upr_exit_name(unsigned x)
{
 static const char* const n[]={"?","DELEGATE","RETURN_CLAIM","RETURN_REFUSE","RETURN_EXPIRED","IDENTITY_CONSUME","RESUPPLY_CLAIM","BUSY_CONSUME","NO_PENDING_EXTRA_CONSUME","STOCK_DELEGATE","STOCK_REFUSE","SELECTION_CONSUME","PAIR_FORWARD_RETURN"};
 return x<sizeof(n)/sizeof(n[0])?n[x]:"?";
}
static const char* upr_path_name(unsigned p)
{
 static const char* const n[]={"?","RO_STATE_FAST","RO_STATE_OBS","ARM_STATE","ARM_APPLY","RETURN_STATE","RETURN_APPLY","APPLY_FAST","APPLY_ADMITTED","APPLY_PASSTHROUGH","PAIR_STOCK_APPLY"};
 return p<sizeof(n)/sizeof(n[0])?n[p]:"?";
}
static const char* upr_guard_stage_name(unsigned stage)
{
 static const char* const n[]={"?","PREP_ARGUMENTS","PAIR_IDENTITY","QUERY_PAIR_ARGUMENTS","DUPLICATE_SELECTION","NO_REGISTERED_MEMBER","QUERY_ARGUMENTS","SELECTOR_MISMATCH","MEMBER_DISABLED","STATE_MISSING","ENTRY_MISSING","CAPTURE_FN_MISSING","THREAD_FN_MISSING","THREAD_MISMATCH","CAPTURE_FAILED","SLOT_NOT_CURRENT","MANAGER_MISMATCH","OWNER_MISMATCH","ROW_SELECTOR_MISMATCH","ROWS_BASE_MISMATCH","DISPLACEMENT_OVERFLOW","ROW_MISMATCH","ENTRY_INACTIVE","ENTRY_INTERRUPTED","ENTRY_INCOMING","ENTRY_REGISTRATION","ENTRY_MANAGER","ENTRY_OWNER","ENTRY_ROW","FINAL_IDENTITY"};
 return stage<sizeof(n)/sizeof(n[0])?n[stage]:"?";
}
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
/* R467 helper labels (not official names). Operand 1 = pair_owner() (ready flag and owner thread), 2 = the cand.stopped flag read, 3.. = the later predicate terms in source order. */
static const char* const upr_ident_operand_names[]={"NONE","PAIR_OWNER","STOPPED_FLAG","SESSION_RUNTIME_RETIRED","SESSION_RETIRED","PAIR_BLOCKED","EPOCH","RUNTIME_ENABLED","RUNTIME_BLOCKED","BINDING_REGISTRY","BINDING_COUNT",
 "SELECTOR9_WITHDRAWN","SELECTOR10_WITHDRAWN","PICKUP_HANDLES","MEMBER0_HANDLE","MEMBER1_HANDLE","SLOT0_SELECTOR","SLOT1_SELECTOR","SLOT0_HANDLE","SLOT1_HANDLE","ACTIVE_CALL_PAIR_READY"};
static int upr_ident_suffix(char* out,size_t size,const UprRow* r)
{
 const unsigned stage=r->code,site=(unsigned)r->aux,last=(unsigned)r->b;const char* where;const char* order;
 if(stage!=2u&&stage!=29u)return _snprintf_s(out,size,_TRUNCATE," identity_site=NONE identity_operand=0 identity_operand_name=NONE identity_stop_order=NOT_APPLICABLE identity_scope=NONE");
 where=stage==2u?"PREP":"FINAL";
 if(site!=stage||last<1u||last>20u)return _snprintf_s(out,size,_TRUNCATE," identity_site=%s identity_operand=0 identity_operand_name=NONE identity_stop_order=UNKNOWN_NOT_OBSERVED identity_scope=QUERY_LOCAL_SOURCE_TIME",where);
 order=last==1u?"BEFORE_STOP_EVALUATION":last==2u?"STOP_EVALUATED_FAILED":"STOP_EVALUATED_CLEAR_OTHER_FIRST";
 return _snprintf_s(out,size,_TRUNCATE," identity_site=%s identity_operand=%u identity_operand_name=%s identity_stop_order=%s identity_scope=QUERY_LOCAL_SOURCE_TIME",where,last,upr_ident_operand_names[last],order);
}
#endif
static int upr_format(char* out,size_t size,const UprStore* s,const UprRow* r)
{
 char head[96];int n;
 _snprintf_s(head,sizeof(head),_TRUNCATE,"UPSTREAM-READOUT w=%u row=%u env=%08x kind=%s thr=%u",s->window,r->sequence,s->env_hash,upr_kind_name(r->kind),r->thread);
 switch(r->kind){
 case UPR_STATE_IN:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u parent=%u rel=%s trigger=%u nested=%u request_record_ptr=%llx requested=%u flags=%u caller=%llx bits=%u state_calls=%u apply_calls=%u entry_token=%llx claims=%u",head,r->ticket,r->parent,r->relation?"MATCH":"FOREIGN",!!(r->code&UPR_F_TRIGGER),!!(r->code&UPR_F_NESTED),(unsigned long long)r->a,r->selector,r->flags,(unsigned long long)r->caller,r->extra,(unsigned)(r->b&0xffffffffu),(unsigned)(r->b>>32),(unsigned long long)r->aux,r->owner);break;
 case UPR_APPLY_IN:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u parent=%u rel=%s manager=%llx owner=%u selection=%u caller=%llx record_argument=NONE envelope_record_CORRELATED=%llx bits=%u state_calls=%u apply_calls=%u entry_token=%llx claims=%u",head,r->ticket,r->parent,r->relation?"MATCH":"FOREIGN",(unsigned long long)r->a,r->owner,r->selector,(unsigned long long)r->caller,(unsigned long long)s->envelope.record,r->extra,(unsigned)(r->b&0xffffffffu),(unsigned)(r->b>>32),(unsigned long long)r->aux,r->code);break;
 case UPR_PAIR_RESULT:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u pair_return=%u exit=%s result=%u claims=%u bits=%u state_calls=%u apply_calls=%u entry_token=%llx",head,r->ticket,r->relation,upr_exit_name(r->code),r->flags,r->selector,r->owner,r->extra,r->parent,(unsigned long long)r->aux);break;
 case UPR_PREP_CAPTURE:case UPR_APPLY_CAPTURE:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u parent=%u bits=%u state_calls=%u apply_calls=%u entry_token=%llx",head,r->ticket,r->parent,r->owner,r->extra,r->selector,(unsigned long long)r->aux);break;
 case UPR_ORIG_IN:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u parent=%u path=%s selection=%u",head,r->ticket,r->parent,upr_path_name(r->code),r->selector);break;
 case UPR_ROUTE:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u route=%s",head,r->ticket,r->code==UPR_R_EARLY_FALLBACK?"EARLY_FALLBACK":r->code==UPR_R_OWNER_REFUSED?"OWNER_REFUSED":r->code==UPR_R_ROUTED?"ROUTED":"?");break;
 case UPR_HIST_IN:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u parent=%u rel=%s record=%llx requested=%u reset=%u helper_kind=%u observed_return=%llx",head,r->ticket,r->parent,r->relation?"MATCH":"FOREIGN",(unsigned long long)r->a,r->selector,r->flags,r->extra,(unsigned long long)r->caller);break;
 case UPR_HIST_NOTE:
  if(r->code==UPR_H_ENABLED)n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u helper_enabled=%u (0 = EIF history helper skipped)",head,r->ticket,r->flags);
  else if(r->code==UPR_H_GATE)n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u helper_gate=%s",head,r->ticket,r->flags==UPR_HG_READER?"READER_NOT_ADMITTED":r->flags==UPR_HG_SUSPENDED?"HISTORY_SUSPENDED":"UNKNOWN");
  else n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u hwh_result=%u (1=APPLIED 2=FAILED) hps_reads_total=%u hps_writes_total=%u native_history_readback=NONE",head,r->ticket,r->flags,r->owner,r->selector);
  break;
 case UPR_HIST_REF:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u recent_selector=%u weapon_selector=%u recent_handle_serial=%llu recent_handle_incarnation=%llu recent_registration=%llu source=EIF_MEMORY_COPY native_readback=NONE member_identity=NOT_CARRIED",head,r->ticket,r->owner,r->selector,(unsigned long long)r->a,(unsigned long long)r->b,(unsigned long long)r->aux);break;
 case UPR_GUARD_REFUSAL:
  if(r->flags)n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u guard_kind=7 stage=%u stage_name=%s requested=%u member_valid=1 member=%s registration=%llx later_refusals_in_ticket=NOT_RECORDED",head,r->ticket,r->code,upr_guard_stage_name(r->code),r->selector,r->owner==0?"C4":r->owner==1?"Silo":"?",(unsigned long long)r->a);
  else n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u guard_kind=7 stage=%u stage_name=%s requested=%u member_valid=0 member=NONE registration=NONE later_refusals_in_ticket=NOT_RECORDED",head,r->ticket,r->code,upr_guard_stage_name(r->code),r->selector);
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
  if(n>0&&(size_t)n<size){const int m=upr_ident_suffix(out+n,size-(size_t)n,r);n=m<0?-1:n+m;}   /* -1 = clipped: the caller's existing format-truncation rule applies */
#endif
  break;
#if UPR_HUD_DRAW
 case UPR_HUD_BIND:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u phase=PRE_ORIGINAL token=%llu request_tick=%llu requested=%u outgoing=%u registration=%llx expected_apply_caller=%llx (EXPECTED metadata, not an observed arrival)",head,r->ticket,(unsigned long long)r->a,(unsigned long long)r->b,r->selector,r->owner,(unsigned long long)r->aux,(unsigned long long)r->caller);break;
 case UPR_HUD_DEFER:
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u defer=PENDING_AT_OWNER_TICK token=%llu selector=%u selection_state=%u publication=NOT_REACHED",head,r->ticket,(unsigned long long)r->a,r->selector,r->flags);break;
 case UPR_HUD_PRODUCER:
  n=_snprintf_s(out,size,_TRUNCATE,"%s renewals_before_consumer=%u outcome=%s mp_publish=%s age_at_publish=%u revision_after=%llu captured_tick=%llu latest_revision=%llu latest_outcome=%s registration=%llx selector=%u owner=%u gates_evaluated=%x gates_passed=%x",head,r->ticket,
   r->code==UPR_HP_PUBLISHED?"PUBLISHED":r->code==UPR_HP_MP_REFUSED?"MP_PUBLISH_REFUSED":r->code==UPR_HP_WITHDRAWN_BEFORE_PUBLISH?"WITHDRAWN_BEFORE_PUBLISH":r->code==UPR_HP_WITHDRAWN_AFTER_CAPTURE?"WITHDRAWN_AFTER_CAPTURE":"?",
   !(r->flags&1)?"NOT_CALLED":(r->flags&2)?"RETURNED_1":"RETURNED_0",r->parent,(unsigned long long)r->a,(unsigned long long)r->b,(unsigned long long)r->caller,
   r->relation==UPR_HP_PUBLISHED?"PUBLISHED":r->relation==UPR_HP_MP_REFUSED?"MP_PUBLISH_REFUSED":r->relation==UPR_HP_WITHDRAWN_BEFORE_PUBLISH?"WITHDRAWN_BEFORE_PUBLISH":r->relation==UPR_HP_WITHDRAWN_AFTER_CAPTURE?"WITHDRAWN_AFTER_CAPTURE":"?",
   (unsigned long long)r->aux,r->selector,r->owner,r->extra>>16,r->extra&0xffffu);UPR_LEASE_FMT(UPR_HUD_PRODUCER)break;
 case UPR_HUD_CONSUMER:
  n=_snprintf_s(out,size,_TRUNCATE,"%s outcome=%s mode=%u owner=%u gates_evaluated=%x gates_passed=%x consume=%s consume_code=%u read_revision=%llu read_captured=%llu read_now=%llu read_max_age=%llu selected=%u target_record=%s commit=%u abnormal=%u phase=%s post_check=%s post_code=%u post_read_revision_low32=%u post_confirmed=%u",head,
   r->code==UPR_HC_COMMITTED?"COMMITTED":r->code==UPR_HC_NOT_ADMITTED?"NOT_ADMITTED_BEFORE_CONSUME":r->code==UPR_HC_CONSUME_REFUSED?"CONSUME_REFUSED":r->code==UPR_HC_TARGET_NULL?"TARGET_NULL_AFTER_ADMIT":r->code==UPR_HC_POST_CHECK_REFUSED?"POST_CHECK_REFUSED":r->code==UPR_HC_ABNORMAL?"ABNORMAL":"?",
   s->rows[0].selector,r->owner,r->extra>>16,r->extra&0xffffu,!(r->flags&1)?"NOT_CALLED":(r->flags&2)?"RETURNED_1":"RETURNED_0",r->relation&0xffu,(unsigned long long)r->a,(unsigned long long)r->b,(unsigned long long)r->caller,(unsigned long long)r->aux,r->parent,(r->flags&8)?"NONNULL":"NULL",!!(r->flags&16),!!(r->flags&32),
   ((r->flags>>8)&7u)==0?"NONE":((r->flags>>8)&7u)==1?"CONSUME_STAGE_DONE":((r->flags>>8)&7u)==2?"ORIGINAL_CALLED":((r->flags>>8)&7u)==3?"ORIGINAL_RETURNED":((r->flags>>8)&7u)==4?"POST_CHECK_ENTERED":((r->flags>>8)&7u)==5?"POST_CHECK_DONE":"?",
   !(r->flags&64)?"NOT_CALLED":(r->flags&128)?"RETURNED_1":"RETURNED_0",(r->relation>>8)&0xffu,r->ticket,r->selector);UPR_LEASE_FMT(UPR_HUD_CONSUMER)break;
#endif
 default:
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
  if(r->kind==UPR_ACTION_QUERY){
   n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u query=ACTION_A95007 result=%s stage=%u stage_name=%s selector_known=%u current_selector=%u member_selected=%u member=%s registration=%llx expected_registered=%u expected_entry=%u rbx_in=%llx rbx_out=%llx rbx_written=%u source=EIF_MEMORY_COPY_AND_QUERY_LOCAL native_readback=NONE later_queries_in_ticket=NOT_RECORDED",
    head,r->ticket,r->relation==0u?"NATIVE_PASS_THROUGH":r->relation==1u?"EXTRA_MEMBER_PROVIDED":r->relation==2u?"REFUSED":"?",r->code,upr_guard_stage_name(r->code),!!(r->flags&UPR_AQ_SEL_KNOWN),r->selector,!!(r->flags&UPR_AQ_MEMBER_SELECTED),
    !(r->flags&UPR_AQ_MEMBER_SELECTED)?"NONE":r->owner==0?"C4":r->owner==1?"Silo":"?",(unsigned long long)r->aux,(unsigned)(r->a&0xffffffffu),(unsigned)(r->a>>32),(unsigned long long)r->b,(unsigned long long)r->caller,!!(r->flags&UPR_AQ_RBX_WRITTEN));
   break;
  }
#endif
  n=_snprintf_s(out,size,_TRUNCATE,"%s ticket=%u",head,r->ticket);break;
 }
 return n;
}
static int upr_format_footer(char* out,size_t size,const UprStore* s)
{
 /* Compact on purpose: the full envelope plus every counter must fit one 640-byte logger line at its maximum values (checked by unit C12).
  * Legend: ok=complete ret=returned ovf=overflow miss=missing lost=lost-store clkbad=clock-went-back exc=exception ftrunc=format-truncated arr=arrivals match/frn=matching/foreign
  * nest=nested hist=history-scopes hash=row-hash env=envelope-digest ses/inc/ser/reg=session/incarnation/serial/registration rec/mgr/apc=record/manager/apply-caller (hex)
  * own/idx/mem/thr/att/src=owner/index/member/thread/attempt/source rh/rr=ROW handoff results (all rows of this window; the footer's own result cannot appear in itself) idl=identity-lost. */
 const UprEnvelope* e=&s->envelope;
 return _snprintf_s(out,size,_TRUNCATE,"UPSTREAM-READOUT-END w=%u trig=%u rows=%u ok=%u ret=%u ovf=%u miss=%u lost=%u clkbad=%u exc=%u ftrunc=%u arr=%u match=%u frn=%u nest=%u hist=%u idl=%u tu=%u hash=%08x env=%08x "
  "ses=%llx inc=%llx ser=%llx reg=%llx rec=%llx mgr=%llx apc=%llx own=%x idx=%x mem=%x thr=%x att=%x src=%x rh=%u rr=%u delivery=ROWS_HANDOFF_RESULTS_FOOTER_AND_RECEIPT_UNKNOWN",
  s->window,s->trigger,s->count,s->complete,s->returned,s->overflow,s->missing,s->contended,s->clock_bad,s->exception,s->format_trunc,s->arrivals,s->matching,s->foreign,s->nested,s->history_attempts,s->identity_lost,s->timing_unknown,s->hash,s->env_hash,
  (unsigned long long)e->session,(unsigned long long)e->incarnation,(unsigned long long)e->serial,(unsigned long long)e->registration,(unsigned long long)e->record,(unsigned long long)e->manager,(unsigned long long)e->apply_caller,
  e->owner,e->index,e->member,e->thread,e->attempt,e->source,s->rows_handed,s->rows_refused);
}
static void upr_tick(uint64_t now,UprSink sink,void* user)
{
 UprStore* s;LONG pending;unsigned row_count=0,i,footer_pending=0;
 if(!upr_lock())return;s=&upr.s;
 if(GetCurrentThreadId()!=s->envelope.thread){upr_unlock();return;}
 if(s->state==UPR_S_OPEN){
  unsigned no_trigger;
  if(s->returned&&!s->return_tick){
   s->return_tick=now?now:1;                                      /* stamped by the first owner tick after the return (no clock read inside a callback) */
   /* The nominal 30 s trigger limit is only polled by owner ticks. If the first tick that sees the return is already >= 30 s after opening, the callback may have run before or
    * after the 30 s mark and the recorder cannot tell: that is UNKNOWN timing, never a healthy record. No gameplay deadline and no callback clock read is added. */
   if(now>=s->open_tick&&now-s->open_tick>=UPR_NO_TRIGGER_MS){s->timing_unknown=1;s->complete=0;}
  }
  no_trigger=!s->returned&&now>=s->open_tick&&now-s->open_tick>=UPR_NO_TRIGGER_MS;
  if(!s->returned&&!no_trigger){upr_unlock();return;}
  if(s->returned){
   if(now<s->return_tick){s->clock_bad=1;s->complete=0;upr_unlock();return;}
   if(now-s->return_tick<UPR_WINDOW_MS){upr_unlock();return;}
  }
  if(s->open_state||s->open_apply||s->open_hist||s->open_orig){s->missing=1;s->complete=0;upr_unlock();return;}
  pending=InterlockedOr(&upr.attempts,(LONG)0x80000000u);
  if((pending&0x7fffffff)!=1)s->missing=1;
  s->end_tick=now;(void)upr_row(UPR_END);
  s->contended=(unsigned)InterlockedCompareExchange(&upr.lost,0,0);
  s->complete=s->returned&&!s->overflow&&!s->missing&&!s->contended&&!s->clock_bad&&!s->exception&&!s->identity_lost&&!s->timing_unknown;
  s->state=UPR_S_SEALED;
 }
 if(s->state==UPR_S_SEALED&&sink){
  while(s->drained<s->count&&row_count<UPR_DRAIN_PER_TICK){
   const UprRow* r=&s->rows[s->drained];
   if(upr_format(upr_batch[row_count],UPR_LINE_MAX,s,r)<0){s->format_trunc=1;s->complete=0;}
   s->hash=upr_fnv(s->hash,r,sizeof(*r));++s->drained;++row_count;
  }
  footer_pending=s->drained==s->count&&!s->footer_done;
 }
 upr_unlock();
 for(i=0;i<row_count;++i){                                        /* rows: sink outside the lock; the batch is owner-thread private */
  const int handed=sink(user,upr_batch[i]);
  if(upr_lock()){if(handed){++upr.s.handed;++upr.s.rows_handed;}else{++upr.s.sink_refused;++upr.s.rows_refused;}upr_unlock();}
 }
 if(footer_pending){
  int formatted=0;
  if(upr_lock()){                                                  /* the footer is formatted AFTER every row's handoff result is known, so it states them */
   UprStore* t=&upr.s;
   if(upr_format_footer(upr_batch[0],UPR_LINE_MAX,t)<0){t->format_trunc=1;t->complete=0;}else formatted=1;
   t->footer_done=1;upr_unlock();
  }
  if(formatted){
   const int handed=sink(user,upr_batch[0]);
   if(upr_lock()){UprStore* t=&upr.s;if(handed){++t->handed;t->footer_ok=1;}else ++t->sink_refused;upr_unlock();}
  }
  if(upr_lock()){
   UprStore* t=&upr.s;UprPreserved* p=&t->preserved[t->window];
   p->valid=1;p->count=t->count;p->complete=t->complete;
   p->flags=(t->overflow?1u:0)|(t->missing?2u:0)|(t->contended?4u:0)|(t->exception?8u:0)|(t->format_trunc?16u:0)|(t->identity_lost?32u:0)|(t->timing_unknown?64u:0);
   p->hash=t->hash;p->arrivals=t->arrivals;p->return_tick=t->return_tick;p->end_tick=t->end_tick;p->handed=t->handed;p->sink_refused=t->sink_refused;p->env_hash=t->env_hash;
   p->rows_handed=t->rows_handed;p->rows_refused=t->rows_refused;p->footer_ok=t->footer_ok;
   if(t->sink_refused||!t->footer_ok)p->complete=0;               /* a refused or missing handoff makes the saved record unprovable as evidence */
   t->state=UPR_S_PRESERVED;upr_unlock();
  }
 }
}
/* "Final" = the window is complete AND every row and the footer were handed to the sink with success. Even then it proves a handoff, not that the log persisted it:
 * an absence claim additionally needs the offline saved-log validator to accept the saved file. */
static int upr_final_ok(unsigned window)
{
 const UprPreserved* p;
 if(window>=UPR_WINDOWS)return 0;
 p=&upr.s.preserved[window];
 return p->valid&&p->complete&&!p->flags&&p->rows_handed==p->count&&!p->rows_refused&&p->footer_ok;
}
static int upr_snapshot(UprStore* out){if(!out||!upr_lock())return 0;*out=upr.s;out->contended|=(unsigned)InterlockedCompareExchange(&upr.lost,0,0);upr_unlock();return 1;}

#define UPR_STATE_BEGIN(record,requested,flags,caller) UprStatus upr_status={0};upr_status_fill(&upr_status);const unsigned upr_prior=upr_prior_ticket(),upr_ticket=upr_state_in((uint64_t)(uintptr_t)(record),requested,flags,caller,&upr_status);upr_push(upr_ticket);
#define UPR_STATE_ROUTE(code) upr_state_route(upr_ticket,code);
#define UPR_STATE_FINISH() upr_reason_drop(upr_ticket);upr_state_out(upr_ticket,!AbnormalTermination());upr_push(upr_prior);
#define UPR_APPLY_BEGIN(manager,owner,selection,caller) UprStatus upr_status={0};upr_status_fill(&upr_status);const unsigned upr_prior=upr_prior_ticket(),upr_ticket=upr_apply_in((uint64_t)(uintptr_t)(manager),owner,selection,caller,&upr_status);upr_push(upr_ticket);
#define UPR_APPLY_FINISH() upr_apply_out(upr_ticket,!AbnormalTermination());upr_push(upr_prior);
#define UPR_HIST_BEGIN(record,requested,reset,kind,caller) const unsigned upr_prior=upr_prior_ticket(),upr_ticket=upr_hist_in((uint64_t)(uintptr_t)(record),requested,reset,kind,caller);upr_push(upr_ticket);
#define UPR_HIST_NOTE(code,result,first,second) upr_hist_note(code,(unsigned)(result),first,second);
#define UPR_HIST_REF(serial,incarnation,registration,recent_selector,weapon_selector) upr_hist_ref(serial,incarnation,registration,recent_selector,weapon_selector);
#define UPR_HIST_FINISH() upr_hist_out(upr_ticket,!AbnormalTermination());upr_push(upr_prior);
/* R399 taps. UPR_ORIG_CALL wraps the UNCHANGED call expression; PAIR_* are used only in pair_state; marks are saved beside the existing diagnostic snapshots. */
#define UPR_ORIG_CALL(path,selection,call) do{const unsigned upr_op=upr_prior_ticket(),upr_ot=upr_orig_in((path),(selection));upr_push(upr_ot);__try{call;}__finally{upr_orig_out(upr_ot,!AbnormalTermination());upr_push(upr_op);}}while(0)
#define UPR_PAIR_DECL unsigned upr_pr=0,upr_pk=0;int upr_pv=0;const unsigned upr_pt=upr_prior_ticket();
#define UPR_PAIR_NOTE(call) ((upr_pv=(call)),upr_pair_note(&upr_pr,&upr_pk,upr_pv,upr_pt))
#define UPR_REASON(value) upr_reason_set(value);
#define UPR_PAIR_RET(exit_label,value) do{const int upr_rv=(value);UprStatus upr_rs={0};upr_status_fill(&upr_rs);upr_pair_result((exit_label),upr_pk,upr_pr,upr_rv?1u:0u,&upr_rs);return upr_rv;}while(0)
#define UPR_MARK(kind,mark) do{UprStatus upr_ms={0};upr_status_fill(&upr_ms);(mark)=upr_phase_mark((kind),&upr_ms);}while(0)
static int upr_pair_note(unsigned* reason,unsigned* known,int value,unsigned ticket){*known=upr_reason_get(ticket,reason);return value;}
/* R421: after the existing refusal branch only; kind7 only. R15 is the requested selector the producer itself evaluated (frame unchanged on every refusal path). */
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
#define UPR_GUARD_NOTE(kind,frame) if((kind)==XR_APPLY_CURRENT&&(frame))upr_guard_refusal(xrq_stage,xrq_member,xrq_registration,(uint32_t)(frame)->gpr[XR_R15],xrq_ident_site,xrq_ident_last);
#else
#define UPR_GUARD_NOTE(kind,frame) if((kind)==XR_APPLY_CURRENT&&(frame))upr_guard_refusal(xrq_stage,xrq_member,xrq_registration,(uint32_t)(frame)->gpr[XR_R15]);
#endif
/* R515 tap macros. R515_RET evaluates its result expression EXACTLY ONCE (comma operator sequences the store before the writer reads the TLS markers) and returns the same value. Expected identities are copies of
 * EIF's own fields (not native reads): the registered evidence entity and the selection entry's captured member of the member the existing query selected (0 when none was selected). */
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
#define R515_DECL(frame) unsigned r515_tmp=0;const uint64_t r515_in=(frame)?(frame)->gpr[XR_RBX]:0;
#define R515_RET(kind,frame,expr) ((((kind)==XR_ACTION)&&(frame))?(r515_tmp=(unsigned)(expr),upr_action_query(xrq_stage,xrq_member,xrq_registration,xrq_act_known,xrq_act_sel,  xrq_member?(uint32_t)pair_selection.members[xrq_member-1u].pickup->runtime.extra.evidence.member.entity:0u,xrq_member?(uint32_t)pair_selection.members[xrq_member-1u].pickup->entry.member:0u,r515_in,(frame)->gpr[XR_RBX],r515_tmp),r515_tmp):(unsigned)(expr))
#else
#define R515_DECL(frame)
#define R515_RET(kind,frame,expr) (expr)
#endif
#else
static int upr_snapshot(void* out){(void)out;return 0;}
#define UPR_STATE_BEGIN(record,requested,flags,caller)
#define UPR_STATE_ROUTE(code)
#define UPR_STATE_FINISH()
#define UPR_APPLY_BEGIN(manager,owner,selection,caller)
#define UPR_APPLY_FINISH()
#define UPR_HIST_BEGIN(record,requested,reset,kind,caller)
#define UPR_HIST_NOTE(code,result,first,second)
#define UPR_HIST_REF(serial,incarnation,registration,recent_selector,weapon_selector)
#define UPR_HIST_FINISH()
#define UPR_ORIG_CALL(path,selection,call) call
#define UPR_PAIR_DECL
#define UPR_PAIR_NOTE(call) (call)
#define UPR_REASON(value)
#define UPR_PAIR_RET(exit_label,value) return (value)
#define UPR_MARK(kind,mark)
#define UPR_GUARD_NOTE(kind,frame)
#define R515_DECL(frame)
#define R515_RET(kind,frame,expr) (expr)
#endif
#endif
