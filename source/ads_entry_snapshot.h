/* Read-only payload primitive. Caller owns fresh native context and queue proof. */
#ifndef USS_ADS_ENTRY_SNAPSHOT_H
#define USS_ADS_ENTRY_SNAPSHOT_H
#include <stdint.h>
#include <string.h>

enum { ADS_ENTRY_READS=6, ADS_ENTRY_BYTES=168 };
enum { ADS_ENTRY_ARGUMENT, ADS_ENTRY_READ_FAILED, ADS_ENTRY_CHANGED, ADS_ENTRY_OK };
typedef struct AdsEntrySnapshot {
    uint32_t recipient;
    unsigned char controller_transform[64],request_orientation[16];
    unsigned valid,has_request;
} AdsEntrySnapshot;
typedef struct AdsEntryReadResult {unsigned calls,bytes,reason;} AdsEntryReadResult;
typedef struct AdsEntryReadIo {
    void* user;
    int (*read)(void*,uint64_t,void*,unsigned);
} AdsEntryReadIo;

static inline int ads_entry_address(uint64_t at,unsigned bytes)
{return bytes && at>=65536 && at<=UINT64_C(0x7fffffffffff)-bytes;}
static inline int ads_entry_read(const AdsEntryReadIo* io,AdsEntryReadResult* result,
    uint64_t at,void* out,unsigned bytes)
{
    if(!io || !io->read || !out || !result || !ads_entry_address(at,bytes) ||
       bytes>64 || result->calls>=ADS_ENTRY_READS || bytes>ADS_ENTRY_BYTES-result->bytes)return 0;
    ++result->calls;result->bytes+=bytes; /* Failed attempts also consume the budget. */
    if(!io->read(io->user,at,out,bytes)){result->reason=ADS_ENTRY_READ_FAILED;return 0;}
    return 1;
}
/* request==0 is the entry phase. A nonzero request must be the exact scoped
 * append proved by the OUTER journal, not the latest arbitrary ring record.
 * authorized is supplied only after its current thread/owner/epoch proof.
 * Recheck outer context after this primitive before committing to a journal.
 * Equality brackets detect change; they are not an atomic game snapshot. */
static inline int ads_entry_snapshot(const AdsEntryReadIo* io,unsigned authorized,
    uint64_t controller,uint64_t request,AdsEntrySnapshot* out,AdsEntryReadResult* result)
{
    AdsEntrySnapshot value={0};uint32_t recipient=0;
    unsigned char transform[64],orientation[16];
    if(!out || !result)return 0;
    memset(out,0,sizeof(*out));*result=(AdsEntryReadResult){0};
    if(authorized!=1 || !io || !io->read || !ads_entry_address(controller,0x4c) ||
       (request && !ads_entry_address(request,0x2c)))return 0;
    if(!ads_entry_read(io,result,controller+8,&value.recipient,4) ||
       !ads_entry_read(io,result,controller+0xc,value.controller_transform,64) ||
       !ads_entry_read(io,result,controller+8,&recipient,4) ||
       !ads_entry_read(io,result,controller+0xc,transform,64))return 0;
    result->reason=ADS_ENTRY_CHANGED;
    if(recipient!=value.recipient || memcmp(transform,value.controller_transform,64))return 0;
    if(request){
        if(!ads_entry_read(io,result,request+0x1c,value.request_orientation,16) ||
           !ads_entry_read(io,result,request+0x1c,orientation,16))return 0;
        result->reason=ADS_ENTRY_CHANGED;
        if(memcmp(orientation,value.request_orientation,16))return 0;
        value.has_request=1;
    }
    value.valid=1;*out=value;result->reason=ADS_ENTRY_OK;return 1;
}
#endif
