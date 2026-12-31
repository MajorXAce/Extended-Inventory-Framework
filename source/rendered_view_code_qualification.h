/* Offline-qualified setup primitive. Caller proves module identity and uses
 * SDK original-code reads (normalized to 1=success); not a hook inventory.
 */
#ifndef EIF_RENDERED_VIEW_CODE_QUALIFICATION_H
#define EIF_RENDERED_VIEW_CODE_QUALIFICATION_H
#include <stdint.h>
#include <string.h>
enum { RVQ_READS=22,RVQ_BYTES=1245,RVQ_ARGUMENT,RVQ_READ_FAILED,RVQ_MISMATCH,RVQ_OK };
typedef struct RvqIo {void* user;int (*read_original)(void*,uint64_t,void*,unsigned);} RvqIo;
typedef struct RvqResult {unsigned calls,bytes,window,offset,reason;} RvqResult;
static const uint32_t rvq_rva[3]={0x317de0,0x318150,0x3f7e90};
static const unsigned rvq_sizes[3]={461,205,579};
static inline int rendered_view_code_qualify(const RvqIo* io,unsigned authorized,
    uint64_t exe,uint64_t image_size,const unsigned char* const expected[3],RvqResult* result)
{
    unsigned i,offset;unsigned char current[64];
    if(!result)return 0;*result=(RvqResult){0};result->reason=RVQ_ARGUMENT;
    if(authorized!=1 || !io || !io->read_original || !expected || exe<65536 ||
       exe>UINT64_C(0x7fffffffffff) || !image_size || image_size>UINT64_C(0x7fffffffffff)-exe)return 0;
    for(i=0;i<3;++i)if(!expected[i] || rvq_rva[i]>=image_size || rvq_sizes[i]>image_size-rvq_rva[i])return 0;
    for(i=0;i<3;++i)for(offset=0;offset<rvq_sizes[i];offset+=sizeof current){
        unsigned n=rvq_sizes[i]-offset;if(n>sizeof current)n=sizeof current;
        result->window=i;result->offset=offset;++result->calls;result->bytes+=n;
        if(!io->read_original(io->user,exe+rvq_rva[i]+offset,current,n)){
            result->reason=RVQ_READ_FAILED;return 0;}
        if(memcmp(current,expected[i]+offset,n)){result->reason=RVQ_MISMATCH;return 0;}
    }
    result->reason=RVQ_OK;return 1;
}
#endif
