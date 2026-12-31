/* Diagnostic wrapper around unchanged entity_instance_capture. No extra reads.
 * Partial observations are never an EntityInstance or admission authority. */
#ifndef USS_ENTITY_INSTANCE_PROBE_H
#define USS_ENTITY_INSTANCE_PROBE_H
#include "entity_instance.h"
typedef struct EntityInstanceProbe {
 const char* reason;uint32_t entity,capacity,index;uint64_t generations;
 unsigned expected_generation,first_generation,last_generation,header_seen,first_seen,last_seen,reads;
} EntityInstanceProbe;
typedef struct EipReader {SnapshotRead read;void* user;EntityInstanceProbe* probe;unsigned char header[16];} EipReader;
static inline int eip_read(void* user,uint64_t at,void* out,unsigned size)
{
 EipReader* r=user;EntityInstanceProbe* p=r->probe;unsigned n=p->reads++;
 static const char* const failures[]={"HEADER_READ","GENERATION_READ","HEADER_RECHECK_READ","GENERATION_RECHECK_READ"};
 p->reason=n<4?failures[n]:"UNEXPECTED_READ";
 if(!r->read||!r->read(r->user,at,out,size))return 0;
 if(n==0&&size==16){
  memcpy(r->header,out,16);p->header_seen=1;p->capacity=binding_u32(out);p->generations=binding_u64((unsigned char*)out+8);
  if(!p->capacity||p->capacity>0x400000)p->reason="CAPACITY";
  else if(p->index>=p->capacity)p->reason="INDEX_BOUNDS";
  else if(!binding_address(p->generations,p->capacity))p->reason="GENERATION_ADDRESS";
 }else if(n==1&&size==1){p->first_seen=1;p->first_generation=*(unsigned char*)out;p->reason="GENERATION_MISMATCH";}
 else if(n==2&&size==16){p->reason=memcmp(r->header,out,16)?"HEADER_CHANGED":"HEADER_RECHECKED";}
 else if(n==3&&size==1){p->last_seen=1;p->last_generation=*(unsigned char*)out;p->reason="GENERATION_CHANGED";}
 return 1;
}
static inline int entity_instance_probe(SnapshotRead read,void* user,uint64_t session,uint64_t registry,
 uint32_t entity,EntityInstance* output,EntityInstanceProbe* diagnostic)
{
 EntityInstanceProbe p={0};EipReader reader={0};int ok;
 p.reason="ARGUMENTS";p.entity=entity;p.index=entity&0x3fffff;p.expected_generation=(entity>>22)&0xff;
 if(!entity||entity==UINT32_MAX)p.reason="INVALID_ID";
 else if(!binding_address(registry,0x90))p.reason="REGISTRY_ADDRESS";
 reader.read=read;reader.user=user;reader.probe=&p;
 ok=entity_instance_capture(eip_read,&reader,session,registry,entity,output);
 if(ok)p.reason="COMPLETE";
 if(diagnostic)*diagnostic=p;
 return ok;
}
#endif
