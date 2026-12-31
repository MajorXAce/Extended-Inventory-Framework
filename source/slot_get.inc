/* EIF-SLOT-TABLE-026, slice 1: the game's "item in slot" function, 9B0720(manager, out, row, slot), answered for added
 * slots from the table. The game's row has no field for slot 7 and up, so its own answer there is "nothing" (9B0782).
 *
 * Nothing is compared or logged while answering. An entry answers only while the item exists, is on that character and is
 * in none of the game's own item fields. No test for host or local player: any character with an entry is answered. */
#ifndef EIF_SLOT_GET_INC
#define EIF_SLOT_GET_INC
enum {STG_ENTRY=0x9b0720,STG_UNKNOWN=0x9b0782,STG_BODY=108,STG_SHIFT=15,STG_ROWS=23,STG_TABLE=0x9b078c,STG_TABLE_BYTES=24,
      STG_FIELDS=5,STG_HAND=0x18,STG_MANAGER=0x3326738};
static const unsigned char stg_body[STG_BODY]={0x45,0x85,0xc9,0x74,0x5d,0x41,0x8b,0xc0,0x4c,0x8d,0x04,0x40,0x49,0xc1,0xe0,0x04,0x41,0x8d,0x41,0xff,0x4c,0x03,0x41,0x50,0x83,0xf8,0x05,0x77,0x45,0x4c,0x8d,0x0d,0xbc,0xf8,0x64,0xff,0x41,0x8b,0x8c,0x81,0x8c,0x07,0x9b,0x00,0x49,0x03,0xc9,0xff,0xe1,0x41,0x8b,0x00,0x89,0x02,0x48,0x8b,0xc2,0xc3,0x41,0x8b,0x40,0x04,0x89,0x02,0x48,0x8b,0xc2,0xc3,0x41,0x8b,0x40,0x08,0x89,0x02,0x48,0x8b,0xc2,0xc3,0x41,0x8b,0x40,0x0c,0x89,0x02,0x48,0x8b,0xc2,0xc3,0x41,0x8b,0x40,0x10,0x89,0x02,0x48,0x8b,0xc2,0xc3,0xc7,0x02,0x00,0x00,0x00,0x00,0x48,0x8b,0xc2,0xc3};
/* Offsets in the body of the values that may move with the game's data: row size, rows pointer, four item fields. */
static const unsigned char stg_moves[]={STG_SHIFT,STG_ROWS,0x3d,0x47,0x51,0x5b};
void* stg_original;
static uintptr_t stg_game;
static uint32_t stg_stride,stg_rows_at,stg_field[STG_FIELDS];
static unsigned stg_answered,stg_none;
static volatile LONG stg_off_thread,stg_faults;
static uint64_t stg_reported_at,stg_reported_total;

/* The item of one entry if it is still this character's and only EIF holds it; else 0. */
static uint32_t stg_item(Reader* reader,const CtEntry* entry,uintptr_t row)
{
    EntityInstance now;ExtraMemberObservation seen={0};uintptr_t wieldables=0;uint32_t field=0;unsigned i;
    if(!entity_instance_capture(extra_platform_read,reader,ct_table.session,entry->registry,entry->item,&now)||
       now.generation!=entry->generation)return 0;
    if(!get_ptr(reader,stg_game+0x3326dc0,&wieldables)||
       !extra_member_capture(extra_platform_read,reader,ct_table.session,entry->registry,wieldables,
                             entry->item,entry->resource,&seen)||seen.parent!=entry->character)return 0;
    for(i=0;i<=STG_FIELDS;++i)
        if(!get(reader,row+(i<STG_FIELDS?stg_field[i]:STG_HAND),&field,4)||field==entry->item)return 0;
    return entry->item;
}

static uint32_t stg_find(uintptr_t manager,uintptr_t row,uint32_t slot)
{
    Reader reader={0};uintptr_t own=0,rows=0;uint32_t index,at=0;unsigned i;
    if(cand.stopped)return 0;
    ct_session(&ct_table,cand_session.epoch_cell);
    reader.api=cand_api;reader.slot=-1;
    if(!get_ptr(&reader,stg_game+STG_MANAGER,&own)||own!=manager||!get_ptr(&reader,manager+stg_rows_at,&rows)||
       row<rows||(row-rows)%stg_stride||(row-rows)/stg_stride>=4096)return 0;
    index=(uint32_t)((row-rows)/stg_stride);
    for(i=0;i<CT_CAPACITY;++i){
        const CtEntry* entry=&ct_table.entries[i];
        if(entry->character&&entry->slot==slot&&lookup(&reader,manager+0x28,entry->character,&at)&&at==index)
            return stg_item(&reader,entry,row);
    }
    return 0;
}

/* From stg_detour, for slots 9 and up only. The table belongs to one thread; anywhere else the game's answer stands. */
uint32_t* stg_answer(uintptr_t manager,uint32_t* out,uintptr_t row,uint32_t slot)
{
    uint32_t item=0;
    if(!cand_session.thread||GetCurrentThreadId()!=cand_session.thread)InterlockedIncrement(&stg_off_thread);
    else{
        __try{item=stg_find(manager,row,slot);}
        __except(EXCEPTION_EXECUTE_HANDLER){item=0;InterlockedIncrement(&stg_faults);}
        if(item)++stg_answered;else ++stg_none;
    }
    *out=item;return out;
}

#if defined(EIF_SLOT_TABLE_AIM_END) || defined(EIF_SLOT_TABLE_AIM_SHADOW) || defined(EIF_SLOT_TABLE_LAST_WEAPON)
#include "slot_table_readback.inc"
#endif

/* Owner tick: totals only, at most twice a minute. */
static void stg_report(void)
{
#if defined(EIF_SLOT_TABLE_AIM_END) || defined(EIF_SLOT_TABLE_AIM_SHADOW)
    stg_readback_report();
#endif
    const uint64_t total=(uint64_t)stg_answered+stg_none+(uint64_t)stg_off_thread+(uint64_t)stg_faults,now=GetTickCount64();
    if(total==stg_reported_total||now-stg_reported_at<30000)return;
    stg_reported_at=now;stg_reported_total=total;
    cand_log("SLOT-GET answered=%u none=%u off_thread=%ld faults=%ld",stg_answered,stg_none,stg_off_thread,stg_faults);
}

/* The body must be the expected one except for the values read out of it here. */
static int stg_decode(const unsigned char* body)
{
    unsigned i,j;
    for(i=0;i<STG_BODY;++i){
        for(j=0;j<sizeof stg_moves&&stg_moves[j]!=i;++j);
        if(j==sizeof stg_moves&&body[i]!=stg_body[i])return 0;
    }
    if(!body[STG_SHIFT]||body[STG_SHIFT]>8||(body[STG_ROWS]&7)||body[STG_ROWS]>0x78)return 0;
    stg_stride=3u<<body[STG_SHIFT];
    stg_rows_at=body[STG_ROWS];
    stg_field[0]=0; /* the first field's instruction has no offset byte; another offset there changes its length */
    stg_field[1]=body[0x3d];stg_field[2]=body[0x47];stg_field[3]=body[0x51];stg_field[4]=body[0x5b];
    for(i=1;i<STG_FIELDS;++i)if((stg_field[i]&3)||stg_field[i]>=0x80||stg_field[i]+4>stg_stride)return 0;
    return 1;
}

static void stg_install(uintptr_t game,size_t size)
{
    unsigned char body[STG_BODY],table[STG_TABLE_BYTES],after[STG_TABLE_BYTES];
    if(stg_original||!game||size<STG_TABLE+STG_TABLE_BYTES||!cand_api->read_code||!cand_api->hook)return;
    if(cand_api->read_code(game+STG_ENTRY,body,sizeof body)||!stg_decode(body)||
       cand_api->read(game+STG_TABLE,table,sizeof table)){cand_log("SLOT-GET install=REFUSED site=pins");return;}
    stg_game=game;ct_game=game;
    if(cand_api->hook(cand_mod,game+STG_UNKNOWN,(void*)stg_detour,&stg_original)||!stg_original){
        cand_log("SLOT-GET install=REFUSED site=hook");return;}
    /* The game's jump table starts 10 bytes after the hooked address. A 5-byte jump leaves it; a loader that had to use a
     * long one would not, and that must show in the log. */
    cand_log("SLOT-GET install=HOOKED stride=%u rows=%x table_intact=%d",stg_stride,stg_rows_at,
             !cand_api->read(game+STG_TABLE,after,sizeof after)&&!memcmp(table,after,sizeof table));
}
#endif
