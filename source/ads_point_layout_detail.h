/* Retains metadata already returned to the point reader. No extra reads or
 * admission decisions. Partial metadata is diagnostic, never owner authority. */
#ifndef EIF_ADS_POINT_LAYOUT_DETAIL_H
#define EIF_ADS_POINT_LAYOUT_DETAIL_H
#include "ads_point_snapshot.h"
typedef struct AplHeader {
 uint64_t manager,buckets;uint32_t capacity,count,empty,multiplier;
 unsigned seen;
} AplHeader;
typedef struct AdsPointLayoutDetail {
 AplHeader headers[2];unsigned roots,calls,last_bytes,last_ok;
 uint64_t last_address;
} AdsPointLayoutDetail;
typedef struct AplObserver {const ApsIo* original;uint64_t game;AdsPointLayoutDetail* detail;} AplObserver;
static inline int apl_read(void* user,uint64_t address,void* output,unsigned bytes)
{
 AplObserver* o=(AplObserver*)user;AdsPointLayoutDetail* d=o->detail;AplHeader* h;int ok;
 ++d->calls;d->last_address=address;d->last_bytes=bytes;
 ok=o->original->read(o->original->user,address,output,bytes);d->last_ok=(unsigned)(ok!=0);
 if(!ok)return ok;
 if(address==o->game+0x3326d20&&bytes==8){
  if(d->roots<2){h=&d->headers[d->roots];h->manager=aps_u64(output);h->seen=1;}
  ++d->roots;return ok;
 }
 if(!d->roots||d->roots>2)return ok;
 h=&d->headers[d->roots-1];
 if(address==h->manager+0xf8&&bytes==20){
  const unsigned char* p=(const unsigned char*)output;
  h->buckets=aps_u64(p);h->capacity=aps_u32(p+8);h->empty=aps_u32(p+12);h->multiplier=aps_u32(p+16);h->seen|=2;
 }else if(address==h->manager+0x70&&bytes==4){h->count=aps_u32(output);h->seen|=4;}
 return ok;
}
static inline int ads_point_capture_detailed(const ApsIo* io,uint64_t game,uint32_t actor,uint32_t weapon,uint64_t request,
 AdsPointSnapshot* output,ApsBudget* budget,AdsPointLayoutDetail* detail)
{
 AplObserver observer;ApsIo wrapped;
 if(!detail)return ads_point_capture(io,game,actor,weapon,request,output,budget);
 memset(detail,0,sizeof *detail);
 if(!io||!io->read)return ads_point_capture(io,game,actor,weapon,request,output,budget);
 observer=(AplObserver){io,game,detail};wrapped=(ApsIo){&observer,apl_read};
 return ads_point_capture(&wrapped,game,actor,weapon,request,output,budget);
}
#endif
