/* Hide the hip PDA when a utility takes its place (EIF-PDA-HIDE-078). Built with EIF_PDA_HIDE.
 *
 * Every character has a PDA on the hip node EIF puts a first utility on. This is drawn state only, decided by each PC
 * for every character it sees; nothing is sent.
 *
 * Mode (one value, set by a menu provider later; the default needs none):
 *   PDA_WHEN_OCCUPIED  hidden while a utility that went to that character's hip is still carried there
 *   PDA_ALWAYS         always hidden on the hip
 *   PDA_LEAVE          never touched
 *
 * The game keeps the PDA usable: player action 104 moves it to the hand, and it is shown for that. Its own
 * whole-character show/hide passes through, with "visible" turned to 0 while we hide it, and what it asked for is what
 * we put back.
 *
 * Anything that does not match (bytes, offset, descriptor, unit) leaves the PDA as the game has it.
 *
 * The including file provides cand_api, cand_mod, cand_log, gp_alloc_near and pda_hip_occupied(character). */
#ifndef EIF_PDA_HIDE_INC
#define EIF_PDA_HIDE_INC
#include "fixed_jmp_install.h"
#include "pda_hide_pins.h"
#include "split_cold_lookup.h"
#include "entity_layout.h"

enum {PDA_WHEN_OCCUPIED=0,PDA_ALWAYS=1,PDA_LEAVE=2,PDA_MODES=3};
enum {PDA_BODIES=32,PDA_MAP_BUCKETS=1024,PDA_TICK_MS=100,PDA_EMPTY_MS=500,PDA_RETRY_MS=5000,PDA_LINES=96};
enum {
 PDA_AVATAR_CELL=0x3326d20,      /* AvatarManager, read by the hand mover */
 PDA_UNIT_API_CELL=0x3326308,    /* the engine's unit table the show/hide call goes through */
 PDA_ENTITY_CELL=0x346bf98,      /* entity world that maps an entity to its unit */
 PDA_DESCRIPTOR=0xfd9d40,PDA_MOVER=0x11ae7e0
};
#define PDA_RESOURCE UINT64_C(0x1C8764D62E12925A)

typedef void (*PdaMover)(void* context,uint32_t node);
typedef const unsigned char* (*PdaDescriptor)(uint32_t entity);

typedef struct PdaAvatar {
    uintptr_t manager,map;
    uint32_t slots,empty,multiplier;
} PdaAvatar;

typedef struct PdaTarget {
    uintptr_t manager,world;
    uint32_t network,pda,unit;
} PdaTarget;

typedef struct PdaBody {
    uint32_t character;          /* 0 = free */
    PdaTarget target;           /* identity that owns this visibility request */
    int asked;                   /* the last visibility the game asked for */
    unsigned hidden,in_hand,seen,gave_up;
    uint64_t empty_since,failing_since;
} PdaBody;

static PdaBody pda_bodies[PDA_BODIES];
/* Only the active provider's one-time GAME_LOADED callback sets this. */
static uint32_t pda_mode=PDA_LEAVE;
#if defined(EIF_COMBINED_PDA_RUNTIME_MODE)
#include "pda_combined_runtime_v1.h"
static UssReadFixedPdaMode pda_boot_identity;
#elif defined(EIF_PDA_RUNTIME_MODE) && !defined(EIF_COMBINED_FIXED_PDA)
#include "split_pda_mode_v1.h"
static EifSplitPdaBootRequest pda_boot_identity;
#endif
static uintptr_t pda_game;
static Fji pda_sites;
static int32_t pda_records; /* entity-world record base qualified at both startup checks */
static PdaMover pda_mover;
static PdaDescriptor pda_descriptor;
static unsigned pda_lines,pda_on;
static uint64_t pda_next_tick;

static int pda_hip_occupied(uint32_t character);
static int pda_active(void){return pda_on!=0;}
static uint32_t pda_field(uintptr_t game);

/* The one value a menu provider sets. Ignored outside the three modes. */
static int pda_read(uintptr_t at,void* out,size_t size)
{
 if(at<0x10000||at>=UINT64_C(0x800000000000)-size)return 0;
 __try{memcpy(out,(const void*)at,size);return 1;}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
static uint32_t pda_read32(uintptr_t at){uint32_t v=0;return pda_read(at,&v,4)?v:0;}
static uintptr_t pda_readp(uintptr_t at){uintptr_t v=0;return pda_read(at,&v,sizeof v)?v:0;}

/* Robin-hood style map the game uses in both places: probe from key*multiplier until the key or an empty bucket. */
static int pda_lookup(uintptr_t map,uint32_t capacity,uint32_t empty,uint32_t multiplier,uint32_t key,uint32_t* row)
{
 if(!map||!capacity||capacity>0x100000||(capacity&(capacity-1))||!key||key==empty)return 0;
 for(uint32_t i=0;i<capacity&&i<128;++i){
  uint32_t pair[2];
  if(!pda_read(map+(uintptr_t)((key*multiplier+i)&(capacity-1))*8,pair,8))return 0;
  if(pair[0]==key){*row=pair[1];return 1;}
  if(pair[0]==empty)return 0;
 }
 return 0;
}

static int pda_avatar(uintptr_t manager,PdaAvatar* avatar)
{
 unsigned char head[20];
 avatar->manager=manager;
 if(!avatar->manager||!pda_read(avatar->manager+0xf8,head,sizeof head))return 0;
 memcpy(&avatar->map,head,8);
 memcpy(&avatar->slots,head+8,4);
 memcpy(&avatar->empty,head+12,4);
 memcpy(&avatar->multiplier,head+16,4);
 return avatar->map&&avatar->slots&&avatar->slots<=PDA_MAP_BUCKETS&&!(avatar->slots&(avatar->slots-1));
}

/* The characters the game has on this PC. */
static int pda_characters(const PdaAvatar* avatar,uint32_t* character,unsigned capacity)
{
 unsigned n=0;
 for(uint32_t i=0;i<avatar->slots&&n<capacity;++i){
  uint32_t pair[2];
  if(!pda_read(avatar->map+(uintptr_t)i*8,pair,8))return -1;
  if(!pair[0]||pair[0]==avatar->empty||pair[0]==UINT32_MAX||pair[1]>=avatar->slots)continue;
  character[n++]=pair[0];
 }
 return (int)n;
}

static uint32_t pda_network(const PdaAvatar* avatar,uint32_t offset,uint32_t character)
{
 uint32_t row;
 if(!offset||!pda_lookup(avatar->map,avatar->slots,avatar->empty,avatar->multiplier,character,&row)||
    row>=avatar->slots)return 0;
 /* The operand is bounded by pda_field and row is bounded by the native map. */
 const uintptr_t displacement=offset+(uintptr_t)row*0x78;
 if(avatar->manager>=UINT64_C(0x800000000000)-displacement-sizeof(uint32_t))return 0;
 const uint32_t network=pda_read32(avatar->manager+displacement);
 return network<0x7fff?network:0;
}

/* The entity-world record the game's own show/hide uses for this PDA. */
static int pda_record(uintptr_t world,uint32_t entity,uint64_t* address)
{
 uint32_t record;
 return world&&pda_lookup(pda_readp(world+0xf1aeb0),pda_read32(world+0xf1aeb8),pda_read32(world+0xf1aebc),
                         pda_read32(world+0xf1aec0),entity,&record)&&record<0x100000&&
        eel_record_address(world,pda_records,record,address);
}

static int pda_resource(uint32_t entity)
{
 const unsigned char* descriptor;uint64_t resource;
 if(!pda_descriptor)return 0;
 __try{descriptor=pda_descriptor(entity);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
 return descriptor&&pda_read((uintptr_t)descriptor,&resource,8)&&resource==PDA_RESOURCE;
}
static int pda_target(uint32_t character,PdaTarget* target)
{
 PdaAvatar avatar,closing;uint64_t record,current_record;
 const uint32_t offset=pda_field(pda_game);
 if(!offset||!pda_avatar(pda_readp(pda_game+PDA_AVATAR_CELL),&avatar))return 0;
 const uint32_t network=pda_network(&avatar,offset,character);
 if(!network)return 0;
 const uint32_t entity=cand_api->entity_of_network(cand_mod,network);
 if(!entity||entity==UINT32_MAX||!pda_resource(entity))return 0;
 const uintptr_t world=pda_readp(pda_game+PDA_ENTITY_CELL);
 if(!pda_record(world,entity,&record))return 0;
 const uint32_t unit=pda_read32((uintptr_t)(record+12));
 if(!unit||cand_api->entity_of_network(cand_mod,network)!=entity||
    !pda_avatar(pda_readp(pda_game+PDA_AVATAR_CELL),&closing)||closing.manager!=avatar.manager||
    pda_field(pda_game)!=offset||pda_network(&closing,offset,character)!=network||
    pda_readp(pda_game+PDA_ENTITY_CELL)!=world||!pda_record(world,entity,&current_record)||
    current_record!=record||pda_read32((uintptr_t)(record+12))!=unit)return 0;
 *target=(PdaTarget){avatar.manager,world,network,entity,unit};
 return 1;
}

static int pda_same(const PdaTarget* a,const PdaTarget* b)
{
 return a->manager==b->manager&&a->world==b->world&&a->network==b->network&&
        a->pda==b->pda&&a->unit==b->unit;
}

static int pda_current(const PdaBody* body)
{
 PdaTarget current;
 return body->target.unit&&pda_target(body->character,&current)&&pda_same(&body->target,&current);
}

/* The same table, alive check and third argument the game uses at 823979. */
static int pda_set(PdaBody* body,int visible,int restore)
{
 const uint32_t unit=body->target.unit;
 const uintptr_t table=pda_readp(pda_readp(pda_game+PDA_UNIT_API_CELL)+0x18);
 unsigned char (*alive)(uint32_t);void (*set)(uint32_t,uint32_t,uint32_t);
 if(!table||!unit)return 0;
 alive=(unsigned char(*)(uint32_t))pda_readp(table+0x720);
 set=(void(*)(uint32_t,uint32_t,uint32_t))pda_readp(table+0x658);
 if(!alive||!set)return 0;
 __try{
  if(!alive(unit)||!pda_current(body))return 0;
  if(restore)body->hidden=0;
  set(unit,visible?1u:0u,0);
  return 1;
 }
 __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}

static void pda_line(const char* what,const PdaBody* body,unsigned site)
{
 if(pda_lines>=PDA_LINES)return;
 ++pda_lines;
 cand_log("PDA %s character=%x pda=%x unit=%u asked=%d site=%x",what,body->character,body->target.pda,body->target.unit,body->asked,
          site);
}

static PdaBody* pda_body(uint32_t character,int make)
{
 PdaBody* free_at=NULL;
 if(!character)return NULL;
 for(unsigned i=0;i<PDA_BODIES;++i){
  if(pda_bodies[i].character==character)return &pda_bodies[i];
  if(!pda_bodies[i].character&&!free_at)free_at=&pda_bodies[i];
 }
 if(!make||!free_at)return NULL;
 *free_at=(PdaBody){.character=character,.asked=1};
 return free_at;
}

/* One character. want = it should be hidden now. */
static void pda_step(PdaBody* body,int want,uint64_t now)
{
 PdaTarget target;
 if(body->in_hand)return;                    /* a change applies when it is back on the hip */
 if(!want&&!body->hidden){body->failing_since=0;body->gave_up=0;return;}
 if(!pda_target(body->character,&target))return;
 if(!pda_same(&body->target,&target)){
  *body=(PdaBody){.character=body->character,.target=target,.asked=1,.seen=1};
 }
 if(want&&!body->hidden){
  if(body->gave_up)return;
  body->hidden=1;                            /* before the call, so a show from the game cannot slip between */
  if(pda_set(body,0,0)){body->failing_since=0;pda_line("hide",body,0);return;}
  body->hidden=0;
  if(!body->failing_since)body->failing_since=now;
  else if(now-body->failing_since>=PDA_RETRY_MS){body->gave_up=1;pda_line("not hidden, left visible",body,0);}
 }else if(!want){
  body->failing_since=0;body->gave_up=0;
  if(!body->hidden)return;
  pda_line(pda_set(body,body->asked,1)?"show":"show refused",body,0);
 }
}

/* Game thread, every frame. */
static void pda_tick(int mission,int stopped,uint64_t now)
{
 PdaAvatar avatar;uint32_t character[PDA_BODIES];int n;unsigned i;
 if(!pda_on)return;
 if(!mission){memset(pda_bodies,0,sizeof pda_bodies);return;}   /* nothing is sent to units of the last mission */
 if(now<pda_next_tick)return;
 pda_next_tick=now+PDA_TICK_MS;
 uintptr_t manager;
 if(!pda_read(pda_game+PDA_AVATAR_CELL,&manager,sizeof manager))return;
 if(!manager){memset(pda_bodies,0,sizeof pda_bodies);return;}
 if(!pda_avatar(manager,&avatar))return;
 n=pda_characters(&avatar,character,PDA_BODIES);
 if(n<0)return;
 for(i=0;i<PDA_BODIES;++i)pda_bodies[i].seen=0;
 const uint32_t mode=stopped?PDA_LEAVE:pda_mode;
 for(i=0;i<(unsigned)n;++i){
  int want=mode==PDA_ALWAYS;
  PdaBody* body;
  if(mode==PDA_WHEN_OCCUPIED)want=pda_hip_occupied(character[i]);
  body=pda_body(character[i],want);
  if(!body)continue;
  body->seen=1;
  if(want)body->empty_since=0;
  else if(mode==PDA_WHEN_OCCUPIED&&body->hidden){     /* a replacement leaves the hip empty for a moment */
   if(!body->empty_since)body->empty_since=now;
   if(now-body->empty_since<PDA_EMPTY_MS)continue;
  }
  pda_step(body,want,now);
 }
 for(i=0;i<PDA_BODIES;++i)                              /* the character is gone: forget, call nothing */
  if(pda_bodies[i].character&&!pda_bodies[i].seen)pda_bodies[i]=(PdaBody){0};
}

/* 8239A6, inside the game's whole-character show/hide: the call it was about to make on the PDA. */
static void pda_game_visibility(uint32_t unit,uint32_t visible,uint32_t third,uintptr_t table)
{
 void (*set)(uint32_t,uint32_t,uint32_t)=(void(*)(uint32_t,uint32_t,uint32_t))*(const uintptr_t*)(table+0x658);
 for(unsigned i=0;i<PDA_BODIES;++i){
  PdaBody* body=&pda_bodies[i];
  if(!body->character||!unit||body->target.unit!=unit||!pda_current(body))continue;
  body->asked=(visible&0xffu)!=0;
  if(body->hidden&&!body->in_hand)visible=0;
  break;
 }
 set(unit,visible,third);
}

/* The four places player action 104 moves the PDA. context+8 is the character. */
static void pda_moved(void* context,uint32_t node,int to_hand,unsigned site)
{
 PdaBody* body;
 pda_mover(context,node);
 __try{
  body=pda_body(pda_read32((uintptr_t)context+8),to_hand);
  if(!body)return;
  body->in_hand=(unsigned)to_hand;
  if(!body->hidden)return;
  pda_line(pda_set(body,to_hand?body->asked:0,0)?(to_hand?"hand":"back"):"hand call refused",body,site);
 }__except(EXCEPTION_EXECUTE_HANDLER){cand_log("PDA fault=%08lx site=%x",GetExceptionCode(),site);}
}
static void pda_to_hand(void* context,uint32_t node){pda_moved(context,node,1,0x10a2c4b);}
static void pda_to_pouch(void* context,uint32_t node){pda_moved(context,node,0,0x10a2c6f);}
static void pda_exit_first(void* context,uint32_t node){pda_moved(context,node,0,0x10a2cb4);}
static void pda_exit_second(void* context,uint32_t node){pda_moved(context,node,0,0x10a2cc7);}

/* The field's offset as the game's own instructions have it, so a mod that moves the layout is followed. */
static uint32_t pda_field(uintptr_t game)
{
 static const unsigned char show[4]={0x42,0x8b,0x94,0x35},mover[4]={0x42,0x8b,0x94,0x18};
 unsigned char a[8],b[8];uint32_t x,y;
 if(!pda_read(game+0x823859,a,sizeof a)||!pda_read(game+0x11ae897,b,sizeof b)||
    memcmp(a,show,4)||memcmp(b,mover,4))return 0;
 memcpy(&x,a+4,4);memcpy(&y,b+4,4);
 return x==y&&!(x&3)&&x>=0x1000&&x<0x4000000?x:0;
}

static int pda_layout_read(void* user,uint64_t address,void* out,unsigned size)
{(void)user;return pda_read((uintptr_t)address,out,size);}

static int pda_layout_pin(uintptr_t game,size_t size,const FjiPin* pin,unsigned under_hold)
{
 enum {PDA_UNIT_DISP=0x823971,PDA_UNIT_FIELD=12};
 unsigned char expected[sizeof pda_at_8238f8];
 int32_t records,unit;
 if(pin->rva!=0x8238f8||pin->len!=sizeof expected||
    !eel_records(pda_layout_read,NULL,game,size,&records)||records>INT32_MAX-PDA_UNIT_FIELD)return 0;
 if(under_hold&&records!=pda_records)return 0;
 memcpy(expected,pin->bytes,sizeof expected);
 unit=records+PDA_UNIT_FIELD;
 memcpy(expected+(PDA_UNIT_DISP-pin->rva),&unit,sizeof unit);
 if(!fji_equal(game+pin->rva,expected,sizeof expected))return 0;
 if(!under_hold)pda_records=records;
 return 1;
}

/* From GAME_LOADED. All five sites or none. 0 = a hold or write was left uncertain. */
static int pda_install(uintptr_t game,size_t size)
{
 static const struct {uint32_t rva,len;const unsigned char* expected;} rows[PDA_SITE_COUNT]=PDA_SITE_RVAS;
 static const FjiPin context[]=PDA_CONTEXT;
 void* const targets[PDA_SITE_COUNT]={(void*)pda_game_visibility,(void*)pda_to_hand,(void*)pda_to_pouch,
  (void*)pda_exit_first,(void*)pda_exit_second};
 static FjiSite sites[PDA_SITE_COUNT];
 FjiPlan plan;unsigned i,status;uint32_t offset;
 if(pda_mode==PDA_LEAVE||!game||size<PDA_ENTITY_CELL+8)return 1;
 offset=pda_field(game);
 if(!offset){cand_log("PDA SITES refused reason=field");return 1;}
 for(i=0;i<PDA_SITE_COUNT;++i)sites[i]=(FjiSite){rows[i].rva,rows[i].len,rows[i].expected,targets[i],0xe8};
 pda_game=game;pda_mover=(PdaMover)(game+PDA_MOVER);
 pda_descriptor=(PdaDescriptor)(game+PDA_DESCRIPTOR);
 plan=(FjiPlan){sites,PDA_SITE_COUNT,context,sizeof context/sizeof context[0],cand_api->read_code,pda_layout_pin};
 status=fji_install(&pda_sites,game,size,&plan,gp_alloc_near);
 pda_on=status==FJI_APPLIED;
 cand_log("PDA SITES status=%u why=%u site=%u written=%u of=%u offset=%x records=%x",status,pda_sites.why,pda_sites.site,
  pda_sites.written,(unsigned)PDA_SITE_COUNT,offset,(unsigned)(pda_on?pda_records:0));
 return !(pda_sites.pause.count||pda_sites.pause.release_failure||status==FJI_UNCERTAIN);
}

#ifdef EIF_COMBINED_FIXED_PDA
/* Private input from the elected boot entry, before the existing PDA installer. */
enum { PDA_BOOT_EMPTY=0, PDA_BOOT_OCCUPIED, PDA_BOOT_CONSUMED };
static volatile LONG pda_combined_boot;

#ifdef EIF_COMBINED_PDA_RUNTIME_MODE
int pda_accept_combined_startup_mode(uint32_t mode, UssReadFixedPdaMode requester)
{
 if(mode!=PDA_WHEN_OCCUPIED||!requester||
    InterlockedCompareExchange(&pda_combined_boot,PDA_BOOT_OCCUPIED,PDA_BOOT_EMPTY)!=PDA_BOOT_EMPTY)
  return 0;
 /* The elected boot callback supplies the admitted export before install.
  * Runtime resolution remains closed until the existing owner is published. */
 pda_boot_identity=requester;
 return 1;
}
#else
int pda_accept_combined_startup_mode(uint32_t mode)
{
 return mode==PDA_WHEN_OCCUPIED&&
        InterlockedCompareExchange(&pda_combined_boot,PDA_BOOT_OCCUPIED,PDA_BOOT_EMPTY)==PDA_BOOT_EMPTY;
}
#endif

static uint32_t pda_read_startup_mode(void)
{
 return InterlockedExchange(&pda_combined_boot,PDA_BOOT_CONSUMED)==PDA_BOOT_OCCUPIED
        ?PDA_WHEN_OCCUPIED:PDA_LEAVE;
}
#else
/* Loader startup has finished every init before delivering GAME_LOADED.
 * Read the boot snapshot synchronously from the exact prebuilt consumer. */
static uint32_t pda_read_startup_mode(void)
{
 typedef int (*PdaBootRequest)(uint32_t*);
 uint32_t mode=PDA_LEAVE;
 __try{
  PdaBootRequest request=(PdaBootRequest)eif_split_export(cand_api,cand_mod,
    "majorxace.eif-split-10-uss",L"eif_split_uss_private.dll","eif_pda_startup_request_v1");
  if(request&&request(&mode)&&mode<PDA_MODES){
#ifdef EIF_PDA_RUNTIME_MODE
   pda_boot_identity=request;
#endif
   return mode;
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){return PDA_LEAVE;}
 return PDA_LEAVE;
}

#endif

static int pda_startup(uintptr_t game,size_t size)
{
 pda_mode=pda_read_startup_mode();
 cand_log("PDA STARTUP mode=%u",pda_mode);
 return pda_install(game,size);
}

#if defined(EIF_COMBINED_PDA_RUNTIME_MODE) || (defined(EIF_PDA_RUNTIME_MODE) && !defined(EIF_COMBINED_FIXED_PDA))
static EifSplitStatus pda_apply_runtime_mode(EifSplitTicket ticket,int requester_matches,uint32_t mode)
{
 EifSplitTicket current={0};
 const EifSplitStatus resolved=split_provider_resolve_uss(&current);
 if(resolved!=EIF_SPLIT_OK)return resolved;
 if(ticket.owner_generation!=current.owner_generation||ticket.consumer!=current.consumer||
    !requester_matches||mode>=PDA_MODES||cand.stopped||
    InterlockedCompareExchange(&cand_startup_state,0,0)!=1||!pda_on)
  return EIF_SPLIT_REFUSED;
 pda_mode=mode;
 return EIF_SPLIT_OK;
}

#ifdef EIF_COMBINED_PDA_RUNTIME_MODE
HF_MOD_EXPORT EifSplitStatus eif_private_combined_set_pda_mode_v1(
    EifSplitTicket ticket,UssReadFixedPdaMode requester,uint32_t mode)
{
 return pda_apply_runtime_mode(ticket,requester&&requester==pda_boot_identity,mode);
}
#else
HF_MOD_EXPORT EifSplitStatus eif_split_pda_mode_v1(
    EifSplitTicket ticket,EifSplitPdaBootRequest requester,uint32_t mode)
{
 return pda_apply_runtime_mode(ticket,requester&&requester==pda_boot_identity,mode);
}
#endif
#endif
#endif
