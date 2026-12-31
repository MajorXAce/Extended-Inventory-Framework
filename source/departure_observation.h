/* Facts-only composition. No native effect, retirement or borrower-drain claim. */
#ifndef EIF_DEPARTURE_OBSERVATION_H
#define EIF_DEPARTURE_OBSERVATION_H
#include "actor_stock_record.h"
#include "member_departure_reader.h"
typedef struct EdoFacts {AsrCapture actor;MdrFacts member;unsigned reads,bytes;} EdoFacts;
/* 172 DIAGNOSTICS ONLY. Stable numeric attribution of why edo_capture returned 0. Filling it performs no read, call, allocation or retry and changes no
 * decision: every stage is derived from values the original code already computed (or from pure comparisons re-evaluated AFTER the original condition
 * already failed). Scalars only (no pointer, no raw memory); partial facts are never copied anywhere. Counters count attempted operations, including
 * failed ones, exactly as the readers' own accounting does. */
enum { EDO_STAGE_NONE=0,EDO_ARGUMENT=1,EDO_ACTOR_FIRST=2,EDO_OWNER_LIFETIME=3,EDO_OWNER_BINDING=4,EDO_MEMBER_REGISTRATION=5,EDO_TARGET_PRESENT=6,
       EDO_MEMBER_FIRST=7,EDO_BUDGET=8,EDO_ACTOR_SECOND=9,EDO_ACTOR_SAMPLES_DIFFER=10,EDO_MEMBER_SECOND=11,EDO_MEMBER_SAMPLES_DIFFER=12,
       EDO_SESSION_CHANGED=13,EDO_EPOCH_CHANGED=14 };
/* sub for EDO_ARGUMENT: 1 null pointer argument, 2 api/session/mod missing, 3 call/byte limits out of range.
 * sub for EDO_MEMBER_REGISTRATION: 1 member session, 2 member registry, 3 member manager, 4 member parent.
 * sub for EDO_BUDGET: 1 calls exhausted, 2 bytes exhausted.  sub for EDO_SESSION_CHANGED: 1 session role/version/host text.  sub for EDO_EPOCH_CHANGED: 1 epoch cell missing, 2 epoch changed.
 * sub for EDO_MEMBER_FIRST / EDO_MEMBER_SECOND: the MDR_F_* stage.  For EDO_ACTOR_FIRST / EDO_ACTOR_SECOND the reason is asr_reason (EDO_ASR_*). */
enum { EDO_ASR_NONE=0,EDO_ASR_CONTEXT=1,EDO_ASR_READ_BOUNDS=2,EDO_ASR_READ_STATUS=3,EDO_ASR_EVIDENCE_BOUNDS=4,EDO_ASR_MODULE_PINS=5,EDO_ASR_GRAPH_IDENTITY=6,
       EDO_ASR_CONTEXT_CHANGED=7,EDO_ASR_INCOHERENT=8,EDO_ASR_OTHER=255 };
typedef struct EdoDiag {
 unsigned stage,sub,asr_reason;
 unsigned phase_calls,phase_bytes;    /* the failing operation's own attempted reads and bytes (asr_capture or mdr_capture) */
 unsigned total_calls,total_bytes;    /* cumulative attempted reads and bytes across every operation started in this call, failed ones included */
 unsigned complete;                   /* 1 only when edo_capture returned 1; a failed call is NEVER complete */
} EdoDiag;
/* Stable code for the module-owned strings AsrAccounting.failure can carry; anything else is EDO_ASR_OTHER, never a copied pointer or text. */
static unsigned edo_asr_reason(const char* failure){
 if(!failure)return EDO_ASR_NONE;
 if(!strcmp(failure,"CONTEXT"))return EDO_ASR_CONTEXT;
 if(!strcmp(failure,"READ_BOUNDS"))return EDO_ASR_READ_BOUNDS;
 if(!strcmp(failure,"READ_STATUS"))return EDO_ASR_READ_STATUS;
 if(!strcmp(failure,"EVIDENCE_BOUNDS"))return EDO_ASR_EVIDENCE_BOUNDS;
 if(!strcmp(failure,"MODULE_PINS"))return EDO_ASR_MODULE_PINS;
 if(!strcmp(failure,"GRAPH_IDENTITY"))return EDO_ASR_GRAPH_IDENTITY;
 if(!strcmp(failure,"CONTEXT_CHANGED"))return EDO_ASR_CONTEXT_CHANGED;
 if(!strcmp(failure,"INCOHERENT"))return EDO_ASR_INCOHERENT;
 return EDO_ASR_OTHER;
}
static int edo_actor_same(AsrCapture a,AsrCapture b){a.read_calls=b.read_calls=0;a.read_bytes=b.read_bytes=0;return !memcmp(&a,&b,sizeof a);}
static int edo_fail(EdoDiag* d,unsigned stage,unsigned sub,unsigned asr_reason,unsigned phase_calls,unsigned phase_bytes,unsigned total_calls,unsigned total_bytes){
 if(d){d->stage=stage;d->sub=sub;d->asr_reason=asr_reason;d->phase_calls=phase_calls;d->phase_bytes=phase_bytes;d->total_calls=total_calls;d->total_bytes=total_bytes;d->complete=0;}
 return 0;
}
static int edo_capture_diag(const AsrConfig* config,const BoundSnapshot* registered_owner,
 const ExtraMemberObservation* registered_member,EdoFacts* output,EdoDiag* edo_report){
 AsrConfig c;AsrCapture a={0},z={0};AsrAccounting acc={0};MdrFacts first={0},last={0};Reader r={0};
 HfSession start={0},end={0};EdoFacts result={0};unsigned calls=0,bytes=0,seed_calls,seed_bytes;
 unsigned mdr_reads=0,mdr_stage=0,a1_calls,a1_bytes,m1_calls,m1_bytes,ok2;
 if(edo_report)memset(edo_report,0,sizeof *edo_report);
 if(!config||!registered_owner||!registered_member||!output||!config->api||!config->api->session||!config->mod||
    !config->max_calls||config->max_calls>2165||!config->max_bytes||config->max_bytes>20000)
  return edo_fail(edo_report,EDO_ARGUMENT,(!config||!registered_owner||!registered_member||!output)?1u:(!config->api||!config->api->session||!config->mod)?2u:3u,0,0,0,0,0);
 c=*config;c.api->session(c.mod,&start);
 if(!asr_capture(&c,&a,&acc))return edo_fail(edo_report,EDO_ACTOR_FIRST,0,edo_asr_reason(acc.failure),acc.calls,acc.bytes,acc.calls,acc.bytes);
 a1_calls=acc.calls;a1_bytes=acc.bytes;
 if(!entity_instance_same_lifetime(&registered_owner->instance,&a.actor.instance))return edo_fail(edo_report,EDO_OWNER_LIFETIME,0,0,0,0,a1_calls,a1_bytes);
 if(!snapshot_binding_equal(&registered_owner->binding,&a.actor.binding))return edo_fail(edo_report,EDO_OWNER_BINDING,0,0,0,0,a1_calls,a1_bytes);
 if(registered_member->instance.session!=c.epoch||registered_member->instance.registry!=a.actor.instance.registry||
    registered_member->manager!=a.inventory.roots[4]||registered_member->parent!=c.actor)
  return edo_fail(edo_report,EDO_MEMBER_REGISTRATION,(registered_member->instance.session!=c.epoch)?1u:(registered_member->instance.registry!=a.actor.instance.registry)?2u:(registered_member->manager!=a.inventory.roots[4])?3u:4u,0,0,0,a1_calls,a1_bytes);
 if(a.target_state==ASR_PRESENT&&a.target.instance.entity==registered_member->instance.entity)return edo_fail(edo_report,EDO_TARGET_PRESENT,0,0,0,0,a1_calls,a1_bytes);
 calls=acc.calls;bytes=acc.bytes;
 r.api=c.api;r.slot=-1;seed_calls=2165-config->max_calls;seed_bytes=20000-config->max_bytes;
 r.calls=seed_calls+calls;r.bytes=seed_bytes+bytes;
 if(!mdr_capture_diag(extra_platform_read,&r,registered_member,c.actor,128,&first,&mdr_reads,&mdr_stage))
  return edo_fail(edo_report,EDO_MEMBER_FIRST,mdr_stage,0,mdr_reads,r.bytes-seed_bytes-a1_bytes,r.calls-seed_calls,r.bytes-seed_bytes);
 calls=r.calls-seed_calls;bytes=r.bytes-seed_bytes;
 m1_calls=calls;m1_bytes=bytes;
 if(calls>=config->max_calls||bytes>=config->max_bytes)return edo_fail(edo_report,EDO_BUDGET,(calls>=config->max_calls)?1u:2u,0,0,0,m1_calls,m1_bytes);
 c.max_calls=config->max_calls-calls;c.max_bytes=config->max_bytes-bytes;
 ok2=(unsigned)asr_capture(&c,&z,&acc);
 if(!ok2)return edo_fail(edo_report,EDO_ACTOR_SECOND,0,edo_asr_reason(acc.failure),acc.calls,acc.bytes,m1_calls+acc.calls,m1_bytes+acc.bytes);
 if(!edo_actor_same(a,z))return edo_fail(edo_report,EDO_ACTOR_SAMPLES_DIFFER,0,0,0,0,m1_calls+acc.calls,m1_bytes+acc.bytes);
 calls+=acc.calls;bytes+=acc.bytes;r.calls=seed_calls+calls;r.bytes=seed_bytes+bytes;
 if(!mdr_capture_diag(extra_platform_read,&r,registered_member,c.actor,128,&last,&mdr_reads,&mdr_stage))
  return edo_fail(edo_report,EDO_MEMBER_SECOND,mdr_stage,0,mdr_reads,r.bytes-seed_bytes-bytes,r.calls-seed_calls,r.bytes-seed_bytes);
 if(memcmp(&first,&last,sizeof first))return edo_fail(edo_report,EDO_MEMBER_SAMPLES_DIFFER,0,0,0,0,r.calls-seed_calls,r.bytes-seed_bytes);
 c.api->session(c.mod,&end);
 if(!asr_session_equal(&start,&end))return edo_fail(edo_report,EDO_SESSION_CHANGED,1,0,0,0,r.calls-seed_calls,r.bytes-seed_bytes);
 if(!config->epoch_cell)return edo_fail(edo_report,EDO_EPOCH_CHANGED,1,0,0,0,r.calls-seed_calls,r.bytes-seed_bytes);
 if(*config->epoch_cell!=config->epoch)return edo_fail(edo_report,EDO_EPOCH_CHANGED,2,0,0,0,r.calls-seed_calls,r.bytes-seed_bytes);
 result.actor=z;result.member=last;result.reads=r.calls-seed_calls;result.bytes=r.bytes-seed_bytes;
 *output=result;
 if(edo_report){edo_report->stage=EDO_STAGE_NONE;edo_report->total_calls=result.reads;edo_report->total_bytes=result.bytes;edo_report->complete=1;}
 return 1;
}
/* Compatibility wrapper: every existing caller keeps the original signature, decisions and reads. */
static int edo_capture(const AsrConfig* config,const BoundSnapshot* registered_owner,
 const ExtraMemberObservation* registered_member,EdoFacts* output){
 return edo_capture_diag(config,registered_owner,registered_member,output,NULL);
}
#endif
