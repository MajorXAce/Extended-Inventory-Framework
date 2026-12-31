/* Diagnostic field snapshot only. Caller proves module/code/owner/session/thread
 * before capture and closes that context before journaling. No hooks/native calls.
 * Stable metadata/values are not allocation, generation or atomic-publication proof. */
#ifndef EIF_ADS_POINT_SNAPSHOT_H
#define EIF_ADS_POINT_SNAPSHOT_H
#include <stdint.h>
#include <string.h>
enum { APS_PROBES=128,APS_ROWS=4096,APS_READS=282,APS_BYTES=2316 };
enum { APS_ARGUMENT,APS_READ_FAILED,APS_LAYOUT,APS_ACTOR,APS_REQUEST,APS_CHANGED,APS_OK };
typedef struct ApsIo {void* user;int(*read)(void*,uint64_t,void*,unsigned);} ApsIo;
typedef struct ApsBudget {unsigned calls,bytes,reason;} ApsBudget;
typedef struct ApsKey {uint64_t manager,buckets,bucket,descriptor,row;uint32_t index,count;unsigned char table[20];} ApsKey;
typedef struct ApsValue {unsigned char point[12],request_prefix[16],request_fields[16];uint64_t flags;unsigned nonfinite;} ApsValue;
typedef struct AdsPointSnapshot {ApsKey key;ApsValue samples[2];uint32_t actor,weapon,has_request,point_equal,flags_equal,request_equal,valid;} AdsPointSnapshot;
static inline uint16_t aps_u16(const void* p){uint16_t v;memcpy(&v,p,2);return v;}
static inline uint32_t aps_u32(const void* p){uint32_t v;memcpy(&v,p,4);return v;}
static inline uint64_t aps_u64(const void* p){uint64_t v;memcpy(&v,p,8);return v;}
static inline int aps_address(uint64_t p,uint64_t n){return n&&p>=65536&&p<=UINT64_C(0x7fffffffffff)-n;}
static inline int aps_read(const ApsIo* io,ApsBudget* b,uint64_t a,void* p,unsigned n)
{
 if(!aps_address(a,n)||n>64||b->calls>=APS_READS||b->bytes>APS_BYTES||n>APS_BYTES-b->bytes){b->reason=APS_LAYOUT;return 0;}
 ++b->calls;b->bytes+=n;
 if(!io->read(io->user,a,p,n)){b->reason=APS_READ_FAILED;return 0;}return 1;
}
static inline int aps_key(const ApsIo* io,ApsBudget* b,uint64_t game,uint32_t actor,ApsKey* k)
{
 unsigned i;unsigned char bucket[8];uint32_t cap,empty,mult,id=0;
 if(!aps_read(io,b,game+0x3326d20,&k->manager,8))return 0;
 if((k->manager&7)||!aps_address(k->manager,0x118)){b->reason=APS_LAYOUT;return 0;}
 if(!aps_read(io,b,k->manager+0xf8,k->table,20)||!aps_read(io,b,k->manager+0x70,&k->count,4))return 0;
 k->buckets=aps_u64(k->table);cap=aps_u32(k->table+8);empty=aps_u32(k->table+12);mult=aps_u32(k->table+16);
 if(!cap||cap>APS_ROWS||(cap&(cap-1))||!k->count||k->count>APS_ROWS||actor==empty||(k->buckets&3)||!aps_address(k->buckets,(uint64_t)cap*8)){b->reason=APS_LAYOUT;return 0;}
 /* Native buckets are two DWORDs at +0/+4; inline storage can be 4-byte aligned. */
 k->index=UINT32_MAX;
 for(i=0;i<cap&&i<APS_PROBES;++i){uint32_t pos=(actor*mult+i)&(cap-1);k->bucket=k->buckets+(uint64_t)pos*8;
  if(!aps_read(io,b,k->bucket,bucket,8))return 0;
  if(aps_u32(bucket)==actor){k->index=aps_u32(bucket+4);break;}if(aps_u32(bucket)==empty)break;}
 if(k->index>=k->count){b->reason=APS_ACTOR;return 0;}
 if(!aps_read(io,b,k->manager+0x110+(uint64_t)k->index*8,&k->descriptor,8))return 0;
 if((k->descriptor&7)||!aps_address(k->descriptor,12)){b->reason=APS_LAYOUT;return 0;}
 if(!aps_read(io,b,k->descriptor+8,&id,4))return 0;
 if(id!=actor){b->reason=APS_ACTOR;return 0;}
 k->row=k->manager+0x53d8b0+(uint64_t)k->index*0x1238;
 if(!aps_address(k->manager,0x53d8b0+(uint64_t)k->index*0x1238+0x10f0)){b->reason=APS_LAYOUT;return 0;}
 return 1;
}
static inline int aps_prefix(const unsigned char* p,uint32_t actor,uint32_t weapon)
{return aps_u16(p)==6&&aps_u32(p+4)==actor&&aps_u32(p+8)==weapon;}
static inline int aps_value(const ApsIo* io,ApsBudget* b,const ApsKey* k,uint64_t request,uint32_t actor,uint32_t weapon,ApsValue* v)
{
 unsigned i;
 if(!aps_read(io,b,k->row+0x10e4,v->point,12)||!aps_read(io,b,k->row+0xfd0,&v->flags,8))return 0;
 for(i=0;i<3;++i)if((aps_u32(v->point+i*4)&UINT32_C(0x7f800000))==UINT32_C(0x7f800000))v->nonfinite|=1u<<i;
 if(request){if(!aps_read(io,b,request,v->request_prefix,16))return 0;if(!aps_prefix(v->request_prefix,actor,weapon)){b->reason=APS_REQUEST;return 0;}
  if(!aps_read(io,b,request+0x80,v->request_fields,16))return 0;}
 return 1;
}
static inline int aps_close(const ApsIo* io,ApsBudget* b,uint64_t game,uint32_t actor,uint64_t request,const ApsKey* k,const ApsValue* v)
{
 uint64_t root=0,descriptor=0;uint32_t count=0,id=0;unsigned char table[20],bucket[8],prefix[16];
 if(!aps_read(io,b,game+0x3326d20,&root,8)||!aps_read(io,b,k->manager+0xf8,table,20)||!aps_read(io,b,k->manager+0x70,&count,4)||!aps_read(io,b,k->bucket,bucket,8)||!aps_read(io,b,k->manager+0x110+(uint64_t)k->index*8,&descriptor,8)||!aps_read(io,b,k->descriptor+8,&id,4))return 0;
 if(root!=k->manager||memcmp(table,k->table,20)||count!=k->count||aps_u32(bucket)!=actor||aps_u32(bucket+4)!=k->index||descriptor!=k->descriptor||id!=actor){b->reason=APS_CHANGED;return 0;}
 if(request){if(!aps_read(io,b,request,prefix,16))return 0;if(memcmp(prefix,v->request_prefix,16)){b->reason=APS_CHANGED;return 0;}}
 if(!aps_read(io,b,game+0x3326d20,&root,8))return 0;
 if(root!=k->manager){b->reason=APS_CHANGED;return 0;}return 1;
}
static inline int aps_same_key(const ApsKey* a,const ApsKey* b)
{return a->manager==b->manager&&a->buckets==b->buckets&&a->bucket==b->bucket&&a->descriptor==b->descriptor&&a->row==b->row&&a->index==b->index&&a->count==b->count&&!memcmp(a->table,b->table,20);}
static inline int ads_point_capture(const ApsIo* io,uint64_t game,uint32_t actor,uint32_t weapon,uint64_t request,AdsPointSnapshot* output,ApsBudget* budget)
{
 ApsBudget b={0};AdsPointSnapshot local={0};ApsKey second={0};int ok=0;
 if(!io||!io->read||!output||!actor||actor==UINT32_MAX||!weapon||weapon==UINT32_MAX||!aps_address(game,0x3326d28)||(request&&!aps_address(request,0x90)))goto done;
 if(!aps_key(io,&b,game,actor,&local.key)||!aps_value(io,&b,&local.key,request,actor,weapon,&local.samples[0])||!aps_key(io,&b,game,actor,&second)||!aps_value(io,&b,&second,request,actor,weapon,&local.samples[1]))goto done;
 if(!aps_same_key(&local.key,&second)){b.reason=APS_CHANGED;goto done;}
 if(!aps_close(io,&b,game,actor,request,&local.key,&local.samples[1]))goto done;
 local.actor=actor;local.weapon=weapon;local.has_request=request!=0;local.point_equal=!memcmp(local.samples[0].point,local.samples[1].point,12);local.flags_equal=local.samples[0].flags==local.samples[1].flags;local.request_equal=!request||!memcmp(local.samples[0].request_fields,local.samples[1].request_fields,16);local.valid=1;*output=local;b.reason=APS_OK;ok=1;
done:if(budget)*budget=b;return ok;
}
#endif
