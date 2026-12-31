/* EIF's own text table for the Equipment wheel.
 *
 * The game loads its text in one function (game.dll+12FEDC0): it releases every
 * table, then registers 17 stock tables and a phonetics table by resource name.
 * It runs at startup and again whenever the player changes language. EIF hooks
 * it, lets the stock work finish unchanged, then makes one more call to the same
 * register function with EIF's table for that language.
 *
 * eif_text_ready is what the register call answered for the current load. While
 * it is 0 the wheel keeps the default title and the plain item name.
 *
 * The hook writes no log; eif_text_report() does that from the game tick. */
#include "eif_text_table_ids.h"

#define EIF_TEXT_LOADER 0x12fedc0u
#define EIF_TEXT_REGISTER_SITE 0x12fef5bu     /* reads the engine table, then calls +3D0 */
#define EIF_TEXT_RECORD_SITE 0x12fee2cu       /* reads the language record by index */
#define EIF_TEXT_ENGINE_HOLDER 0x3326308u
#define EIF_TEXT_RECORDS 0x37c5650u
#define EIF_TEXT_ABSENT 0xffffffffu

static const unsigned char eif_text_loader_pin[]={
    0x4c,0x8b,0xdc,0x48,0x81,0xec,0x78,0x01,0x00,0x00};
static const unsigned char eif_text_register_pin[]={
    0x48,0x8b,0x0d,0xa6,0x73,0x02,0x02,0x48,0x8b,0x51,0x10,0x48,0x8b,0xc8,0x4c,0x8b,0x82,0xd0,0x03,0x00,0x00,0x41,0xff,0xd0};
static const unsigned char eif_text_record_pin[]={
    0x49,0x8b,0xac,0xff,0x50,0x56,0x7c,0x03};

typedef void (*EifTextLoader)(void* languages,uint32_t text,uint32_t voice);
typedef unsigned char (*EifTextRegister)(uint64_t name);
static EifTextLoader eif_text_original;
static const uintptr_t* eif_text_records;     /* language index -> record; record+8 is the code */
static const uintptr_t* eif_text_engine;      /* holder of the engine's function table */
static volatile LONG eif_text_ready,eif_text_loads;
static char eif_text_code[8];                 /* last load, for the report */

static void eif_text_register(uint32_t text)
{
    char code[8]={0};
    __try{
        const uintptr_t record=eif_text_records[text];
        const char* source=*(const char* const*)(record+8);
        for(unsigned i=0;i+1<sizeof code&&source[i];++i)code[i]=source[i];
        memcpy(eif_text_code,code,sizeof code);
        for(unsigned i=0;i<sizeof eif_text_tables/sizeof eif_text_tables[0];++i){
            if(strcmp(code,eif_text_tables[i].code))continue;
            const uintptr_t functions=*(const uintptr_t*)(*eif_text_engine+0x10);
            const EifTextRegister add=*(const EifTextRegister*)(functions+0x3d0);
            if(add(eif_text_tables[i].name))InterlockedExchange(&eif_text_ready,1);
            return;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&eif_text_ready,0);}
}

static void eif_text_loader_detour(void* languages,uint32_t text,uint32_t voice)
{
    InterlockedExchange(&eif_text_ready,0);   /* the stock loader releases every table first */
    eif_text_original(languages,text,voice);
    if(text!=EIF_TEXT_ABSENT)eif_text_register(text);
    InterlockedIncrement(&eif_text_loads);
}

/* 1 when the hook is in. Any mismatch leaves the stock loader alone. */
static int eif_text_install(const HfApi* api,HfMod* mod,uintptr_t game)
{
    unsigned char code[sizeof eif_text_register_pin];
    const struct{uint32_t rva;const unsigned char* bytes;size_t size;}pins[]={
        {EIF_TEXT_LOADER,eif_text_loader_pin,sizeof eif_text_loader_pin},
        {EIF_TEXT_REGISTER_SITE,eif_text_register_pin,sizeof eif_text_register_pin},
        {EIF_TEXT_RECORD_SITE,eif_text_record_pin,sizeof eif_text_record_pin}};
    if(!api->read_code||!api->hook||!game)return 0;
    for(unsigned i=0;i<sizeof pins/sizeof pins[0];++i)
        if(api->read_code(game+pins[i].rva,code,pins[i].size)||memcmp(code,pins[i].bytes,pins[i].size))return 0;
    eif_text_records=(const uintptr_t*)(game+EIF_TEXT_RECORDS);
    eif_text_engine=(const uintptr_t*)(game+EIF_TEXT_ENGINE_HOLDER);
    return !api->hook(mod,game+EIF_TEXT_LOADER,(void*)eif_text_loader_detour,(void**)&eif_text_original)&&
           eif_text_original;
}

#ifdef EIF_TEXT_PLACE_LOG
typedef const char* (*EifTextLookup)(uint32_t id);   /* 130018F and 13002B3 call +3E8 with the ID only */
/* Reads only. Shows whether the lookup returns a place inside EIF's loaded table and
 * whether that memory is writable. If so, a mod's own title could be copied there. */
static void eif_text_place(void (*log_line)(const char*,...))
{
    __try{
        const uintptr_t functions=*(const uintptr_t*)(*eif_text_engine+0x10);
        const EifTextLookup lookup=*(const EifTextLookup*)(functions+0x3e8);
        const char* title=lookup(EIF_TEXT_TITLE);
        const char* equip=lookup(EIF_TEXT_EQUIP);
        MEMORY_BASIC_INFORMATION memory={0};
        const size_t known=VirtualQuery(title,&memory,sizeof memory);
        log_line("EIF-TEXT place title=%p equip=%p distance=%lld protect=%lx type=%lx length=%u",(const void*)title,
                 (const void*)equip,(long long)(equip-title),known?memory.Protect:0ul,known?memory.Type:0ul,
                 title?(unsigned)strnlen(title,256):0u);
    }__except(EXCEPTION_EXECUTE_HANDLER){log_line("EIF-TEXT place unreadable");}
}
#endif

/* Game thread, outside the hook: one line for each language load seen. */
static void eif_text_report(void (*log_line)(const char*,...))
{
    static LONG reported;
    const LONG loads=InterlockedCompareExchange(&eif_text_loads,0,0);
    if(loads==reported)return;
    reported=loads;
    log_line("EIF-TEXT load=%ld language=%s table=%s",loads,eif_text_code[0]?eif_text_code:"none",
             InterlockedCompareExchange(&eif_text_ready,0,0)?"REGISTERED":"ABSENT");
#ifdef EIF_TEXT_PLACE_LOG
    if(InterlockedCompareExchange(&eif_text_ready,0,0))eif_text_place(log_line);
#endif
}
