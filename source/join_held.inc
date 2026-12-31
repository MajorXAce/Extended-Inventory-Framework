/* The held extra item at a rejoin (EIF-MULTIPLAYER-022). Built with EIF_JOIN_HELD.
 *
 * In the join sync (9B02C0) the game sends the selected slot, then, for the item in it, message 1E275179. Its lookup
 * (9B03C6) is written in place and knows slots 1 to 6, so for an added slot nothing is sent. Here that lookup is
 * answered from the added-slot table of EIF-SLOT-TABLE-026 and the game sends its own message. EIF sends nothing.
 *
 * The table is the one in carried_store.inc. Nothing is remembered as true: an entry answers only while the item exists, is on that character and is in
 * none of the game's own item fields. Stock slots never reach the table. */
#include "carried_store.inc"
#include "fixed_jmp_install.h"

enum { STJ_LOOKUP = 0x9b03b8, STJ_LOOKUP_BYTES = 64, STJ_SITE = 0x9b03f8, STJ_ROW = 0x9b0310, STJ_AFTER = 0x9b03fd,
       STJ_FIELDS = 5, STJ_HAND = 0x18, STJ_FIRST = EIF_FIRST_EXTRA_SELECTOR, STJ_LAST = EIF_LAST_EXTRA_SELECTOR, STJ_LINES = 64 };
extern void stj_bridge(void);
extern uint64_t stj_entity;
static const unsigned char stj_lookup[STJ_LOOKUP_BYTES]={0x8b,0x44,0xfe,0x1c,0x85,0xc0,0x74,0x34,0x49,0x8b,0x55,0x50,0xff,0xc8,0x83,0xf8,0x05,0x77,0x29,0x8b,0x8c,0x83,0x4c,0x05,0x9b,0x00,0x48,0x03,0xcb,0xff,0xe1,0x8b,0x1c,0xfa,0xeb,0x1a,0x8b,0x5c,0xfa,0x04,0xeb,0x14,0x8b,0x5c,0xfa,0x08,0xeb,0x0e,0x8b,0x5c,0xfa,0x0c,0xeb,0x08,0x8b,0x5c,0xfa,0x10,0xeb,0x02,0x33,0xdb,0x8b,0xcb};
/* Values in the lookup that may move with the game's data: the selected-slot field, then four item fields. */
static const unsigned char stj_moves[]={3,0x27,0x2d,0x33,0x39};
static uint32_t stj_selected,stj_field[STJ_FIELDS];
static Fji stj_sites;
static unsigned stj_lines;

/* From stj_bridge: the game found no item in this character's selected slot. 0 keeps that answer. */
uint32_t stj_answer(uint32_t character,uintptr_t row)
{
 uint32_t item=0,slot=0,field=0;const char* why="no-entry";
 __try{
  Reader reader={0};reader.api=cand_api;reader.slot=-1;
  if(cand.stopped||!get(&reader,row+stj_selected,&slot,4)||slot<STJ_FIRST||slot>STJ_LAST)return 0;
  if(GetCurrentThreadId()!=cand_session.thread)why="thread";
  else{
   ct_session(&ct_table,cand_session.epoch_cell);
   const CtEntry* entry=ct_find(&ct_table,character,slot);
   if(entry){
    if(!ct_live(&reader,entry))why="not-on-character";
    else{
     item=entry->item;why="answered";
     for(unsigned i=0;i<=STJ_FIELDS;++i)
      if(!get(&reader,row+(i<STJ_FIELDS?stj_field[i]:STJ_HAND),&field,4)||field==item){item=0;why="in-game-field";break;}
    }
   }
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){item=0;why="fault";}
 if(stj_lines<STJ_LINES){++stj_lines;cand_log("EIF23 join-held character=%x slot=%u item=%x %s",character,slot,item,why);}
 return item;
}

/* The lookup must be the expected one except for the values read out of it here. */
static int stj_decode(const unsigned char* bytes)
{
 unsigned i,j;
 for(i=0;i<STJ_LOOKUP_BYTES;++i){
  for(j=0;j<sizeof stj_moves&&stj_moves[j]!=i;++j);
  if(j==sizeof stj_moves&&bytes[i]!=stj_lookup[i])return 0;
 }
 for(i=0;i<sizeof stj_moves;++i)if((bytes[stj_moves[i]]&3)||bytes[stj_moves[i]]>=0x30)return 0;
 stj_selected=bytes[3];
 stj_field[0]=0; /* the first field's instruction has no offset byte */
 for(i=1;i<STJ_FIELDS;++i)stj_field[i]=bytes[stj_moves[i]];
 return 1;
}

static void stj_install(uintptr_t game,size_t size)
{
 static const unsigned char call[5]={0xe8,0x43,0x99,0x62,0x00};
 static const unsigned char row[22]={0x49,0x8b,0x75,0x50,0x4b,0x8d,0x3c,0x7f,0x49,0x8b,0x45,0x40,0x48,0x03,0xff,0x49,0x8b,0xcc,0x4e,0x8b,0x34,0xf8};
 static const unsigned char after[34]={0x48,0x85,0xc0,0x74,0x1d,0x48,0x8b,0xc8,0xe8,0xa6,0x8e,0xb5,0xff,0x48,0x85,0xc0,0x74,0x10,0x0f,0x28,0xde,0x45,0x33,0xc0,0x8b,0xd3,0x49,0x8b,0xcc,0xe8,0x61,0x05,0x23,0x00};
 static unsigned char lookup_bytes[STJ_LOOKUP_BYTES];
 static FjiSite sites[1];static FjiPin context[3];
 FjiPlan plan;unsigned status;
 if(!game||size<0x3326dc8||!cand_api->read_code)return;
 if(cand_api->read_code(game+STJ_LOOKUP,lookup_bytes,sizeof lookup_bytes)||!stj_decode(lookup_bytes)){
  cand_log("EIF23 join-held install=REFUSED site=lookup");return;}
 ct_game=game;stj_entity=game+0xfd9d40;
 sites[0]=(FjiSite){STJ_SITE,sizeof call,call,(void*)stj_bridge,0xe8};
 context[0]=(FjiPin){STJ_ROW,sizeof row,row,0};
 context[1]=(FjiPin){STJ_LOOKUP,sizeof lookup_bytes,lookup_bytes,0};
 context[2]=(FjiPin){STJ_AFTER,sizeof after,after,0};
 plan=(FjiPlan){sites,1,context,3,cand_api->read_code};
 status=fji_install(&stj_sites,game,size,&plan,gp_alloc_near);
 cand_log("EIF23 join-held install=%s status=%u why=%u selected=%x",status==FJI_APPLIED?"HOOKED":"REFUSED",status,
  stj_sites.why,stj_selected);
}
