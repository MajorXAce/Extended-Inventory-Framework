/* SDK-facing read conversion only. Not effect admission or a native call wrapper.
 * Uses retained coherent platform captures and a separately bracketed incoming lifetime. */
#ifndef USS_NATIVE_ACTION_CAPTURE_H
#define USS_NATIVE_ACTION_CAPTURE_H
#include "extra_platform_reader.h"
#include "native_owned_selection_coordinator.h"
#include "native_action_scope.h"
#include "entity_instance_probe.h"
typedef struct NativeActionCapture {NscCapture observation;EntityInstance incoming;unsigned has_incoming,reads,bytes,retired_return_ready;} NativeActionCapture;
typedef struct NacInstanceReader {Reader reader;unsigned calls,bytes;} NacInstanceReader;
static inline int nac_instance_read(void* user,uint64_t at,void* out,unsigned size)
{
 NacInstanceReader* r=user;
 if(r->calls>=8||size>68-r->bytes)return 0;
 ++r->calls;r->bytes+=size;return extra_platform_read(&r->reader,at,out,size);
}
/* Diagnostics are separate from output: refused captures must not publish partial data.
 * completed_reads/bytes count completed platform snapshots only, not failed reads. */
/* First-snapshot fields are DIAGNOSTIC ONLY, never admitted output. */
typedef struct NacDiagnostic {
 const char* stage;const char* platform_failure;unsigned completed_reads,completed_bytes;
 unsigned first_owner_verified;uint32_t first_selected,first_held,first_mode,first_pending,first_phase,first_timer,first_temporary;
 EntityInstanceProbe incoming;
} NacDiagnostic;
static inline int nac_capture_diagnostic(ExtraPlatformReader* p,const NasIdentity* expected,unsigned need_incoming,NativeActionCapture* output,NacDiagnostic* diagnostic)
{
 ExtraPlatformCapture first={0},last={0};EntityInstance member={0},again={0};NacInstanceReader r={0};NativeActionCapture value={0};uint32_t entity;
 NacDiagnostic local={0};local.stage="ARGUMENTS";
 #define NAC_STAGE(name) do {local.stage=(name);if(diagnostic)*diagnostic=local;} while(0)
 NAC_STAGE("ARGUMENTS");
 if(!p||!expected||!output||need_incoming>1||p->epoch!=expected->session||!expected->record||!expected->owner||!expected->manager)return 0;
 NAC_STAGE("FIRST_PLATFORM");
 if(!extra_platform_capture(p,&first)){local.platform_failure=p->failure;if(diagnostic)*diagnostic=local;return 0;}
 local.completed_reads=first.read_calls;local.completed_bytes=first.read_bytes;
 NAC_STAGE("FIRST_VALID");if(!first.valid)return 0;
 NAC_STAGE("INTERACTION_ADMISSIBLE");if(!first.interaction_admissible)return 0;
 NAC_STAGE("EXTRA_EVIDENCE");if(!extra_slot_evidence_valid(&first.evidence))return 0;
 NAC_STAGE("OWNER_IDENTITY");if(first.inventory.avatar!=expected->owner)return 0;
 NAC_STAGE("MANAGER_IDENTITY");if(first.evidence.owner.binding.manager!=expected->manager)return 0;
 NAC_STAGE("RECORD_IDENTITY");if(first.action.action.record!=expected->record)return 0;
 local.first_owner_verified=1;local.first_selected=first.inventory.active_selector;local.first_held=first.inventory.held;
 local.first_mode=binding_u32(first.action.row+4);local.first_pending=binding_u32(first.action.row+20);
 local.first_phase=binding_u32(first.action.row+16);local.first_timer=binding_u32(first.action.row+24);
 local.first_temporary=binding_u32(first.inventory.row+16);
 r.reader.api=p->api;r.reader.slot=-1;entity=local.first_temporary;
 NAC_STAGE("INCOMING_INSTANCE");
 if(need_incoming){
  int incoming_ok=entity_instance_probe(nac_instance_read,&r,p->epoch,first.evidence.member.registry,entity,&member,&local.incoming);
  if(incoming_ok&&entity==first.evidence.member.entity){local.incoming.reason="EXTRA_COLLISION";incoming_ok=0;}
  if(incoming_ok&&entity==first.inventory.avatar){local.incoming.reason="OWNER_COLLISION";incoming_ok=0;}
  if(diagnostic)*diagnostic=local;
  if(!incoming_ok)return 0;
 }
 NAC_STAGE("LAST_PLATFORM");
 if(!extra_platform_capture(p,&last)){local.platform_failure=p->failure;if(diagnostic)*diagnostic=local;return 0;}
 local.completed_reads+=last.read_calls;local.completed_bytes+=last.read_bytes;
 NAC_STAGE("INVENTORY_CHANGED");if(memcmp(&first.inventory,&last.inventory,sizeof(first.inventory)))return 0;
 NAC_STAGE("ACTION_CHANGED");if(memcmp(&first.action,&last.action,sizeof(first.action)))return 0;
 NAC_STAGE("EVIDENCE_CHANGED");if(memcmp(&first.evidence,&last.evidence,sizeof(first.evidence)))return 0;
 NAC_STAGE("PEER_CHANGED");if(first.self_peer!=last.self_peer)return 0;
 NAC_STAGE("INCOMING_RECHECK");
 if(need_incoming){
  int incoming_ok=entity_instance_probe(nac_instance_read,&r,p->epoch,last.evidence.member.registry,entity,&again,&local.incoming);
  if(incoming_ok&&!entity_instance_equal(&member,&again)){local.incoming.reason="INSTANCE_CHANGED";incoming_ok=0;}
  if(diagnostic)*diagnostic=local;
  if(!incoming_ok)return 0;
 }
 value.observation.evidence=last.evidence;value.observation.selected=last.inventory.active_selector;value.observation.held=last.inventory.held;
 value.observation.record_known=1;value.observation.mode=binding_u32(last.action.row+4);value.observation.phase=binding_u32(last.action.row+16);
 value.observation.pending=binding_u32(last.action.row+20);value.observation.timer_bits=binding_u32(last.action.row+24);
 value.observation.flag47=(binding_u32(last.action.flags+12)>>15)&1;
 /* Retirement readiness preserves settled's action/guard predicates, replacing
  * only expected-held membership with cleared row + historical held correlation
  * (the latter is enforced by the ticket adapter). Both snapshots matched. */
 value.retired_return_ready=!need_incoming&&last.inventory.active_selector==5&&binding_u32(last.inventory.row+16)==0&&
  last.inventory.held&&last.inventory.held!=UINT32_MAX&&binding_u32(last.action.row)==last.inventory.avatar&&
  binding_u32(last.action.row+4)==5&&!binding_u32(last.action.row+16)&&!binding_u32(last.action.row+24)&&
  !binding_u32(last.action.row+28)&&!((binding_u32(last.action.flags+12)>>15)&1)&&!last.action.global_guard&&!last.action.state_byte;
 value.incoming=member;value.has_incoming=need_incoming;value.reads=first.read_calls+last.read_calls+r.calls;value.bytes=first.read_bytes+last.read_bytes+r.bytes;
 *output=value;NAC_STAGE("COMPLETE");return 1;
 #undef NAC_STAGE
}
static inline int nac_capture(ExtraPlatformReader* p,const NasIdentity* expected,unsigned need_incoming,NativeActionCapture* output)
{return nac_capture_diagnostic(p,expected,need_incoming,output,NULL);}
/* Match dis_pin_platform's private-copy rule. The registration supplies the member;
 * never retarget the shared session template or borrow a stale registration. */
static inline int nac_capture_registered(const ExtraPlatformReader* shared,const ExtraSlotState* slot,const NasIdentity* expected,unsigned incoming,NativeActionCapture* output,NacDiagnostic* diagnostic)
{
 ExtraPlatformReader local;
 if(diagnostic)*diagnostic=(NacDiagnostic){.stage="BOUND_REGISTRATION"};
 if(!shared||!slot||!expected||slot->phase!=EXTRA_BOUND||!slot->registration||
  !extra_slot_evidence_valid(&slot->evidence)||slot->evidence.member.session!=expected->session||
  slot->evidence.owner.binding.owner!=expected->owner||slot->evidence.owner.binding.manager!=expected->manager)return 0;
 local=*shared;local.member=slot->evidence.member.entity;
 return nac_capture_diagnostic(&local,expected,incoming,output,diagnostic);
}

#endif
