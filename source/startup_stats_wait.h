#ifndef STARTUP_STATS_WAIT_H
#define STARTUP_STATS_WAIT_H
/* Holds the ship's first weapon stats pass until HellForge has installed the projectiles that mods add.
 *
 * Why: a mod weapon can use a projectile type past the game's own list (Scope of Authority's R-40 uses 353). HellForge
 * makes room for those types from its watch thread, some seconds into the start. The ship's set-up works out every
 * weapon's stats on the game thread (747590, which calls 1766B10 for each weapon). When that runs first, 1768A6B loads
 * an empty entry and 1768A85 reads +3C of it: the game crashes. It happens without EIF too; EIF only makes it likelier.
 *
 * HellForge fixed this after 0.5.0-beta (its #544 and #558): there a weapon keeps its base's projectile until the list is
 * in. So the wait asks the weapons themselves, and never starts when none of them names an added type.
 *
 * The wait changes no result and touches no data of the game, HellForge or the other mod. Without an added projectile
 * the hook is not installed at all. The names of the game's functions are ours. */

#define SSW_STATS_PASS 0x747590u   /* one argument: the table it fills */
#define SSW_WEAPON_CALL 0x747877u  /* its first call of 1766B10, the function that crashes */
#ifndef SSW_LIMIT_MS                /* the test also builds it with a short limit */
#define SSW_LIMIT_MS 15000u        /* then the pass runs anyway, as it does without EIF */
#endif
#define SSW_VANILLA_TYPES 351u     /* the game's own projectile types are 0 to 350 */
#define SSW_WEAPON_RECORD 0x514C10u /* the game's lookup: weapon -> its ProjectileWeapon record, or 0 */
#define SSW_SECOND_PROJECTILE 0x240u /* in that record; the first projectile is at +0 */
#define SSW_LIST_MAX 4096u         /* weapons in one list; more means the list was misread */
#define SSW_CONTENT_MAX 65536u     /* a list that never ends must not hang the start */

typedef uint64_t (*SswStatsPass)(void* table);
typedef const uint8_t* (*SswWeaponRecord)(uint64_t weapon);
/* The pass walks three weapon lists. Each walk starts with mov rax,[armory]; mov ecx,[rax+count]; mov edi,[rax+first]. */
static const struct{uint32_t armory,count,first;}ssw_lists[]={
    {0x7477A5u,0x7477B3u,0x7477C1u},{0x747953u,0x74795Au,0x747970u},{0x747AE8u,0x747AEFu,0x747AFDu}};
static uintptr_t ssw_game;
static SswStatsPass ssw_original;
static const volatile LONG* ssw_ready;                /* 1 once HF_EVENT_PROJECTILES_READY has fired */
static void (*ssw_log)(const char*,...);
static volatile LONG ssw_waited;                      /* one wait a session, also after the limit */
static const unsigned char ssw_entry_pin[]={0x4C,0x8B,0xDC,0x53,0x41,0x56,0x48,0x81,0xEC,0x58,0x0B,0x00,0x00};
static const unsigned char ssw_call_pin[]={0xE8,0x94,0xF2,0x01,0x01};
static const unsigned char ssw_record_pin[]={0x48,0x85,0xC9,0x74,0x71,0x48,0x8B,0x05};

/* The number of projectile types mods added. HellForge's list of them is complete from HF_EVENT_GAME_LOADED. */
static unsigned ssw_added_projectiles(const HfApi* api,HfMod* mod,char* first,size_t room)
{
    unsigned found=0;
    if(room)first[0]=0;
    if(!api->content)return 0;
    for(uint32_t i=0;i<SSW_CONTENT_MAX;++i){
        HfContent item={0};item.size=sizeof item;
        if(!api->content(mod,i,&item))break;
        if(item.kind!=HF_KIND_PROJECTILE)continue;
        if(!found++)snprintf(first,room,"%s",item.mod?item.mod:"?");
    }
    return found;
}

/* The first listed weapon whose record names an added projectile type, or 0. The offsets come from the pass's own
 * instructions as they are now, so a mod that moved the game's data is followed. *readable is 0 when they are not the
 * reviewed instructions or the data cannot be read; there is then no reason to wait. */
static uint64_t ssw_pending_weapon(uint32_t* type,int* readable)
{
    const SswWeaponRecord record_of=(SswWeaponRecord)(ssw_game+SSW_WEAPON_RECORD);
    *type=0;*readable=0;
    __try{
        for(unsigned i=0;i<sizeof ssw_lists/sizeof ssw_lists[0];++i){
            const uint8_t* load=(const uint8_t*)ssw_game+ssw_lists[i].armory;
            const uint8_t* count_at=(const uint8_t*)ssw_game+ssw_lists[i].count;
            const uint8_t* first_at=(const uint8_t*)ssw_game+ssw_lists[i].first;
            int32_t to_armory;uint32_t count_offset,first_offset;const uint8_t* armory;uint32_t count,first;
            if(load[0]!=0x48||load[1]!=0x8B||load[2]!=0x05||count_at[0]!=0x8B||count_at[1]!=0x88||first_at[0]!=0x8B||first_at[1]!=0xB8)return 0;
            memcpy(&to_armory,load+3,4);memcpy(&count_offset,count_at+2,4);memcpy(&first_offset,first_at+2,4);
            armory=*(const uint8_t* const*)(load+7+to_armory);
            if(!armory)return 0;
            memcpy(&count,armory+count_offset,4);memcpy(&first,armory+first_offset,4);
            if(count>SSW_LIST_MAX||first>SSW_LIST_MAX)return 0;
            for(uint32_t n=0;n<count;++n){
                uint64_t weapon;const uint8_t* record;uint32_t types[2];
                memcpy(&weapon,armory+8+((size_t)first+n)*32,8);
                if(!(record=record_of(weapon)))continue; /* not a projectile weapon */
                memcpy(&types[0],record,4);memcpy(&types[1],record+SSW_SECOND_PROJECTILE,4);
                for(unsigned k=0;k<2;++k)if(types[k]>=SSW_VANILLA_TYPES){*type=types[k];*readable=1;return weapon;}
            }
        }
        *readable=1;return 0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}

/* Game thread. HellForge installs the list on its own watch thread, so sleeping here does not hold it up. */
static uint64_t ssw_stats_pass_detour(void* table)
{
    if(!InterlockedCompareExchange((volatile LONG*)ssw_ready,0,0)&&!InterlockedCompareExchange(&ssw_waited,1,0)){
        uint32_t type;int readable;uint64_t weapon=ssw_pending_weapon(&type,&readable);
        if(!weapon)ssw_log(readable?"STARTUP-WAIT none: no listed weapon names an added projectile yet":
                                    "STARTUP-WAIT none: the weapon lists could not be read");
        else{
            const ULONGLONG started=GetTickCount64();ULONGLONG waited=0;LONG ready=0;
            ssw_log("STARTUP-WAIT begin weapon=%016llx projectile=%u: its projectile is not in yet",(unsigned long long)weapon,type);
            /* Also over when the weapon goes back to a vanilla type: HellForge does that when it refuses the added one. */
            while(!(ready=InterlockedCompareExchange((volatile LONG*)ssw_ready,0,0))&&
                  (waited=GetTickCount64()-started)<SSW_LIMIT_MS&&(weapon=ssw_pending_weapon(&type,&readable))!=0)Sleep(5);
            waited=GetTickCount64()-started;
            ssw_log("STARTUP-WAIT end ready=%ld waited_ms=%llu%s",ready,(unsigned long long)waited,
                ready?"":weapon?" LIMIT: continuing as without EIF":" no weapon names it any more");
        }
    }
    return ssw_original(table);
}

/* From GAME_LOADED, before the pass can run. ready must become 1 by itself later: pass NULL when the event could not be
 * registered, and nothing is installed. */
static void ssw_install(const HfApi* api,HfMod* mod,uintptr_t game,size_t size,const volatile LONG* ready,void (*log_line)(const char*,...))
{
    unsigned char entry[sizeof ssw_entry_pin],call[sizeof ssw_call_pin],record[sizeof ssw_record_pin];char first[64];
    const unsigned added=ssw_added_projectiles(api,mod,first,sizeof first);
    if(!added){log_line("STARTUP-WAIT not needed: no mod adds a projectile");return;}
    if(!ready||!game||size<SSW_WEAPON_CALL+sizeof call||!api->hook||!api->read_code||
       api->read_code(game+SSW_STATS_PASS,entry,sizeof entry)||memcmp(entry,ssw_entry_pin,sizeof entry)||
       api->read_code(game+SSW_WEAPON_CALL,call,sizeof call)||memcmp(call,ssw_call_pin,sizeof call)||
       api->read_code(game+SSW_WEAPON_RECORD,record,sizeof record)||memcmp(record,ssw_record_pin,sizeof record)){
        log_line("STARTUP-WAIT REFUSED projectiles=%u first=%s: the stats pass is not the reviewed code",added,first);return;}
    ssw_game=game;ssw_ready=ready;ssw_log=log_line;
    log_line("STARTUP-WAIT install=%s projectiles=%u first=%s",
        !api->hook(mod,game+SSW_STATS_PASS,(void*)ssw_stats_pass_detour,(void**)&ssw_original)&&ssw_original?"HOOKED":"REFUSED",added,first);
}
#endif
