#ifndef EIF_SAMPLES_PRIVATE_REVIEW_H
#define EIF_SAMPLES_PRIVATE_REVIEW_H

/* Shared by the private provider and the authored HOST. */
static int samples_idle_authority(const BlinkReader* reader,const BlinkScope* scope,
                                  uint32_t row_index,uint64_t* manager_out)
{
    BlinkRow first={0},second={0};
    uint8_t flags=0;
    uint64_t resource=0;
    if(reader->build!=BLINK_BUILD||scope->resource!=BLINK_RESOURCE||
       !reader->current(reader->context,scope,BL_EQUIP))return 0;
    uint64_t manager=reader->manager(reader->context);
    if(!manager||blink_lookup(reader,manager,scope->member,&first)!=BL_PRESENT||
       first.index!=row_index||first.active||
       blink_lookup(reader,manager,scope->member,&second)!=BL_PRESENT||
       !blink_same_row(first,second)||
       !blink_read(reader,second.descriptor,0,&resource,sizeof resource)||resource!=scope->resource||
       !blink_read(reader,second.descriptor,0x14,&flags,sizeof flags)||!(flags&1)||
       manager!=reader->manager(reader->context)||
       !reader->current(reader->context,scope,BL_EQUIP))return 0;
    *manager_out=manager;
    return 1;
}

#endif
