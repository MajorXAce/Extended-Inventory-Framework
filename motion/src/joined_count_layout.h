#ifndef JOINED_SAMPLES_COUNT_LAYOUT_H
#define JOINED_SAMPLES_COUNT_LAYOUT_H
#include <stdint.h>
#include <string.h>

/* 11ABBCB: imul rax,rcx,78h; mov edx,[r13+rax+disp32].
 * Check the sentinel compare and continuation while allowing the field to move. */
static int joined_samples_count_offset(const uint8_t window[30], uint32_t *offset)
{
    static const uint8_t prefix[] = {0x48,0x6b,0xc1,0x78,0x42,0x8b,0x94,0x28};
    static const uint8_t suffix[] = {
        0x81,0xfa,0xff,0x7f,0,0,0x74,0x16,0x48,0x8d,0x4c,0x24,0x30,0xe8,0xb7,0xdf,0xe2,0xff
    };
    uint32_t value;
    if(memcmp(window,prefix,sizeof prefix)||memcmp(window+12,suffix,sizeof suffix))
        return 0;
    memcpy(&value,window+8,sizeof value);
    if(!value||value>INT32_MAX||(value&3u))
        return 0;
    *offset=value;
    return 1;
}
#endif

