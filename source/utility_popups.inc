/* "+1" and "-1" popups for carried utilities (EIF-UTILITY-POPUPS-028). Built with EIF_UTILITY_POPUPS.
 *
 * The game's HUD keeps one popup record per inventory entry. 198B4B0 fills "count now" and "item now"; the panel update
 * that calls it compares them with last frame's and queues the popup, name, icon, sound and timer itself.
 * EIF borrows the support weapon's record (10) for one popup: the utility is supplied as "item now", then the record is
 * given back. A stock support change that happens meanwhile is announced afterwards.
 * Local HUD only. Nothing is sent, nothing is called in the game, and only this PC's own character is considered. */
#ifndef EIF_UTILITY_POPUPS_INC
#define EIF_UTILITY_POPUPS_INC

enum {UP_SITE=0x198b4b0,UP_SHOWING_SITE=0x198a3a1,UP_CALL_SITE=0x198a15f,UP_INVENTORY=0x3326738,
      UP_RECORD=0x2320+10*0x28,UP_TYPE=10,UP_EVENTS=4,UP_EXPIRE_MS=10000,UP_HOLD_MS=15000,UP_SWAP_MS=1000,UP_LOSS_WAIT_MS=500,UP_DEATH_MS=60000};
/* Record fields: +0 type, +4 name, +8 icon, +10 last count, +14 popup waiting, +18 count now, +1C item now, +20 last item. */
typedef void (*UpFill)(uint8_t*,uint32_t);
typedef struct {uint32_t item,owner;uint64_t at;unsigned loss,death;} UpEvent;
typedef struct {uint32_t item,name;uint64_t icon;} UpLook;
static struct {
 SRWLOCK lock;UpEvent events[UP_EVENTS];unsigned count;
 /* Touched only by the HUD hook. */
 uint8_t* panel;uint32_t showing_at,item,now_count,now_item,name,last_count,last_item;uint64_t icon,since,at;unsigned loss,shown,refused,death;
 uint32_t player;UpLook mine;   /* the name and icon a "-1" shows */
 UpLook looks[UP_EVENTS];unsigned next_look;
} up={SRWLOCK_INIT};
static UpFill up_original;static uintptr_t up_game;
/* Test seam. */
static uint64_t (*up_clock)(void);
static uint64_t up_now(void){return up_clock?up_clock():GetTickCount64();}
static uint32_t* up_u32(uint8_t* record,unsigned at){return (uint32_t*)(record+at);}
static uint64_t* up_u64(uint8_t* record,unsigned at){return (uint64_t*)(record+at);}

static void up_remove_locked(unsigned i){for(--up.count;i<up.count;++i)up.events[i]=up.events[i+1];}
static void up_push_locked(uint32_t item,uint32_t owner,uint64_t now,unsigned loss)
{
 if(up.count==UP_EVENTS)up_remove_locked(0);
 up.events[up.count++]=(UpEvent){item,owner,now,loss,0};
}
/* A utility this character just picked up. A loss just before it was a swap, which shows only the new item. */
static void up_note_pickup(uint32_t item,uint32_t owner)
{
 const uint64_t now=up_now();
 if(!up_original||!item||item==UINT32_MAX)return;
 AcquireSRWLockExclusive(&up.lock);
 for(unsigned i=up.count;i--;)if(up.events[i].loss&&up.events[i].owner==owner&&now-up.events[i].at<UP_SWAP_MS)up_remove_locked(i);
 up_push_locked(item,owner,now,0);
 ReleaseSRWLockExclusive(&up.lock);
 cand_log("POPUP queued kind=pickup item=%u",item);
}
/* A utility EIF no longer carries: dropped, used up or destroyed. */
static void up_note_loss(uint32_t item,uint32_t owner)
{
 const uint64_t now=up_now();unsigned skip=0;
 if(!up_original||!item||item==UINT32_MAX)return;
 AcquireSRWLockExclusive(&up.lock);
 for(unsigned i=up.count;i--;){
  const UpEvent* e=&up.events[i];
  if(e->death&&e->item==item)skip=1;                    /* the death drop already queued it */
  if(e->loss||e->owner!=owner)continue;
  if(e->item==item){up_remove_locked(i);skip=1;}        /* gone before its "+1" showed: show neither */
  else if(now-e->at<UP_SWAP_MS)skip=1;                  /* swap: the new pickup is already waiting */
 }
 if(!skip)up_push_locked(item,owner,now,1);
 ReleaseSRWLockExclusive(&up.lock);
 cand_log("POPUP %s kind=loss item=%u",skip?"skipped":"queued",item);
}
/* Dropped by the death drop. The game announces its own support weapon once the HUD can, which may be on the next
 * body, so this one outlives the body that lost it. */
static void up_note_death(uint32_t item,uint32_t owner)
{
 const uint64_t now=up_now();unsigned skip=0;
 if(!up_original||!item||item==UINT32_MAX)return;
 AcquireSRWLockExclusive(&up.lock);
 for(unsigned i=up.count;i--;)if(!up.events[i].loss&&up.events[i].item==item){up_remove_locked(i);skip=1;}
 if(!skip){up_push_locked(item,owner,now,1);up.events[up.count-1].death=1;}
 ReleaseSRWLockExclusive(&up.lock);
 cand_log("POPUP %s kind=death item=%u",skip?"skipped":"queued",item);
}
/* A death "-1" given up before it was ever on screen (the dead body's HUD, or a rebuilt one) goes back to the front.
 * It keeps its first time, so UP_DEATH_MS still ends it. */
static void up_requeue_death(void)
{
 if(!up.death||up.shown)return;
 AcquireSRWLockExclusive(&up.lock);
 if(up.count==UP_EVENTS)--up.count;
 for(unsigned i=up.count++;i;--i)up.events[i]=up.events[i-1];
 up.events[0]=(UpEvent){up.item,up.player,up.at,1,1};
 ReleaseSRWLockExclusive(&up.lock);
}
static int up_death_waiting(void)
{for(unsigned i=0;i<up.count;++i)if(up.events[i].death)return 1;return 0;}
static int up_take(uint32_t owner,int own,UpEvent* out)
{
 const uint64_t now=up_now();int found=0;
 AcquireSRWLockExclusive(&up.lock);
 for(unsigned i=0;i<up.count;){
  const UpEvent e=up.events[i];
  if(now-e.at>(e.death?UP_DEATH_MS:UP_EXPIRE_MS)||(own&&!e.death&&e.owner!=owner)){up_remove_locked(i);continue;}
  if(!own&&!e.death){++i;continue;}
  if(e.loss&&!e.death&&now-e.at<UP_LOSS_WAIT_MS)break;            /* a swap's pickup may still be on its way */
  *out=e;up_remove_locked(i);found=1;break;
 }
 ReleaseSRWLockExclusive(&up.lock);
 return found;
}
static const UpLook* up_look(uint32_t item)
{for(unsigned i=0;i<UP_EVENTS;++i)if(up.looks[i].item==item)return &up.looks[i];return NULL;}

static int up_own(uint32_t player)
{
 const InventoryMembershipRegistry* registry=cand_registry();
 return registry&&!registry->retired&&!cand.stopped&&registry->owner.binding.owner==player&&
        *(const uint64_t*)(up_game+UP_INVENTORY)==registry->owner.binding.manager;
}
/* Everything but "count now" and "item now", which the caller has already left as the game wrote them. */
static void up_give_back(uint8_t* record,const char* why)
{
 if(up.shown&&!up.loss){
  UpLook* look=NULL;
  for(unsigned i=0;i<UP_EVENTS;++i)if(up.looks[i].item==up.item)look=&up.looks[i];
  if(!look)look=&up.looks[up.next_look++%UP_EVENTS];
  *look=(UpLook){up.item,*up_u32(record,4),*up_u64(record,8)};
 }
 if(up.loss)cand_log("POPUP cache item=%u name=%x icon=%llx kept=%u",up.item,*up_u32(record,4),*up_u64(record,8),
                     *up_u32(record,4)==up.mine.name&&*up_u64(record,8)==up.mine.icon);
 /* Never on screen: take back the popup we left waiting. Left there, the game draws it later with the restored
  * (often empty) name and icon, as a check mark (049 live). */
 if(!up.shown)*up_u32(record,0x14)=0;
 *up_u32(record,4)=up.name;*up_u64(record,8)=up.icon;*up_u32(record,0x10)=up.last_count;*up_u32(record,0x20)=up.last_item;
 cand_log("POPUP finished kind=%s item=%u shown=%u why=%s",up.death?"death":up.loss?"loss":"pickup",up.item,up.shown,why);
 up.panel=NULL;
}
static void up_supply(uint8_t* record)
{
 *up_u32(record,0x18)=up.loss?0:1;*up_u32(record,0x1c)=up.item;
 /* For "-1" the game draws the record's cached name and icon (198BDDC), and a new body can clear them: keep them in. */
 if(up.loss){*up_u32(record,4)=up.mine.name;*up_u64(record,8)=up.mine.icon;}
}
/* After the game's own fill. */
static void up_after(uint8_t* panel,uint32_t player)
{
 uint8_t* const record=panel+UP_RECORD;
 if(*up_u32(record,0)!=UP_TYPE){
  if(!up.refused){up.refused=1;cand_log("POPUP refused: record 10 is type %u",*up_u32(record,0));}
  up.panel=NULL;return;
 }
 if(up.panel){
  up.now_count=*up_u32(record,0x18);up.now_item=*up_u32(record,0x1c);
  if(up.death?player!=up.player:!up_own(player)){up_requeue_death();up_give_back(record,"owner_changed");return;}
  {const unsigned waiting=*up_u32(record,0x14)!=0,showing=*up_u32(panel,up.showing_at)==UP_TYPE;
   if(showing)up.shown=1;
   if(!waiting&&!showing){up_give_back(record,"done");return;}
   if(up_now()-up.since>UP_HOLD_MS){up_requeue_death();up_give_back(record,"timeout");return;}}
  up_supply(record);return;
 }
 {const int own=up.count&&up_own(player);
 /* Only the local player's panel is filled here, so a death loss may show on a body EIF has not taken over yet. */
 if(!up.count||(!own&&!up_death_waiting()))return;
 /* Wait while the support record is busy, or changed on its own this frame. */
 if(*up_u32(record,0x14)||*up_u32(panel,up.showing_at)==UP_TYPE||
    *up_u32(record,0x18)!=*up_u32(record,0x10)||*up_u32(record,0x1c)!=*up_u32(record,0x20))return;
 {UpEvent event;const UpLook* look=NULL;
  if(!up_take(player,own,&event))return;
  if(event.loss&&!(look=up_look(event.item))){cand_log("POPUP skipped kind=loss item=%u why=no_name_icon",event.item);return;}
  up.panel=panel;up.player=player;up.death=event.death;up.item=event.item;up.loss=event.loss;up.shown=0;up.since=up_now();up.at=event.at;
  if(event.loss)up.mine=*look;
  up.name=*up_u32(record,4);up.icon=*up_u64(record,8);up.last_count=*up_u32(record,0x10);up.last_item=*up_u32(record,0x20);
  up.now_count=*up_u32(record,0x18);up.now_item=*up_u32(record,0x1c);
  up_supply(record);
  if(event.loss){*up_u32(record,0x10)=1;*up_u32(record,0x20)=event.item;}
  cand_log("POPUP started kind=%s item=%u",event.death?"death":event.loss?"loss":"pickup",event.item);
 }}
}
static void up_detour(uint8_t* panel,uint32_t player)
{
 /* Give the game its own values back before it refills: with an empty slot it leaves "item now" alone. */
 if(up.panel){
  if(up.panel!=panel){up_requeue_death();up.panel=NULL;}   /* a rebuilt panel: nothing of ours is in it */
  else __try{*up_u32(panel+UP_RECORD,0x18)=up.now_count;*up_u32(panel+UP_RECORD,0x1c)=up.now_item;}
       __except(EXCEPTION_EXECUTE_HANDLER){up.panel=NULL;}
 }
 up_original(panel,player);
 __try{up_after(panel,player);}
 __except(EXCEPTION_EXECUTE_HANDLER){up.panel=NULL;cand_log("POPUP fault=%08lx",GetExceptionCode());}
}

/* From GAME_LOADED. A refused check leaves the HUD stock. */
static void utility_popups_install(uintptr_t game,size_t size)
{
 static const unsigned char entry[17]={0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x28,0x3b,0x15,0x5d,0x87};
 static const unsigned char call[5]={0xe8,0x4c,0x13,0x00,0x00};
 static const unsigned char showing[3]={0x4d,0x63,0xbe}; /* movsxd r15,[r14+disp32]; the field may move with more players */
 unsigned char live[24];uint32_t at;void* original=NULL;
 if(up_original||!game||size<UP_INVENTORY+8||!cand_api->hook||!cand_api->read_code)return;
 if(cand_api->read_code(game+UP_SITE,live,sizeof entry)||memcmp(live,entry,sizeof entry)||
    cand_api->read_code(game+UP_CALL_SITE,live,sizeof call)||memcmp(live,call,sizeof call)||
    cand_api->read_code(game+UP_SHOWING_SITE,live,7)||memcmp(live,showing,sizeof showing)){
  cand_log("POPUP install=REFUSED site=bytes");return;}
 memcpy(&at,live+3,sizeof at);
 if(at<UP_RECORD+0x28||at>0x10000){cand_log("POPUP install=REFUSED site=showing_field at=%x",at);return;}
 up_game=game;up.showing_at=at;
 if(cand_api->hook(cand_mod,game+UP_SITE,(void*)up_detour,&original)||!original){
  cand_log("POPUP install=REFUSED site=hook");return;}
 up_original=(UpFill)original;
 cand_log("POPUP install=HOOKED showing=%x",at);
}
#endif
