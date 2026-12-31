/* R767 fixed-site JMP installer. Same transaction as the R731/R746/R762 CALL installers (verify, hold threads, write, roll back, UNCERTAIN)
 * with three differences: the opcode is E9 by default or E8 for a call (bytes after it in a longer window are NOPs the stub returns into), the window length is part of each site row (5 or more bytes, remaining bytes become NOPs),
 * and the site table is a parameter (a plan) so a caller names exactly the reviewed windows.
 * This is NOT a relocator. The stub for each site replays that site's displaced instruction itself and jumps to a named continuation. */
#ifndef FIXED_JMP_INSTALL_H
#define FIXED_JMP_INSTALL_H
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "owned_snapshot_pause.h"
typedef struct FjiSite {uint32_t rva;uint32_t len;const unsigned char* expected;void* stub;unsigned char op;} FjiSite;   /* stub = absolute address of this site's asm stub or call wrapper; op 0 or E9 = jmp splice, E8 = call-site redirect (len must be 5) */
/* Entry pins may admit a verified loader hook. A layout pin uses its plan's
 * validator at preflight and again while threads are held. */
enum {FJI_PIN_ENTRY=1,FJI_PIN_LAYOUT=2};
typedef struct FjiPin {uint32_t rva,len;const unsigned char* bytes;unsigned char entry;} FjiPin;
/* HfApi.read_code: the bytes as they were before any hook the loader placed; 0 = success. NULL = no loader view, so a hooked entry is simply a mismatch. */
typedef int (*FjiReadCode)(uintptr_t address,void* buffer,size_t size);
typedef int (*FjiLayoutPin)(uintptr_t,size_t,const FjiPin*,unsigned);
typedef struct FjiPlan {const FjiSite* sites;unsigned count;const FjiPin* context;unsigned ncontext;FjiReadCode read_original;FjiLayoutPin layout_pin;} FjiPlan;
enum {FJI_REFUSED=0,FJI_APPLIED,FJI_UNCERTAIN};
enum {FJI_WHY_NONE=0,FJI_WHY_ONCE,FJI_WHY_ARGUMENT,FJI_WHY_CONTEXT,FJI_WHY_SITE,FJI_WHY_RELAY,FJI_WHY_REACH,
      FJI_WHY_HOLD,FJI_WHY_RESIDENT,FJI_WHY_CHANGED,FJI_WHY_WRITE,FJI_WHY_RESUME};
enum {FJI_MAX_SITES=16,FJI_MAX_WINDOW=16,FJI_RELAY_SLOT=16,FJI_RELAY_BLOCK=4096};
typedef struct Fji {volatile LONG claimed;unsigned status,why,site,written;Pause pause;uintptr_t relay;} Fji;
typedef void* (*FjiAlloc)(uintptr_t near_address,size_t bytes);

static int fji_equal(uintptr_t at,const unsigned char* bytes,size_t n)
{__try{return !memcmp((const void*)at,bytes,n);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}

static int fji_write(uintptr_t at,const unsigned char* bytes,uint32_t len)
{
 DWORD old,ignored;int copied=0,restored,flushed;
 if(!VirtualProtect((void*)at,len,PAGE_EXECUTE_READWRITE,&old))return 0;
 __try{memcpy((void*)at,bytes,len);copied=1;}__except(EXCEPTION_EXECUTE_HANDLER){copied=0;}   /* a fault is a failed write, not an unwind */
 restored=VirtualProtect((void*)at,len,old,&ignored);
 flushed=FlushInstructionCache(GetCurrentProcess(),(void*)at,len);
 return copied&&restored&&flushed&&fji_equal(at,bytes,len);
}

/* R778: an entry pin that differs from the image is accepted only as the loader's own hook: the loader reports the pre-hook bytes and they equal the pin, the live
 * bytes are exactly one E9 rel32 over the first five bytes with the rest unchanged, and the jump lands in committed executable memory outside the game image
 * (the loader's relay, which chains every mod's detour and finally the original through its trampoline). Any other change, including an E8, a short jump, an
 * FF25 form, a changed tail, a target inside the image or a target that is not executable, is a refusal. The window and its before/after pins stay exact. */
static int fji_hook_jump(uintptr_t image,size_t size,uintptr_t at,const unsigned char* pin,uint32_t len,FjiReadCode read_original)
{
 unsigned char current[FJI_MAX_WINDOW],original[FJI_MAX_WINDOW];int32_t rel;uintptr_t target;MEMORY_BASIC_INFORMATION info;
 if(!read_original||len<5||len>FJI_MAX_WINDOW)return 0;
 __try{memcpy(current,(const void*)at,len);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
 if(read_original(at,original,len)||memcmp(original,pin,len))return 0;
 if(current[0]!=0xe9||memcmp(current+5,pin+5,len-5))return 0;
 memcpy(&rel,current+1,4);target=(uintptr_t)((int64_t)(at+5)+rel);
 if(target>=image&&target-image<size)return 0;
 if(!VirtualQuery((const void*)target,&info,sizeof info)||info.State!=MEM_COMMIT||!(info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))||(info.Protect&PAGE_GUARD))return 0;
 return 1;
}
static int fji_pin_ok(uintptr_t image,size_t size,const FjiPlan* plan,unsigned i,unsigned under_hold)
{
 const FjiPin* c=&plan->context[i];
 if((size_t)c->rva+c->len>size)return 0;
 if(c->entry&FJI_PIN_LAYOUT)return plan->layout_pin&&plan->layout_pin(image,size,c,under_hold);
 return fji_equal(image+c->rva,c->bytes,c->len)||
        ((c->entry&FJI_PIN_ENTRY)&&fji_hook_jump(image,size,image+c->rva,c->bytes,c->len,plan->read_original));
}

/* A held thread may not be stopped inside a replaced window except at its first byte: an interior RIP would resume in the middle of the jmp. */
static int fji_resident(const Pause* p,uintptr_t image,const FjiPlan* plan)
{
 for(unsigned i=0;i<p->count;++i){CONTEXT context={0};
  if(!p->held[i]||!p->suspended[i])continue;
  context.ContextFlags=CONTEXT_CONTROL;
  if(!GetThreadContext(p->held[i],&context))return 1;
  for(unsigned s=0;s<plan->count;++s)
   if((uintptr_t)context.Rip>image+plan->sites[s].rva&&(uintptr_t)context.Rip<image+plan->sites[s].rva+plan->sites[s].len)return 1;
 }
 return 0;
}

static unsigned fji_install(Fji* x,uintptr_t image,size_t size,const FjiPlan* plan,FjiAlloc alloc)
{
 unsigned char replacement[FJI_MAX_SITES][FJI_MAX_WINDOW],*relay;DWORD old;unsigned i,j;uint32_t highest=0;
 if(!x||InterlockedCompareExchange(&x->claimed,1,0))return FJI_REFUSED;
 x->status=FJI_REFUSED;
 if(!image||!plan||!alloc||!plan->sites||!plan->count||plan->count>FJI_MAX_SITES){x->why=FJI_WHY_ARGUMENT;return x->status;}
 for(i=0;i<plan->count;++i){const FjiSite* a=&plan->sites[i];x->site=i;
  if(!a->stub||!a->expected||a->len<5||a->len>FJI_MAX_WINDOW||(a->op&&a->op!=0xe9&&a->op!=0xe8)){x->why=FJI_WHY_ARGUMENT;return x->status;}
  for(j=0;j<i;++j){const FjiSite* b=&plan->sites[j];     /* windows may not overlap, so no site can be entered through another's bytes */
   if(a->rva<b->rva+b->len&&b->rva<a->rva+a->len){x->why=FJI_WHY_ARGUMENT;return x->status;}}}
 for(i=0;i<plan->ncontext;++i){x->site=i;
  if(!plan->context||!fji_pin_ok(image,size,plan,i,0)){x->why=FJI_WHY_CONTEXT;return x->status;}}
 for(i=0;i<plan->count;++i){x->site=i;
  if((size_t)plan->sites[i].rva+plan->sites[i].len>size||
     !fji_equal(image+plan->sites[i].rva,plan->sites[i].expected,plan->sites[i].len)){x->why=FJI_WHY_SITE;return x->status;}}
 for(i=0;i<plan->count;++i)if(plan->sites[i].rva>highest)highest=plan->sites[i].rva;
 relay=(unsigned char*)alloc(image+highest,FJI_RELAY_BLOCK);               /* one bounded block, FJI_RELAY_SLOT bytes per site */
 if(!relay){x->why=FJI_WHY_RELAY;return x->status;}
 x->relay=(uintptr_t)relay;
 for(i=0;i<plan->count;++i){
  unsigned char* slot=relay+i*FJI_RELAY_SLOT;                              /* jmp qword ptr [rip+0] ; absolute stub address */
  int64_t delta=(int64_t)(uintptr_t)slot-(int64_t)(image+plan->sites[i].rva+5);int32_t rel;
  x->site=i;if(delta<INT32_MIN||delta>INT32_MAX){x->why=FJI_WHY_REACH;return x->status;}
  memset(slot,0xcc,FJI_RELAY_SLOT);slot[0]=0xff;slot[1]=0x25;memset(slot+2,0,4);memcpy(slot+6,&plan->sites[i].stub,8);
  rel=(int32_t)delta;memset(replacement[i],0x90,FJI_MAX_WINDOW);
  replacement[i][0]=plan->sites[i].op?plan->sites[i].op:0xe9;memcpy(replacement[i]+1,&rel,4);
 }
 if(!VirtualProtect(relay,FJI_RELAY_BLOCK,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),relay,FJI_RELAY_BLOCK)){x->why=FJI_WHY_RELAY;return x->status;}
 if(!pause_reserve_for_process(&x->pause,8)||!acquire_holds(&x->pause,0,0)){x->why=FJI_WHY_HOLD;return x->status;}
 __try{
  if(fji_resident(&x->pause,image,plan)){x->why=FJI_WHY_RESIDENT;__leave;}
  for(i=0;i<plan->count;++i)if(!fji_equal(image+plan->sites[i].rva,plan->sites[i].expected,plan->sites[i].len))break;
  if(i!=plan->count){x->why=FJI_WHY_CHANGED;x->site=i;__leave;}
  for(i=0;i<plan->ncontext;++i)if(plan->context[i].entry&&!fji_pin_ok(image,size,plan,i,1))break;   /* entry and layout pins can change after preflight */
  if(i!=plan->ncontext){x->why=FJI_WHY_CHANGED;x->site=i;__leave;}
  for(i=0;i<plan->count;++i){
   if(!fji_write(image+plan->sites[i].rva,replacement[i],plan->sites[i].len))break;
   ++x->written;
  }
  if(i==plan->count)x->status=FJI_APPLIED;
  else{
   unsigned restored=1;x->why=FJI_WHY_WRITE;x->site=i;
   for(j=0;j<=i;++j)restored&=(unsigned)fji_write(image+plan->sites[j].rva,plan->sites[j].expected,plan->sites[j].len);
   for(j=0;j<plan->count;++j)restored&=(unsigned)fji_equal(image+plan->sites[j].rva,plan->sites[j].expected,plan->sites[j].len);   /* REFUSED claims stock code */
   x->status=restored?FJI_REFUSED:FJI_UNCERTAIN;
  }
 } __finally {release_holds(&x->pause);}
 if(x->pause.count||x->pause.release_failure){x->why=FJI_WHY_RESUME;x->status=FJI_UNCERTAIN;}
 return x->status;
}
#endif
