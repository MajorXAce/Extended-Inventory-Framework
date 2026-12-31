/* R440 HUD lease readout sub-profile (OFFLINE SOURCE/HOST qualification; not a production build, not installed, not a live observer).
 *
 * Exists only when EIF_UPSTREAM_READOUT=1, EIF_HUD_DRAW=1 AND EIF_HUD_LEASE=1. Every macro below is an identity/empty macro otherwise, so a build without EIF_HUD_LEASE preprocesses to the same
 * token stream as the R438 source (checked by /EP in the R440 stage). It records, by COPYING values the lease code ALREADY evaluated into thread-local scalars (never reading the lease, ready,
 * blocked, the clock, the SDK or any native memory a second time, and never feeding a decision):
 *   consumer: which branch pair_hud_admit took (OWNER_FULL / FOREIGN_LEASE), the lease generation it sampled, its result, and (if evaluated) the post-confirmation sample and result;
 *   producer: what pair_hud_lease_grant / revoke did in the same pair_publish call (new generation, kept generation, guard-refused, raced revoke, revoked).
 * The lease generation is NOT the publication revision. Owner-unobserved changes (registry serial, SDK session) stay invisible to a foreign reader; this readout does not claim otherwise. */
#ifndef EIF_HUD_LEASE_PROFILE_H
#define EIF_HUD_LEASE_PROFILE_H
#include <stdint.h>
#if UPR_HUD_DRAW && defined(EIF_HUD_LEASE) && EIF_HUD_LEASE
#define UPR_HUD_LEASE 1
enum {UPR_LB_NOT_REACHED=0,UPR_LB_OWNER_FULL=1,UPR_LB_FOREIGN_LEASE=2};
enum {UPR_LG_NOT_EVALUATED=0,UPR_LG_NEW=1,UPR_LG_KEPT=2,UPR_LG_GUARD_REFUSED=3,UPR_LG_RACED_REVOKE=4,UPR_LG_REVOKED=5};
typedef struct UprLeaseObs {unsigned branch,admit_result,admit_sampled,post_evaluated,post_result;uint64_t admit_gen,post_gen;} UprLeaseObs;
/* Fixed record (64 bytes), one per window, written under the recorder lock together with the consumer / producer row it describes. */
typedef struct UprLeaseSide {uint64_t admit_gen,post_gen,first_gen,latest_gen;unsigned consumer_set,branch,admit_result,admit_sampled,post_evaluated,post_result,first_state,latest_state;} UprLeaseSide;
static __declspec(thread) UprLeaseObs upr_lo;
static __declspec(thread) unsigned upr_lg_state;
static __declspec(thread) uint64_t upr_lg_gen;
static int upr_lease_branch(int owner){UprLeaseObs z={0};upr_lo=z;upr_lo.branch=owner?UPR_LB_OWNER_FULL:UPR_LB_FOREIGN_LEASE;return owner;}
static int upr_lease_admit_result(int r){upr_lo.admit_result=r?1u:0u;return r;}
static uint64_t upr_lease_admit_sample(uint64_t v){upr_lo.admit_sampled=1;upr_lo.admit_gen=v;return v;}
static int upr_lease_post_owner(int r){upr_lo.post_evaluated=1;upr_lo.post_result=r?1u:0u;return r;}
static uint64_t upr_lease_post_sample(uint64_t v){upr_lo.post_evaluated=1;upr_lo.post_gen=v;return v;}
static int upr_lease_post_result(int r){upr_lo.post_evaluated=1;upr_lo.post_result=r?1u:0u;return r;}
static int upr_lg_guard(int refused){if(refused)upr_lg_state=UPR_LG_GUARD_REFUSED;return refused;}
static LONG64 upr_lg_kept(LONG64 v){upr_lg_state=UPR_LG_KEPT;upr_lg_gen=(uint64_t)v;return v;}
static uint64_t upr_lg_new(uint64_t v){upr_lg_state=UPR_LG_NEW;upr_lg_gen=v;return v;}
static int upr_lg_raced(int raced){if(raced)upr_lg_state=UPR_LG_RACED_REVOKE;return raced;}
#define UPR_HUD_SOURCE 3
#define UPR_LBR(x) upr_lease_branch(x)
#define UPR_LAR(x) upr_lease_admit_result(x)
#define UPR_LGS(x) upr_lease_admit_sample(x)
#define UPR_LCO(x) upr_lease_post_owner(x)
#define UPR_LCS(x) upr_lease_post_sample(x)
#define UPR_LCR(x) upr_lease_post_result(x)
#define UPR_LG3(x) upr_lg_guard(!!(x))
#define UPR_LGK(x) upr_lg_kept((LONG64)(x))
#define UPR_LGG(x) upr_lg_new((uint64_t)(x))
#define UPR_LGR(x) upr_lg_raced(!!(x))
#define UPR_LGRESET() upr_lg_state=0;upr_lg_gen=0;
#define UPR_LGREV(x) ((x),upr_lg_state=UPR_LG_REVOKED)
#define UPR_LEASE_PARG ,upr_lg_state,upr_lg_gen
#define UPR_LEASE_CARG ,&upr_lo
#define UPR_LEASE_PPARAM ,unsigned lg_state,uint64_t lg_gen
#define UPR_LEASE_CPARAM ,const UprLeaseObs* lo
#define UPR_LEASE_STORE_FIELD UprLeaseSide lease;
#define UPR_LEASE_CONSUMER_SIDE(ev) {UprLeaseSide* z=&upr.s.lease;z->consumer_set=1;z->branch=z->admit_result=z->admit_sampled=z->post_evaluated=z->post_result=0;z->admit_gen=z->post_gen=0;if((ev)&8u){z->branch=lo->branch;z->admit_result=lo->admit_result;z->admit_sampled=lo->admit_sampled;z->admit_gen=lo->admit_gen;z->post_evaluated=lo->post_evaluated;z->post_result=lo->post_result;z->post_gen=lo->post_gen;}}
#define UPR_LEASE_PRODUCER_FIRST() {upr.s.lease.first_state=upr.s.lease.latest_state=lg_state;upr.s.lease.first_gen=upr.s.lease.latest_gen=lg_gen;}
#define UPR_LEASE_PRODUCER_LATEST() {upr.s.lease.latest_state=lg_state;upr.s.lease.latest_gen=lg_gen;}
#define UPR_LEASE_FMT(kind) if(n>=0){int m=upr_lease_format(out+n,size-(size_t)n,s,(kind));n=m<0?-1:n+m;}
#else
#define UPR_HUD_LEASE 0
#define UPR_HUD_SOURCE UPR_SRC_HUD_DRAW
#define UPR_LBR(x) x
#define UPR_LAR(x) x
#define UPR_LGS(x) x
#define UPR_LCO(x) x
#define UPR_LCS(x) x
#define UPR_LCR(x) x
#define UPR_LG3(x) x
#define UPR_LGK(x) x
#define UPR_LGG(x) x
#define UPR_LGR(x) x
#define UPR_LGRESET()
#define UPR_LGREV(x) x
#define UPR_LEASE_PARG
#define UPR_LEASE_CARG
#define UPR_LEASE_PPARAM
#define UPR_LEASE_CPARAM
#define UPR_LEASE_STORE_FIELD
#define UPR_LEASE_CONSUMER_SIDE(ev)
#define UPR_LEASE_PRODUCER_FIRST()
#define UPR_LEASE_PRODUCER_LATEST()
#define UPR_LEASE_FMT(kind)
#endif
#endif
