/* R460: session evidence for the late-apply recorder. Included at the END of pair_selection_owner.inc, where `ael` and `cand_mod` exist. Same OFF rule: nothing is defined unless the observer is enabled. */
#ifndef EIF_LATE_APPLY_SESSION_H
#define EIF_LATE_APPLY_SESSION_H
#include "late_apply_observer.h"
#if defined(EIF_LATE_APPLY_OBSERVER) && EIF_LATE_APPLY_OBSERVER
/* R460 session evidence. The reference is the armed session value the owner code already keeps by value (pair_session_current compares against it); the sample is the same public
 * SDK read pair_session_current makes. Role/version/host text are copied; unterminated host text is unknown, as in asr_session_equal. Nothing here reads a target. */
static uint64_t lap_session_pack(const HfSession* s,LapSession* out)
{
 uint64_t hash=1469598103934665603ull;unsigned i;
 for(i=0;i<sizeof(s->host);++i){if(!s->host[i]){out->valid=1;out->role=s->role;out->version=s->version;out->host_hash=hash;return 1;}hash=(hash^(unsigned char)s->host[i])*1099511628211ull;}
 memset(out,0,sizeof(*out));return 0;
}
static int lap_session_reference(LapSession* out){return (int)lap_session_pack(&ael.runtime.binding.scope.armed_session,out);}   /* no gameplay predicate is re-evaluated here */
static int lap_session_sample(LapSession* out)
{
 HfSession current={0};
 if(!ael.api||!ael.api->session)return 0;
 ael.api->session(cand_mod,&current);return (int)lap_session_pack(&current,out);
}
#endif
#endif
