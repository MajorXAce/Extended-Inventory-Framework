/* Read-only payload for both native ADS caches. Caller proves owner/thread,
 * epoch and exact request identity before AND after this sequential read. */
#ifndef USS_ADS_DUAL_BASIS_SNAPSHOT_H
#define USS_ADS_DUAL_BASIS_SNAPSHOT_H
#include "ads_entry_snapshot.h"
enum { ADS_DUAL_READS=8, ADS_DUAL_BYTES=296 };
typedef struct AdsDualBasisSnapshot {
    uint32_t recipient;
    /* These name cache locations, not a promise of source/derived freshness. */
    unsigned char controller_cache[64],basis_cache[64],request_orientation[16];
    unsigned valid,has_request;
} AdsDualBasisSnapshot;
static inline int ads_dual_read(const AdsEntryReadIo* io,AdsEntryReadResult* result,
    uint64_t at,void* out,unsigned bytes)
{
    if(!io || !io->read || !out || !result || !ads_entry_address(at,bytes) ||
       bytes>64 || result->calls>=ADS_DUAL_READS || bytes>ADS_DUAL_BYTES-result->bytes)return 0;
    ++result->calls;result->bytes+=bytes;
    if(!io->read(io->user,at,out,bytes)){result->reason=ADS_ENTRY_READ_FAILED;return 0;}
    return 1;
}
/* request==0 omits the request. Nonzero requires the outer recorder's exact
 * live request/generation proof: an arbitrary newest ring record is unsuitable.
 * Equality brackets detect changes, not atomicity or pointer reuse (ABA). */
static inline int ads_dual_basis_snapshot(const AdsEntryReadIo* io,unsigned authorized,
    uint64_t controller,uint64_t request,AdsDualBasisSnapshot* out,AdsEntryReadResult* result)
{
    AdsDualBasisSnapshot value={0},check={0};
    if(!out || !result)return 0;
    memset(out,0,sizeof(*out));*result=(AdsEntryReadResult){0};
    if(authorized!=1 || !io || !io->read || !ads_entry_address(controller,0x8c) ||
       (request && !ads_entry_address(request,0x2c)))return 0;
    if(!ads_dual_read(io,result,controller+8,&value.recipient,4) ||
       !ads_dual_read(io,result,controller+0xc,value.controller_cache,64) ||
       !ads_dual_read(io,result,controller+0x4c,value.basis_cache,64) ||
       (request && !ads_dual_read(io,result,request+0x1c,value.request_orientation,16)) ||
       !ads_dual_read(io,result,controller+8,&check.recipient,4) ||
       !ads_dual_read(io,result,controller+0xc,check.controller_cache,64) ||
       !ads_dual_read(io,result,controller+0x4c,check.basis_cache,64) ||
       (request && !ads_dual_read(io,result,request+0x1c,check.request_orientation,16)))return 0;
    result->reason=ADS_ENTRY_CHANGED;
    if(value.recipient!=check.recipient ||
       memcmp(value.controller_cache,check.controller_cache,64) ||
       memcmp(value.basis_cache,check.basis_cache,64) ||
       (request && memcmp(value.request_orientation,check.request_orientation,16)))return 0;
    value.valid=1;value.has_request=request!=0;*out=value;result->reason=ADS_ENTRY_OK;return 1;
}
#endif
