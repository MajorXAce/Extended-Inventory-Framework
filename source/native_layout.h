/* Decode one reviewed x64 instruction whose only variable bytes are a positive
 * disp32. A successful read proves instruction shape, not owner or row identity.
 * Callers qualify the active object and re-read the operand at their close. */
#ifndef EIF_NATIVE_LAYOUT_H
#define EIF_NATIVE_LAYOUT_H
#include <stdint.h>
#include <string.h>

typedef int (*EifLayoutRead)(void*,uint64_t,void*,unsigned);
typedef struct EifLayoutSite {
    uint32_t rva;
    unsigned prefix_size;
    unsigned char prefix[12];
} EifLayoutSite;

static inline int eif_layout_displacement(EifLayoutRead read,void* user,
    uint64_t game,uint64_t size,const EifLayoutSite* site,uint32_t* out)
{
    unsigned char code[16];
    int32_t displacement;
    if(!read||!site||!out||game<0x10000||game>=UINT64_C(0x800000000000)||
       size>UINT64_C(0x800000000000)-game||!site->prefix_size||
       site->prefix_size>sizeof(site->prefix)||site->rva>size||
       site->prefix_size+4>size-site->rva||
       !read(user,game+site->rva,code,site->prefix_size+4)||
       memcmp(code,site->prefix,site->prefix_size))return 0;
    memcpy(&displacement,code+site->prefix_size,sizeof(displacement));
    if(displacement<=0)return 0;
    *out=(uint32_t)displacement;
    return 1;
}
static inline uint32_t eif_avatar_lane_capacity(uint32_t base,uint32_t stride,uint32_t end)
{
    const uint32_t gap=0x420;
    if(!stride || end<=base || end-base<=gap)return 0;
    const uint32_t span=end-base-gap;
    return span%stride==0 ? span/stride : 0;
}
#endif
