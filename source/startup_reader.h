/* Concrete startup witness reader for the startup coordinator. Read-only: HfApi.read / read_code / build_id / game_state only; no hook, write, native call or allocation.
 * It fills StartupWitness from the LIVE module; the coordinator and the provider still decide what a witness means. Early NULL roots are admission evidence,
 * NOT execution exclusion. Pins are build-specific (game build 25480438) and are supplied by the caller from verified retained-image bytes. */
#ifndef USS_STARTUP_READER_H
#define USS_STARTUP_READER_H
#include <string.h>
#include "startup_patch_coordinator.h"
#include "hellforge_mod.h"
typedef struct StartupPin {uint32_t rva;uint32_t length;const uint8_t* bytes;int hook_aware;} StartupPin;
typedef struct StartupReader {
 const HfApi* api;HfMod* mod;uintptr_t game;size_t size;
 const StartupPin* pins;unsigned pin_count;
 unsigned game_loaded_event; /* the CALLER sets this only when invoked from the GAME_LOADED callback */
} StartupReader;
enum {STARTUP_PIN_MAX_LENGTH=64};
static const uint32_t startup_root_rvas[3]={0x3326d20,0x3326738,0x346d560};
static int startup_read(const StartupReader* r,uintptr_t at,void* out,size_t size)
{return r->api&&r->api->read&&r->api->read(at,out,size)==0;}
/* A hook-aware pin uses read_code (SDK 13: the bytes as they were before any HellForge hook) when the loader has it, else the raw bytes. */
static int startup_pin_matches(const StartupReader* r,const StartupPin* pin)
{
 uint8_t bytes[STARTUP_PIN_MAX_LENGTH];
 if(!pin||!pin->bytes||!pin->length||pin->length>STARTUP_PIN_MAX_LENGTH||pin->rva>r->size||pin->length>r->size-pin->rva)return 0;
 if(pin->hook_aware&&r->api->version>=13&&r->api->size>=offsetof(HfApi,read_code)+sizeof(r->api->read_code)&&r->api->read_code){
  if(r->api->read_code(r->game+pin->rva,bytes,pin->length))return 0;
 }else if(!startup_read(r,r->game+pin->rva,bytes,pin->length))return 0;
 return !memcmp(bytes,pin->bytes,pin->length);
}
enum StartupStateClass {STARTUP_STATE_INVALID,STARTUP_STATE_ABSENT,STARTUP_STATE_ZERO,STARTUP_STATE_OTHER,STARTUP_STATE_CHANGED};
typedef struct StartupStateEvidence {enum StartupStateClass kind;uint64_t root;uint32_t value;} StartupStateEvidence;
/* NONE from the SDK can hide read failure. Prove a readable/coherent raw source
 * separately. The verified instruction identifies the state root, not its value. */
static StartupStateEvidence startup_state_read(const StartupReader* r)
{
 static const uint8_t pin[7]={0x48,0x8b,0x0d,0x15,0x23,0x1e,0x03};
 StartupStateEvidence e={STARTUP_STATE_INVALID,0,0};uint8_t actual[7];uint64_t again=0;uint32_t value=0;
 if(!startup_read(r,r->game+0x144024,actual,7)||memcmp(actual,pin,7)||
  !startup_read(r,r->game+0x3326340,&e.root,8))return e;
 if(e.root&&(e.root<0x10000||e.root>UINTPTR_MAX-0xac220||!startup_read(r,(uintptr_t)e.root+0xac21c,&e.value,4)))return e;
 if(!startup_read(r,r->game+0x3326340,&again,8))return e;
 if(again!=e.root){e.kind=STARTUP_STATE_CHANGED;return e;}
 if(!e.root){e.kind=STARTUP_STATE_ABSENT;return e;}
 if(!startup_read(r,(uintptr_t)e.root+0xac21c,&value,4))return e;
 if(value!=e.value){e.kind=STARTUP_STATE_CHANGED;return e;}
 if(value<=8)e.kind=value?STARTUP_STATE_OTHER:STARTUP_STATE_ZERO;
 return e;
}
/* Returns 0 only when a required read cannot be made (an unreadable root cell or module header). A NULL or changing root is NOT a failure: it is reported in the
 * witness (roots[], coherent) and judged by startup_witness_valid. */
static int startup_reader_observe(void* user,StartupWitness* out)
{
 const StartupReader* r=user;uint64_t again[3]={0};const char* build;unsigned i;StartupStateEvidence state;
 if(!out)return 0;
 memset(out,0,sizeof(*out));
 if(!r||!r->api||!r->mod||!r->game||r->size<0x346d568||r->size>UINTPTR_MAX-r->game||!r->api->read||!r->api->build_id||!r->api->game_state||(r->pin_count&&!r->pins)||r->pin_count>16)return 0;
 out->game=r->game;out->size=r->size;
 for(i=0;i<3;++i)if(startup_read(r,r->game+startup_root_rvas[i],&out->roots[i],8))out->root_mask|=1u<<i;
 if(out->root_mask!=7)return 0;
 out->coherent=1;
 for(i=0;i<3;++i)if(!startup_read(r,r->game+startup_root_rvas[i],&again[i],8)||again[i]!=out->roots[i])out->coherent=0;
 build=r->api->build_id();out->build_matches=build&&!strcmp(build,"25480438");
 out->pins_match=r->pin_count>0;
 for(i=0;i<r->pin_count&&out->pins_match;++i)if(!startup_pin_matches(r,&r->pins[i]))out->pins_match=0;
 out->game_loaded_event=r->game_loaded_event?1:0;
 state=startup_state_read(r);
 out->state_none=r->api->game_state(r->mod)==HF_STATE_NONE&&
  (state.kind==STARTUP_STATE_ABSENT||state.kind==STARTUP_STATE_ZERO);
 if(state.kind==STARTUP_STATE_CHANGED)out->coherent=0;
 return 1;
}
#endif
