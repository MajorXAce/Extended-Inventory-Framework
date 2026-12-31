/* Internal current-run permission for the one-shot lab removal experiment. NOT a mod API, NOT a security boundary against arbitrary native mods,
 * and NOT an arming interface: it only records that the operator explicitly asked, for THIS process, through the existing diagnostic control
 * plane (capture.c: command REMOVAL_PERMIT, executed on the SDK game-thread callback after the existing current-process/run control validation).
 *
 * One process-wide instance, zero-initialized, so every process starts ABSENT. No file, INI, F11 edge, autostart flag or stale control file can
 * write it: the ONLY writer of GRANTED is erp_grant, compiled into the diagnostic component after it validated the control file.
 * States only move forward:  ABSENT -> GRANTED -> CONSUMED -> ENTERED, or GRANTED/CONSUMED -> REVOKED | EXPIRED.
 * ENTERED is final: a revoke is deliberately ignored there, because an entered native effect unwinds through its own conserved obligations and
 * is never rolled back or "cancelled" by this record. The reader functions never touch a file, module, SDK or native memory. */
#ifndef EIF_REMOVAL_PERMISSION_H
#define EIF_REMOVAL_PERMISSION_H
#include <windows.h>
#include <stdint.h>
enum {ERP_ABSENT=0,ERP_GRANTED=1,ERP_CONSUMED=2,ERP_ENTERED=3,ERP_REVOKED=4,ERP_EXPIRED=5};
typedef struct ErpPermit {volatile LONG state;volatile LONG64 deadline_ms;} ErpPermit;
extern ErpPermit eif_removal_permit;      /* defined once, in the diagnostic component (capture.c) */
/* Clock: same primitive the diagnostic component uses. A fixture may define ERP_CLOCK before including this header. */
#ifndef ERP_CLOCK
#define ERP_CLOCK() ((uint64_t)GetTickCount64())
#endif
static inline unsigned erp_state(void){return (unsigned)InterlockedCompareExchange(&eif_removal_permit.state,0,0);}
/* Availability: ONE atomic read. Safe on every idle tick; no clock, file, module or native query. Expiry is applied lazily by consume/current/enter. */
static inline int erp_available(void){return erp_state()==ERP_GRANTED;}
static inline int erp_expire_if_due(uint64_t now,LONG from){
 if(now<(uint64_t)InterlockedCompareExchange64(&eif_removal_permit.deadline_ms,0,0))return 0;
 (void)InterlockedCompareExchange(&eif_removal_permit.state,ERP_EXPIRED,from);return 1;}
/* Once-only consumption: GRANTED -> CONSUMED. Called only when readiness/bind can actually be attempted. A second call, an expired or a revoked permission fails. */
static inline int erp_consume(void){
 if(erp_state()!=ERP_GRANTED)return 0;
 if(erp_expire_if_due(ERP_CLOCK(),ERP_GRANTED))return 0;
 return InterlockedCompareExchange(&eif_removal_permit.state,ERP_CONSUMED,ERP_GRANTED)==ERP_GRANTED;}
/* Read-only validity of an unentered permission: consumed (armed) and neither revoked nor expired. */
static inline int erp_current(void){
 unsigned st=erp_state();
 if(st!=ERP_CONSUMED)return 0;
 if(erp_expire_if_due(ERP_CLOCK(),ERP_CONSUMED))return 0;
 return erp_state()==ERP_CONSUMED;}
/* Atomic validity + entry: CONSUMED -> ENTERED exactly once, immediately before a matching native entry runs the owned effect. */
static inline int erp_enter(void){
 if(erp_state()!=ERP_CONSUMED)return 0;
 if(erp_expire_if_due(ERP_CLOCK(),ERP_CONSUMED))return 0;
 return InterlockedCompareExchange(&eif_removal_permit.state,ERP_ENTERED,ERP_CONSUMED)==ERP_CONSUMED;}
/* Revocation of an UNENTERED permission (STOP, session end, mods changed, any terminal of the control plane, mission end, a refused preparation).
 * ENTERED is never changed: the effect already started and keeps its own obligations. */
static inline void erp_revoke(void){
 (void)InterlockedCompareExchange(&eif_removal_permit.state,ERP_REVOKED,ERP_GRANTED);
 (void)InterlockedCompareExchange(&eif_removal_permit.state,ERP_REVOKED,ERP_CONSUMED);}
/* The only writer of GRANTED. Exposed only to the diagnostic component (and to authored fixtures standing in for it); never include
 * ERP_INTERNAL_GRANT in host code. One grant per process: any other state refuses. */
#ifdef ERP_INTERNAL_GRANT
static inline int erp_grant(uint64_t now,uint64_t ttl_ms){
 if(!ttl_ms||now>UINT64_MAX-ttl_ms||now+ttl_ms>(uint64_t)INT64_MAX)return 0;
 if(InterlockedCompareExchange(&eif_removal_permit.state,ERP_ABSENT,ERP_ABSENT)!=ERP_ABSENT)return 0;
 InterlockedExchange64(&eif_removal_permit.deadline_ms,(LONG64)(now+ttl_ms));
 return InterlockedCompareExchange(&eif_removal_permit.state,ERP_GRANTED,ERP_ABSENT)==ERP_ABSENT;}
#endif
#endif
