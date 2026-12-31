/* Fresh member-only departure facts. Caller separately qualifies module/session,
 * actor/binding and expected registration. No native call or metadata retirement. */
#ifndef EIF_MEMBER_DEPARTURE_READER_H
#define EIF_MEMBER_DEPARTURE_READER_H
#include "extra_member_reader.h"
enum { MDR_PRESENT=1,MDR_DETACHED=2,MDR_DESTROYED=3 };
typedef struct MdrFacts {unsigned kind;unsigned char observed_generation;ExtraMemberObservation live;} MdrFacts;
typedef struct MdrBudget {SnapshotRead read;void* user;unsigned calls,bytes,limit;} MdrBudget;
/* 172 diagnostics: stable failure stage of mdr_capture (0 on success). Attribution only: it does not change any read, comparison, order or result. */
enum { MDR_F_NONE=0,MDR_F_ARGUMENT=1,MDR_F_HEADER_READ=2,MDR_F_HEADER_MISMATCH=3,MDR_F_GENERATION_READ=4,MDR_F_MEMBER_CAPTURE=5,MDR_F_MEMBER_LIFETIME=6,
       MDR_F_MEMBER_CAPTURE_AGAIN=7,MDR_F_MEMBER_SAMPLES_DIFFER=8,MDR_F_BRACKET_HEADER_READ=9,MDR_F_BRACKET_HEADER_CHANGED=10,MDR_F_BRACKET_GENERATION_READ=11,MDR_F_BRACKET_GENERATION_CHANGED=12,
       MDR_F_STORAGE_CHANGED=13,MDR_F_EXTENT_INVALID=14 };   /* 173: 3 (HEADER_MISMATCH) is retired and no longer produced; 13/14 replace it */
#define MDR_HEADER_CONTINUITY_V2 1
static inline int mdr_read(void* user,uint64_t at,void* out,unsigned n){
 MdrBudget* b=(MdrBudget*)user;unsigned char tmp[72];
 if(!n||n>sizeof tmp||b->calls>=b->limit||n>8192-b->bytes||!binding_address(at,n))return 0;
 ++b->calls;b->bytes+=n;if(!b->read(b->user,at,tmp,n))return 0;memcpy(out,tmp,n);return 1;
}
/* Two matching generation observations bracket the live-member sample. A failed
 * read is unknown, never destruction. Expected generation-array identity stays pinned. */
static inline int mdr_capture_diag(SnapshotRead read,void* user,const ExtraMemberObservation* expected,
 uint32_t owner,unsigned max_reads,MdrFacts* output,unsigned* read_count,unsigned* failure_stage){
 MdrBudget b={read,user,0,0,max_reads};MdrFacts facts={0};ExtraMemberObservation again={0};
 unsigned char a[16],z[16],g=0,h=0;const EntityInstance* e;int ok=0;unsigned stage=MDR_F_ARGUMENT;
 if(read_count)*read_count=0;
 if(failure_stage)*failure_stage=MDR_F_NONE;
 if(!read||!expected||!output||!owner||owner==UINT32_MAX||!max_reads||max_reads>128){if(failure_stage)*failure_stage=MDR_F_ARGUMENT;return 0;}
 e=&expected->instance;
 if(!e->session||!e->entity||e->entity==UINT32_MAX||e->index!=(e->entity&0x3fffff)||
 e->generation!=((e->entity>>22)&0xff)||!e->capacity||e->capacity>0x400000||e->index>=e->capacity||
 !binding_address(e->registry,0x90)||!binding_address(e->generations,e->capacity)||!expected->manager||
 !binding_u64(expected->descriptor)){if(failure_stage)*failure_stage=MDR_F_ARGUMENT;return 0;}
 /* the original compound conditions are split in the SAME order and with the same short-circuit, one stage per operand */
 if(!mdr_read(&b,e->registry+0x80,a,16)){stage=MDR_F_HEADER_READ;goto done;}
 /* 173 header continuity. Registry+0x80 is an EXTENT used only as a bounds check, never an entity identifier (LIFETIME_SOURCES, local-slot-3); every other
  * remembered-token comparison in the framework already uses entity_instance_same_lifetime, which excludes it. Storage identity stays strict: a moved
  * generations array still refuses. The extent is checked afresh against the CURRENT view and both header reads must still be byte-identical (bracket below). */
 if(binding_u64(a+8)!=e->generations){stage=MDR_F_STORAGE_CHANGED;goto done;}
 {uint32_t current_extent=binding_u32(a);
  if(!current_extent||current_extent>0x400000||e->index>=current_extent||!binding_address(e->generations,current_extent)){stage=MDR_F_EXTENT_INVALID;goto done;}}
 if(!mdr_read(&b,e->generations+e->index,&g,1)){stage=MDR_F_GENERATION_READ;goto done;}
 facts.observed_generation=g;
 if(g!=e->generation){facts.kind=MDR_DESTROYED;}
 else {
  if(!extra_member_capture(mdr_read,&b,e->session,e->registry,expected->manager,e->entity,
       binding_u64(expected->descriptor),&facts.live)){stage=MDR_F_MEMBER_CAPTURE;goto done;}
  if(!entity_instance_same_lifetime(e,&facts.live.instance)){stage=MDR_F_MEMBER_LIFETIME;goto done;}
  if(!extra_member_capture(mdr_read,&b,e->session,e->registry,expected->manager,e->entity,
       binding_u64(expected->descriptor),&again)){stage=MDR_F_MEMBER_CAPTURE_AGAIN;goto done;}
  if(memcmp(&facts.live,&again,sizeof again)){stage=MDR_F_MEMBER_SAMPLES_DIFFER;goto done;}
  facts.kind=facts.live.parent==owner?MDR_PRESENT:MDR_DETACHED;
 }
 if(!mdr_read(&b,e->registry+0x80,z,16)){stage=MDR_F_BRACKET_HEADER_READ;goto done;}
 if(memcmp(a,z,16)){stage=MDR_F_BRACKET_HEADER_CHANGED;goto done;}
 if(!mdr_read(&b,e->generations+e->index,&h,1)){stage=MDR_F_BRACKET_GENERATION_READ;goto done;}
 if(h!=g){stage=MDR_F_BRACKET_GENERATION_CHANGED;goto done;}
 *output=facts;ok=1;stage=MDR_F_NONE;
done:if(read_count)*read_count=b.calls;if(failure_stage)*failure_stage=ok?MDR_F_NONE:stage;return ok;
}
/* Compatibility: existing callers keep the original signature and behavior. */
static inline int mdr_capture(SnapshotRead read,void* user,const ExtraMemberObservation* expected,
 uint32_t owner,unsigned max_reads,MdrFacts* output,unsigned* read_count){
 return mdr_capture_diag(read,user,expected,owner,max_reads,output,read_count,NULL);
}
#endif
