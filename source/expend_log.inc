/* Why does a spent weapon in an added slot stay? (EXPEND-LOG, solo 053s). Built with EIF_EXPEND_LOG. Read only.
 *
 * Added after the permission and release logs in pair_expenditure.inc: these hooks sit on the entry of each discard handler
 * the game runs for an empty expendable, so "the handler never ran" and "it ran and EIF said no" look different. They pass
 * every argument on unchanged. Each handler is logged once per change of event, for our own character only. */
#ifndef EIF_EXPEND_LOG_INC
#define EIF_EXPEND_LOG_INC
typedef uint64_t (*XlgHandler)(uint64_t,uint64_t,uint64_t,uint64_t);
enum {XLG_HANDLERS=8};
/* Entry, and the CALL or tail JMP inside it that EIF patched. */
static const uint32_t xlg_entry[XLG_HANDLERS]={0x10a2430,0x10a24f0,0x10a2630,0x10a26c0,0x10a2530,0x10a25f0,0x1118b40,0x1118bb0};
static const uint32_t xlg_site[XLG_HANDLERS]={0x10a24c7,0x10a251e,0x10a2697,0x10a26ee,0x10a25c7,0x10a261e,0x1118b92,0x1118bde};
static void* xlg_original[XLG_HANDLERS];
static uint32_t xlg_last[XLG_HANDLERS];
static uintptr_t xlg_game;
static unsigned xlg_installed;

static void xlg_enter(unsigned which,uint64_t instance,uint32_t event)
{
 __try{
  const InventoryMembershipRegistry* registry=cand_registry();uint32_t owner=0;unsigned char flags=0,site[5]={0};
  const unsigned tail=which&1u;
  if(!registry||!instance||cand_api->read((uintptr_t)instance+8,&owner,4)||owner!=registry->owner.binding.owner)return;
  if(!tail&&xlg_last[which]==event+1u)return;
  xlg_last[which]=event+1u;
  cand_api->read((uintptr_t)instance+0x14,&flags,1);
  cand_api->read(xlg_game+xlg_site[which],site,5);
  XLOG("handler=%x event=%x owner=%u flags=%02x patched_site=%02x%02x%02x%02x%02x",xlg_entry[which],tail?0xffffu:event,owner,flags,
       site[0],site[1],site[2],site[3],site[4]);
 }__except(EXCEPTION_EXECUTE_HANDLER){XLOG("handler=%x fault=%08lx",xlg_entry[which],GetExceptionCode());}
}
#define XLG_DETOUR(n) static uint64_t xlg_detour##n(uint64_t a,uint64_t b,uint64_t c,uint64_t d) \
 {xlg_enter(n,a,(uint32_t)b);return ((XlgHandler)xlg_original[n])(a,b,c,d);}
XLG_DETOUR(0) XLG_DETOUR(1) XLG_DETOUR(2) XLG_DETOUR(3) XLG_DETOUR(4) XLG_DETOUR(5) XLG_DETOUR(6) XLG_DETOUR(7)

/* The game's own start of the discard, 753A10(weapon manager, weapon). It returns without a word when the weapon has
 * rounds left, has no owner, or the owner already runs that ability. This says which, for EIF's own weapons only. */
typedef void (*XlgEmpty)(uint64_t,uint64_t,uint64_t,uint64_t);
typedef uint32_t (*XlgRounds)(uintptr_t,uint32_t);
typedef uintptr_t (*XlgData)(uintptr_t);
typedef uint32_t (*XlgRunning)(uintptr_t,uint32_t);
enum {XLG_EMPTY=0x753a10,XLG_ROUNDS=0x743b90,XLG_DATA=0x509a40,XLG_RUNNING=0x7cbe60};
static const unsigned char xlg_empty_pin[32]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x30,0x8b,0x3d};
static const unsigned char xlg_rounds_pin[32]={0x48,0x89,0x5c,0x24,0x20,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x20,0x3b,0x15,0x7d,0x00,0xd4,0x02,0x8b,0xda,0x4c,0x8b,0xc9,0x74,0x42,0x44,0x8b,0x41,0x30,0x45,0x33};
static const unsigned char xlg_data_pin[32]={0x48,0x83,0xec,0x28,0x4c,0x8b,0xd1,0x48,0x85,0xc9,0x75,0x07,0x33,0xc0,0x48,0x83,0xc4,0x28,0xc3,0x8b,0x41,0x08,0x3b,0x05,0xc8,0xa1,0xf7,0x02,0x0f,0x84,0x93,0x00};
static const unsigned char xlg_running_pin[32]={0x48,0x83,0xec,0x08,0x3b,0x15,0xb6,0x7d,0xcb,0x02,0x4c,0x8b,0x15,0xcf,0xa7,0xb5,0x02,0x75,0x07,0xb8,0xff,0xff,0xff,0xff,0xeb,0x6e,0x45,0x8b,0x4a,0x20,0x45,0x33};
static void* xlg_empty_original;
static uint32_t xlg_empty_last[4];

static void xlg_empty_enter(uintptr_t weapons,uint32_t weapon)
{
 __try{
  const InventoryMembershipRegistry* registry=cand_registry();Reader reader={0};unsigned i,selector=0;
  uint32_t at=0,rounds=0,ability=0,owner=0,running=0;unsigned char flags=0;uintptr_t entity=0,list=0,manager=0;
  if(!registry||registry->retired)return;
  for(i=0;i<IMR_CAPACITY;++i){
   const InventoryRegistryEntry* item=&registry->entries[i];
   if(item->used&&item->state&&item->state->evidence.member.entity==weapon)selector=item->selector;
  }
  if(!selector)return;
  reader.api=cand_api;reader.slot=-1;
  if(lookup(&reader,weapons+0x30,weapon,&at)&&get_ptr(&reader,weapons+0x48,&list)&&get_ptr(&reader,list+(uintptr_t)at*8,&entity)){
   const uintptr_t data=((XlgData)(xlg_game+XLG_DATA))(entity);
   get(&reader,entity+0x14,&flags,1);
   if(data)get(&reader,data+0x1cc,&ability,4);
  }
  if(get_ptr(&reader,xlg_game+0x3326660,&manager))rounds=((XlgRounds)(xlg_game+XLG_ROUNDS))(manager,weapon);
  if(get_ptr(&reader,xlg_game+0x3326730,&manager)&&lookup(&reader,manager+0x18,weapon,&at)&&get_ptr(&reader,manager+0x38,&list)&&
     get(&reader,list+(uintptr_t)at*4,&owner,4)&&owner)running=((XlgRunning)(xlg_game+XLG_RUNNING))(0,owner);
  if(xlg_empty_last[0]==weapon&&xlg_empty_last[1]==rounds&&xlg_empty_last[2]==owner&&xlg_empty_last[3]==running)return;
  xlg_empty_last[0]=weapon;xlg_empty_last[1]=rounds;xlg_empty_last[2]=owner;xlg_empty_last[3]=running;
  XLOG("out-of-ammo weapon=%u selector=%u flag=%u rounds=%u ability=%u owner=%u running=%u",
       weapon,selector,flags&1u,rounds,ability,owner,running);
 }__except(EXCEPTION_EXECUTE_HANDLER){XLOG("out-of-ammo fault=%08lx",GetExceptionCode());}
}
static void xlg_empty_detour(uint64_t a,uint64_t b,uint64_t c,uint64_t d)
{xlg_empty_enter((uintptr_t)a,(uint32_t)b);((XlgEmpty)xlg_empty_original)(a,b,c,d);}

static void xlg_empty_install(uintptr_t game,size_t size)
{
 static const struct {uint32_t rva;const unsigned char* bytes;} pin[4]={{XLG_EMPTY,xlg_empty_pin},{XLG_ROUNDS,xlg_rounds_pin},
   {XLG_DATA,xlg_data_pin},{XLG_RUNNING,xlg_running_pin}};
 unsigned char live[32];unsigned i;
 if(size<0x7cbe80||!cand_api->read_code)return;
 for(i=0;i<4;++i)if(cand_api->read_code(game+pin[i].rva,live,32)||memcmp(live,pin[i].bytes,32)){
  XLOG("out-of-ammo install=REFUSED rva=%x",pin[i].rva);return;}
 {const int refused=cand_api->hook(cand_mod,game+XLG_EMPTY,(void*)xlg_empty_detour,&xlg_empty_original);
  XLOG("out-of-ammo install hooked=%u",(unsigned)(!refused&&xlg_empty_original));}
}

/* From GAME_LOADED. A refused hook loses only that handler's line. */
static void expend_log_install(uintptr_t game,size_t size)
{
 void* const detour[XLG_HANDLERS]={(void*)xlg_detour0,(void*)xlg_detour1,(void*)xlg_detour2,(void*)xlg_detour3,
                                   (void*)xlg_detour4,(void*)xlg_detour5,(void*)xlg_detour6,(void*)xlg_detour7};
 unsigned i,hooked=0;
 if(xlg_installed||!game||size<0x1118be8||!cand_api->hook)return;
 xlg_game=game;
 for(i=0;i<XLG_HANDLERS;++i)
  if(!cand_api->hook(cand_mod,game+xlg_entry[i],detour[i],&xlg_original[i])&&xlg_original[i])++hooked;
 xlg_installed=1;
 XLOG("install hooked=%u of=%u",hooked,(unsigned)XLG_HANDLERS);
 xlg_empty_install(game,size);
}
#endif
