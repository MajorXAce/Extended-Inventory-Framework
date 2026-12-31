/* Bounded native presence, NOT ownership authority. Port of the retained read-only
 * collector/layout. Caller must bracket with fresh owner/member lifetime evidence.
 * No native calls/writes/allocation; rechecks detect drift, not ABA/global atomicity. */
#ifndef USS_PRESENTATION_NATIVE_ADMISSION_H
#define USS_PRESENTATION_NATIVE_ADMISSION_H
#include <stdint.h>
#include <string.h>
#include "entity_layout.h"
typedef int (*PnaRead)(void*,uint64_t,void*,unsigned);
typedef struct PnaPin {uint32_t rva,size;const unsigned char* bytes;} PnaPin;
static const unsigned char pna_pin0[]={0x48,0x8b,0x05,0xd3,0xc7,0xb0,0x01,0x33,0xc9,0x44,0x8b,0x48,0x40,0x44,0x8b,0x40,0x38,0x44,0x0f,0xaf,0xcf,0x45,0x85,0xc0,0x74,0x3d,0x4c,0x8b,0x50,0x30,0x44,0x8b,0x58,0x3c,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00,0x41,0x8d,0x40,0xff,0x42,0x8d,0x14,0x09,0x48,0x23,0xd0,0x41,0x8b,0x04,0xd2,0x41,0x3b,0xc3,0x74,0x0d,0x3b,0xc7,0x74,0x0d,0xff,0xc1,0x41,0x3b,0xc8,0x72,0xe1,0xeb,0x0c,0x3b,0xc7,0x75,0x08};
static const unsigned char pna_pin1[]={0x45,0x8b,0x8a,0xb8,0xae,0xf1,0x00,0x45,0x8b,0x9a,0xc0,0xae,0xf1,0x00,0x44,0x0f,0xaf,0xd9,0x41,0x8d,0x71,0xff,0x45,0x85,0xc9,0x74,0x3d,0x49,0x8b,0x9a,0xb0,0xae,0xf1,0x00,0x41,0x8b,0xba,0xbc,0xae,0xf1,0x00,0x0f,0x1f,0x40,0x00,0x66,0x66,0x66,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00,0x8b,0xc6,0x43,0x8d,0x14,0x18,0x48,0x23,0xd0,0x48,0x8d,0x04,0xd3,0x8b,0x14,0xd3,0x3b,0xd7,0x74,0x0e,0x3b,0xd1,0x74,0x0a,0x41,0xff,0xc0,0x45,0x3b,0xc1,0x72,0xe0,0x33,0xc0};
/* Pin native lookup bodies. CALL-site ownership belongs to the separate startup
 * binding: requiring its old displacement here would reject our own installed relay. */
static const PnaPin pna_pins[]={{0x181a506,sizeof(pna_pin0),pna_pin0},{0xfd9d68,sizeof(pna_pin1),pna_pin1}};

enum {PNA_OK=0,PNA_ARGUMENT,PNA_READ,PNA_BUDGET,PNA_PIN,PNA_TABLE,PNA_MISSING,PNA_PROBES,PNA_INDEX,PNA_RECORD,PNA_DRIFT};
typedef struct PnaResult {unsigned reason,reads,bytes;uint32_t weapon_index,descriptor_index;uint64_t record;} PnaResult;
typedef struct PnaObserved {uint64_t at;unsigned size;unsigned char bytes[96];} PnaObserved;
typedef struct PnaReader {PnaRead read;void* user;PnaResult result;unsigned count;PnaObserved observed[80];} PnaReader;
static uint32_t pna_u32(const void* p){uint32_t v;memcpy(&v,p,4);return v;}
static uint64_t pna_u64(const void* p){uint64_t v;memcpy(&v,p,8);return v;}
static int pna_get(PnaReader* r,uint64_t at,void* out,unsigned size,unsigned retain)
{
 if(at<0x10000||at>=UINT64_C(0x800000000000)||!size||size>96||size>UINT64_C(0x800000000000)-at){r->result.reason=PNA_ARGUMENT;return 0;}
 if(r->result.reads>=160||size>4096-r->result.bytes||(retain&&r->count>=80)){r->result.reason=PNA_BUDGET;return 0;}
 ++r->result.reads;r->result.bytes+=size;
 if(!r->read(r->user,at,out,size)){r->result.reason=PNA_READ;return 0;}
 if(retain){PnaObserved* o=&r->observed[r->count++];o->at=at;o->size=size;memcpy(o->bytes,out,size);}
 return 1;
}
static int pna_lookup(PnaReader* r,uint64_t root,uint32_t offset,uint32_t member,uint32_t* output)
{
 unsigned char header[20],slot[8];uint64_t pointer;uint32_t capacity,empty,multiplier,probe,key,value,index;
 if(root<0x10000||root>UINT64_C(0x800000000000)-offset-20){r->result.reason=PNA_ARGUMENT;return 0;}
 if(!pna_get(r,root+offset,header,20,1))return 0;
 pointer=pna_u64(header);capacity=pna_u32(header+8);empty=pna_u32(header+12);multiplier=pna_u32(header+16);
 if(!capacity){r->result.reason=PNA_MISSING;return 0;}
 if(capacity>(1u<<20)||(capacity&(capacity-1))||pointer<0x10000||pointer>UINT64_C(0x800000000000)-(uint64_t)capacity*8){r->result.reason=PNA_TABLE;return 0;}
 for(probe=0;probe<capacity&&probe<32;++probe){
  index=(member*multiplier+probe)&(capacity-1);
  if(!pna_get(r,pointer+(uint64_t)index*8,slot,8,1))return 0;
  key=pna_u32(slot);value=pna_u32(slot+4);
  if(key==member){if(value==UINT32_MAX){r->result.reason=PNA_INDEX;return 0;}*output=value;return 1;}
  if(key==empty){r->result.reason=PNA_MISSING;return 0;}
 }
 r->result.reason=capacity<=32?PNA_MISSING:PNA_PROBES;return 0;
}
/* Result is always diagnostic (including refusal counts). No retained native pointer
 * is dereferenced by a presenter. Both indexes are observational budgets, not engine limits. */
static int pna_layout_read(void* user,uint64_t at,void* out,unsigned size)
{return pna_get((PnaReader*)user,at,out,size,1);}
static int pna_check(PnaRead read,void* user,uint64_t base,uint64_t image_size,uint32_t member,uint64_t resource,PnaResult* output)
{
 PnaReader r={0};unsigned i;unsigned char bytes[96];uint64_t weapon_root,descriptor_root,address;uint32_t sentinel;int32_t records;int ok=0;
 if(!output)return 0;r.read=read;r.user=user;r.result.reason=PNA_ARGUMENT;
 if(!read||!member||!resource||base<0x10000||image_size<0x3483c50||base>=UINT64_C(0x800000000000)||image_size>UINT64_C(0x800000000000)-base)goto done;
 for(i=0;i<sizeof(pna_pins)/sizeof(pna_pins[0]);++i){
  const PnaPin* p=&pna_pins[i];if(p->rva>image_size||p->size>image_size-p->rva)goto done;
  if(!pna_get(&r,base+p->rva,bytes,p->size,1))goto done;
  if(memcmp(bytes,p->bytes,p->size)){r.result.reason=PNA_PIN;goto done;}
 }
 if(!pna_get(&r,base+0x3483c4c,&sentinel,4,1))goto done;
 if(member==sentinel)goto done;
 if(!pna_get(&r,base+0x3326ce0,&weapon_root,8,1)||!pna_get(&r,base+0x346bf98,&descriptor_root,8,1))goto done;
 if(!pna_lookup(&r,weapon_root,0x30,member,&r.result.weapon_index)||!pna_lookup(&r,descriptor_root,0xf1aeb0,member,&r.result.descriptor_index))goto done;
 if(r.result.descriptor_index>65535){r.result.reason=PNA_INDEX;goto done;}
 if(!eel_records(pna_layout_read,&r,base,image_size,&records)){if(r.result.reason==PNA_ARGUMENT)r.result.reason=PNA_PIN;goto done;}
 if(!eel_record_address(descriptor_root,records,r.result.descriptor_index,&address))goto done;
 if(!pna_get(&r,address,bytes,16,1))goto done;
 /* Diagnostic restricted to the captured original-Silo descriptor shape. The
  * first resource/identity words must match the independently captured descriptor. */
 if(pna_u64(bytes)!=resource||pna_u32(bytes+8)!=member){r.result.reason=PNA_RECORD;goto done;}
 for(i=0;i<r.count;++i){PnaObserved* o=&r.observed[i];
  if(!pna_get(&r,o->at,bytes,o->size,0))goto done;
  if(memcmp(bytes,o->bytes,o->size)){r.result.reason=PNA_DRIFT;goto done;}
 }
 r.result.record=address;r.result.reason=PNA_OK;ok=1;
done:*output=r.result;return ok;
}
#endif

