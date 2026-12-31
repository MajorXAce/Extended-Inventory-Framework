#ifndef EIF_SAMPLES_FILL_COUNT_H
#define EIF_SAMPLES_FILL_COUNT_H

typedef enum { SAMPLES_UNKNOWN, SAMPLES_ZERO, SAMPLES_POSITIVE } SamplesAvailability;

/* Build 25480438, matching hand-origin's authoritative count row. */
static SamplesAvailability samples_count_read_mode(const BlinkReader* r,uint64_t cell,uint32_t key,
                                                   uint64_t* count,unsigned char* mode)
{
    uint64_t root=0,again=0;
    unsigned char row_mode=0,mode_again=0;
    unsigned char head[0x48],end[0x48],entry[8],last[8],desc[0x15],desc_again[0x15];
    uint32_t words[8],words_again[8];
    if(!key||!blink_read(r,cell,0,&root,8)||!blink_read(r,root,0,head,sizeof head))return SAMPLES_UNKNOWN;
    uint32_t cap=blink_u32(head),live=blink_u32(head+8),limit=blink_u32(head+0xc);
    uint64_t map=blink_u64(head+0x18),descs=blink_u64(head+0x30),rows=blink_u64(head+0x40);
    uint32_t slots=blink_u32(head+0x20),empty=blink_u32(head+0x24),mul=blink_u32(head+0x28);
    if(!slots||(slots&(slots-1u))||key==empty||!mul||!live||live>limit||limit>cap)return SAMPLES_UNKNOWN;
    for(uint32_t probe=0;probe<slots&&probe<4096u;++probe){
        uint64_t at=(uint64_t)((key*mul+probe)&(slots-1u))*8u,ptr=0,ptr_again=0;
        if(!blink_read(r,map,at,entry,sizeof entry)||blink_u32(entry)==empty)return SAMPLES_UNKNOWN;
        if(blink_u32(entry)!=key)continue;
        uint32_t row=blink_u32(entry+4);
        uint64_t data=(uint64_t)row*0x4cu+4u;
        if(row>=limit||!blink_read(r,descs,(uint64_t)row*8u,&ptr,8)||
           !blink_read(r,ptr,0,desc,sizeof desc)||
           blink_u64(desc)!=UINT64_C(0xA9936CBE561E8180)||blink_u32(desc+8)!=key||!(desc[0x14]&1)||
           (mode&&!blink_read(r,rows,data+0x44u,&row_mode,1))||
           !blink_read(r,rows,data,words,sizeof words)||!blink_read(r,rows,data,words_again,sizeof words_again)||
           (mode&&(!blink_read(r,rows,data+0x44u,&mode_again,1)||row_mode!=mode_again))||
           !blink_read(r,ptr,0,desc_again,sizeof desc_again)||memcmp(desc,desc_again,sizeof desc)||
           !blink_read(r,descs,(uint64_t)row*8u,&ptr_again,8)||ptr_again!=ptr||
           !blink_read(r,map,at,last,sizeof last)||memcmp(entry,last,sizeof entry)||
           !blink_read(r,root,0,end,sizeof end)||memcmp(head,end,sizeof head)||
           !blink_read(r,cell,0,&again,8)||again!=root||
           memcmp(words,words_again,sizeof words))return SAMPLES_UNKNOWN;
        uint64_t total=0;
        for(unsigned i=0;i<8;++i)total+=words[i];
        *count=total;
        if(mode)*mode=row_mode;
        return total?SAMPLES_POSITIVE:SAMPLES_ZERO;
    }
    return SAMPLES_UNKNOWN;
}

#define samples_count_read(reader,cell,key,count) samples_count_read_mode(reader,cell,key,count,NULL)

#endif
