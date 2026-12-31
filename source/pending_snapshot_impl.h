/* R465: the diagnostic SDK session call is guarded for access violation / in-page error only (see psn_session_equal). R464 text follows.
 * R464 (R463 sampler with two corrections: the adapter live mask is computed freshly inside the sampler, before the read, after the SDK session call and once more as the last check with no SDK call after it;
 * the caller's clock is taken by the tap BEFORE the sampler runs). R463 text follows: implementation, appended at the END of pair_selection_owner.inc where `ael`, `cand`, `cand_api` and `cand_log` exist (same placement rule as late_apply_session.h). Default OFF.
 * Budget (hard): at most PSN_MAX_SAMPLES samples per process, ONE cand_api->read of PSN_READ_BYTES (32) bytes per sample, no scan, no retry, no background poll, one log line per sample
 * printed from the existing owner tick (never inside the native callback). Bytes read are zeroed unless every check passes, so a refused sample publishes no phase/pending/timer.
 * Provenance used (all in-process or the existing guarded SDK read): callback thread, adapter live fields, record equal to the claimed identity record, registered owner/manager unchanged,
 * not stopped, epoch cell unchanged, public SDK session equal to the armed session before AND after the read, and the record's first dword (the owner entity) equal to the registered owner.
 * NOT used / NOT claimed: member lifetime (no member read), a coherent two-snapshot join, request identity, progress. */
#ifndef EIF_PENDING_SNAPSHOT_IMPL_H
#define EIF_PENDING_SNAPSHOT_IMPL_H
#include "pending_snapshot_taps.h"
#if defined(EIF_PENDING_SNAPSHOT) && EIF_PENDING_SNAPSHOT
enum {PSN_MAX_SAMPLES=4,PSN_READ_BYTES=32};
enum {PSN_SAMPLED=1,PSN_UNAVAILABLE=2,PSN_LIVE=0x7f};   /* PSN_LIVE: every adapter live bit of the tap's mask */
enum {PSN_OK=0,PSN_ADAPTER_NOT_LIVE,PSN_THREAD,PSN_RECORD_MISMATCH,PSN_SELECTION,PSN_REGISTRATION_CHANGED,PSN_STOPPED,PSN_EPOCH_CHANGED,PSN_SESSION_UNAVAILABLE,PSN_SESSION_CHANGED,
      PSN_READ_FAILED,PSN_OWNER_WORD_MISMATCH,PSN_CHANGED_DURING_READ,PSN_REASONS};
static const char* const psn_reason_names[PSN_REASONS]={"NONE","ADAPTER_NOT_LIVE","THREAD","RECORD_MISMATCH","SELECTION","REGISTRATION_CHANGED","STOPPED","EPOCH_CHANGED","SESSION_UNAVAILABLE",
      "SESSION_CHANGED","READ_FAILED","OWNER_WORD_MISMATCH","CHANGED_DURING_READ"};
/* Source-time facts (the claimed callback identity) are kept even when the sample is unavailable; the observed words exist only for status SAMPLED. */
typedef struct PsnSample {
 unsigned status,reason,thread,reads,printed,live_mask;uint32_t owner,selection;uint64_t session,record,manager;uint32_t words[8];
} PsnSample;
static PsnSample psn_samples[PSN_MAX_SAMPLES];
static unsigned psn_count,psn_dropped,psn_calls,psn_total_reads,psn_session_reads;   /* accounting for HOST: every SDK session read and every guarded record read made by the sampler */
/* Session value used like asr_session_equal / pair_session_current: public SDK session against the armed reference; unterminated host text is unknown. 1 equal, 0 changed, -1 unavailable. */
static int psn_session_equal(void)
{
 const HfSession* armed=&ael.runtime.binding.scope.armed_session;HfSession now={0};
 unsigned i,ok_a=0,ok_n=0;
 if(!ael.api||!ael.api->session)return -1;
 /* R465: contain ONLY a documented memory-read fault (access violation or in-page error) raised by THIS diagnostic session call, the same two classes the guarded record read contains. Any other
  * exception class keeps propagating, and nothing outside this call is guarded. A contained fault means the session cannot be compared: unavailable (-1), never equal. */
 ++psn_session_reads;
 __try {ael.api->session(cand_mod,&now);}
 __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return -1;}
 for(i=0;i<sizeof(armed->host);++i)if(!armed->host[i]){ok_a=1;break;}
 for(i=0;i<sizeof(now.host);++i)if(!now.host[i]){ok_n=1;break;}
 if(!ok_a||!ok_n)return -1;
 return armed->role==now.role&&armed->version==now.version&&!strcmp(armed->host,now.host);
}
/* The adapter's own live bits, read FRESH from the callback-stack adapter pointer each time this is called (R464). The pointer is a parameter of the one boundary call: it is never stored, so no
 * new borrow exists. Bits: 1 prepared, 2 not failed, 4 not completed, 8 scope open, 16 apply not open, 32 not returned, 64 slot BOUND with the adapter's own registration; 0x7f = live. NULL is no adapter. */
static unsigned psn_live_mask(const NativeActionAdapter* a)
{
 if(!a)return 0;
 return (a->prepared?1u:0u)|(!a->failed?2u:0u)|(!a->completed?4u:0u)|(a->scope.open?8u:0u)|(!a->scope.apply_open?16u:0u)|(!a->scope.returned?32u:0u)|
        ((a->slot&&a->slot->phase==EXTRA_BOUND&&a->slot->registration==a->registration)?64u:0u);
}
/* In-process checks only (no SDK call): fresh adapter mask, thread, registered owner/manager, STOP, epoch cell. Writes the mask it saw. PSN_OK when everything holds. */
static unsigned psn_local(const NativeActionAdapter* a,unsigned thread,uint32_t owner,uint64_t session,uint64_t manager,unsigned* mask_seen)
{
 *mask_seen=psn_live_mask(a);
 if(*mask_seen!=PSN_LIVE)return PSN_ADAPTER_NOT_LIVE;
 if(GetCurrentThreadId()!=thread)return PSN_THREAD;
 if((uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0)!=owner||(uint64_t)InterlockedCompareExchange64(&cand.registered_manager,0,0)!=manager)return PSN_REGISTRATION_CHANGED;
 if(cand.stopped)return PSN_STOPPED;
 if(cand_session.epoch_cell!=session)return PSN_EPOCH_CHANGED;
 return PSN_OK;
}
/* The in-process checks and then the public SDK session comparison (one SDK session read). Used before the read and, after it, as the first of two post-read checks. */
static unsigned psn_context(const NativeActionAdapter* a,unsigned thread,uint32_t owner,uint64_t session,uint64_t manager,unsigned* mask_seen)
{
 int s;unsigned reason=psn_local(a,thread,owner,session,manager,mask_seen);
 if(reason!=PSN_OK)return reason;
 s=psn_session_equal();
 return s<0?PSN_SESSION_UNAVAILABLE:s==0?PSN_SESSION_CHANGED:PSN_OK;
}
static void psn_state_return(const void* adapter,unsigned thread,uint32_t owner,uint64_t session,uint64_t record,uint64_t manager,uint64_t actual_record,uint32_t selection)
{
 PsnSample s={0};uint32_t words[8]={0};unsigned reason,mask=0;int rc=1;
 const NativeActionAdapter* a=(const NativeActionAdapter*)adapter;   /* callback-stack parameter, used only inside this call */
 if(psn_count>=PSN_MAX_SAMPLES){++psn_dropped;return;}
 ++psn_calls;
 s.status=PSN_UNAVAILABLE;s.thread=thread;s.owner=owner;s.selection=selection;s.session=session;s.record=record;s.manager=manager;
 reason=psn_context(a,thread,owner,session,manager,&mask);s.live_mask=mask;
 if(reason==PSN_OK&&actual_record!=record)reason=PSN_RECORD_MISMATCH;
 if(reason==PSN_OK&&selection!=5)reason=PSN_SELECTION;
 if(reason==PSN_OK&&(!cand_api||!cand_api->read))reason=PSN_READ_FAILED;
 if(reason==PSN_OK){
  s.reads=1;++psn_total_reads;
  __try {rc=cand_api->read((uintptr_t)record,words,PSN_READ_BYTES);}
  __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){rc=1;}
  if(rc){memset(words,0,sizeof(words));reason=PSN_READ_FAILED;}
  else if(words[0]!=owner){memset(words,0,sizeof(words));reason=PSN_OWNER_WORD_MISMATCH;}
  else if(psn_context(a,thread,owner,session,manager,&mask)!=PSN_OK){memset(words,0,sizeof(words));reason=PSN_CHANGED_DURING_READ;}
  /* R464 last safe point: the post-read SDK session call above may itself have changed the adapter or registration. Re-evaluate the adapter and registration freshly, with NO SDK call after this. */
  else if(psn_local(a,thread,owner,session,manager,&mask)!=PSN_OK){memset(words,0,sizeof(words));reason=PSN_CHANGED_DURING_READ;}
  s.live_mask=mask;
 }
 if(reason==PSN_OK){s.status=PSN_SAMPLED;memcpy(s.words,words,sizeof(words));}
 s.reason=reason;psn_samples[psn_count++]=s;
}
/* Owner tick: print each stored sample once. Phase/pending/timer appear only for SAMPLED. words[1]=mode, [4]=phase, [5]=pending selector value, [6]=timer bits (the action-row offsets the existing
 * captures use: row+4, +16, +20, +24). A pending value is a field of the record at that instant, not a native request id. */
static void psn_tick(void)
{
 unsigned i;
 for(i=0;i<psn_count;++i){
  PsnSample* s=&psn_samples[i];
  if(s->printed)continue;
  s->printed=1;
  if(s->status==PSN_SAMPLED)
   cand_log("PENDING-SNAPSHOT seq=%u status=SAMPLED reason=NONE owner=%u selection=%u record=%llx manager=%llx session=%llx mode=%u phase=%u pending=%u timer=%08x reads=%u bytes=%u sample_instant_only=1 member_lifetime_verified=0 coherent_join=0 no_native_request_id=1",
            i+1,s->owner,s->selection,(unsigned long long)s->record,(unsigned long long)s->manager,(unsigned long long)s->session,s->words[1],s->words[4],s->words[5],s->words[6],s->reads,(unsigned)PSN_READ_BYTES);
  else
   cand_log("PENDING-SNAPSHOT seq=%u status=UNAVAILABLE reason=%s owner=%u selection=%u record=%llx manager=%llx session=%llx live_mask=%x reads=%u bytes=%u sample_instant_only=1 member_lifetime_verified=0 coherent_join=0 no_native_request_id=1",
            i+1,psn_reason_names[s->reason<PSN_REASONS?s->reason:0],s->owner,s->selection,(unsigned long long)s->record,(unsigned long long)s->manager,(unsigned long long)s->session,s->live_mask,s->reads,(unsigned)(s->reads*PSN_READ_BYTES));
 }
}
#endif
#endif
