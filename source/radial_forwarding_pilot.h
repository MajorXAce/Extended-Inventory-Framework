#ifndef RADIAL_FORWARDING_PILOT_H
#define RADIAL_FORWARDING_PILOT_H
#include "radial_completion_component.h"
/* Raw pointer-valued registers are opaque numbers. They confer no lifetime. */
typedef struct RfpRow {uint64_t token,epoch,nonce,time_ms,tick,rcx,rdx,r8,r9;DWORD thread,caller_rva;unsigned kind,phase,provenance,qualification;} RfpRow;
typedef struct RfpStats {LONG published,callbacks,inflight,unresolved,rows,scopes,metadata_calls,faults,refused;uint64_t nonce;} RfpStats;
enum {RFP_UNQUALIFIED=0,RFP_PRE=1,RFP_RETURN=2,RFP_ABANDON=3,RFP_OK=0,RFP_REFUSED=-30};
int radial_forwarding_pilot_arm(const RlcHost*,uint64_t epoch,uint64_t nonce,uint64_t now,uint64_t tick);
void radial_forwarding_pilot_stats(RfpStats*);
#endif

