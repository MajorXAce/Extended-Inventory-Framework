/* Writes the five expenditure branches, all or none. Called once, at the same
 * game-loaded point as the existing 10A2697 retarget, after that one reported
 * DORMANT. No logging, SDK call or allocation while threads are held. */
#ifndef EXPENDITURE_SITE_INSTALL_H
#define EXPENDITURE_SITE_INSTALL_H
#include <stdint.h>
#include <string.h>
#include "owned_snapshot_pause.h"
#include "expenditure_site_pins.h"
typedef struct XsiSite {uint32_t rva;uint32_t len;unsigned char op;uint32_t native_rva;const unsigned char* expected;} XsiSite;
typedef struct XsiPin {uint32_t rva,len;const unsigned char* bytes;} XsiPin;
static const XsiSite xsi_sites[XSI_SITE_COUNT]=XSI_SITES;
static const XsiPin xsi_context[]=XSI_CONTEXT;
enum {XSI_REFUSED=0,XSI_APPLIED,XSI_UNCERTAIN};
enum {XSI_WHY_NONE=0,XSI_WHY_ONCE,XSI_WHY_ARGUMENT,XSI_WHY_CONTEXT,XSI_WHY_SITE,XSI_WHY_RELAY,XSI_WHY_REACH,
      XSI_WHY_HOLD,XSI_WHY_RESIDENT,XSI_WHY_CHANGED,XSI_WHY_WRITE,XSI_WHY_RESUME};
typedef struct Xsi {volatile LONG claimed;unsigned status,why,site,written;Pause pause;uintptr_t relay;} Xsi;
typedef void* (*XsiAlloc)(uintptr_t near_address,size_t bytes);

static int xsi_equal(uintptr_t at,const unsigned char* bytes,size_t n)
{__try{return !memcmp((const void*)at,bytes,n);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}

/* Context that EIF only checks is read as the game had it, so another mod's normal HellForge hook there does not stop
 * EIF. The bytes EIF patches are still compared in memory. Set by the host before install. */
static int (*xsi_original)(uintptr_t,void*,size_t);
static int xsi_context_equal(uintptr_t at,const unsigned char* bytes,size_t n)
{
 unsigned char seen[128];
 if(!xsi_original||n>sizeof seen)return xsi_equal(at,bytes,n);
 return !xsi_original(at,seen,n)&&!memcmp(seen,bytes,n);
}

static int xsi_write(uintptr_t at,const unsigned char* bytes,uint32_t len)
{
 DWORD old,ignored;int copied=0,restored,flushed;
 if(!VirtualProtect((void*)at,len,PAGE_EXECUTE_READWRITE,&old))return 0;
 /* A fault here may leave some bytes written. It must become a failed write, not
  * an unwind past the caller's rollback. */
 __try{memcpy((void*)at,bytes,len);copied=1;}__except(EXCEPTION_EXECUTE_HANDLER){copied=0;}
 restored=VirtualProtect((void*)at,len,old,&ignored);
 flushed=FlushInstructionCache(GetCurrentProcess(),(void*)at,len);
 return copied&&restored&&flushed&&xsi_equal(at,bytes,len);
}

/* A held thread may not be stopped inside any range that is about to change. */
static int xsi_resident(const Pause* p,uintptr_t image)
{
 for(unsigned i=0;i<p->count;++i){CONTEXT context={0};
  if(!p->held[i]||!p->suspended[i])continue;
  context.ContextFlags=CONTEXT_CONTROL;
  if(!GetThreadContext(p->held[i],&context))return 1;
  for(unsigned s=0;s<XSI_SITE_COUNT;++s)
   if((uintptr_t)context.Rip>image+xsi_sites[s].rva&&(uintptr_t)context.Rip<image+xsi_sites[s].rva+xsi_sites[s].len)return 1;
 }
 return 0;
}

/* targets[] follows XSI_SITES order: start, commit, loop, admit, final. */
static unsigned xsi_install(Xsi* x,uintptr_t image,size_t size,void* const targets[XSI_SITE_COUNT],XsiAlloc alloc)
{
 unsigned char replacement[XSI_SITE_COUNT][16],*relay;DWORD old;unsigned i;uint32_t highest=0;
 if(!x||InterlockedCompareExchange(&x->claimed,1,0))return XSI_REFUSED;
 x->status=XSI_REFUSED;
 if(!image||!targets||!alloc){x->why=XSI_WHY_ARGUMENT;return x->status;}
 for(i=0;i<sizeof xsi_context/sizeof *xsi_context;++i){x->site=i;
  if((size_t)xsi_context[i].rva+xsi_context[i].len>size||
     !xsi_context_equal(image+xsi_context[i].rva,xsi_context[i].bytes,xsi_context[i].len)){x->why=XSI_WHY_CONTEXT;return x->status;}}
 for(i=0;i<XSI_SITE_COUNT;++i){x->site=i;
  if(!targets[i]){x->why=XSI_WHY_ARGUMENT;return x->status;}
  if((size_t)xsi_sites[i].rva+xsi_sites[i].len>size||
     !xsi_equal(image+xsi_sites[i].rva,xsi_sites[i].expected,xsi_sites[i].len)){x->why=XSI_WHY_SITE;return x->status;}}
 /* Anchor at the highest site: the production allocator returns the LOWEST free block
  * within reach of its anchor, which must still be within reach of every site. */
 for(i=0;i<XSI_SITE_COUNT;++i)if(xsi_sites[i].rva>highest)highest=xsi_sites[i].rva;
 relay=(unsigned char*)alloc(image+highest,4096);
 if(!relay){x->why=XSI_WHY_RELAY;return x->status;}
 x->relay=(uintptr_t)relay;
 for(i=0;i<XSI_SITE_COUNT;++i){
  unsigned char* slot=relay+i*16;                     /* jmp qword ptr [rip+0] ; target */
  int64_t delta=(int64_t)(uintptr_t)slot-(int64_t)(image+xsi_sites[i].rva+5);int32_t rel;
  x->site=i;if(delta<INT32_MIN||delta>INT32_MAX){x->why=XSI_WHY_REACH;return x->status;}
  memset(slot,0xcc,16);slot[0]=0xff;slot[1]=0x25;memset(slot+2,0,4);memcpy(slot+6,&targets[i],8);
  rel=(int32_t)delta;memset(replacement[i],0x90,sizeof replacement[i]);
  replacement[i][0]=xsi_sites[i].op;memcpy(replacement[i]+1,&rel,4);
 }
 if(!VirtualProtect(relay,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),relay,4096)){x->why=XSI_WHY_RELAY;return x->status;}
 if(!pause_reserve_for_process(&x->pause,8)||!acquire_holds(&x->pause,0,0)){x->why=XSI_WHY_HOLD;return x->status;}
 __try{
  if(xsi_resident(&x->pause,image)){x->why=XSI_WHY_RESIDENT;__leave;}
  for(i=0;i<XSI_SITE_COUNT;++i)if(!xsi_equal(image+xsi_sites[i].rva,xsi_sites[i].expected,xsi_sites[i].len))break;
  if(i!=XSI_SITE_COUNT){x->why=XSI_WHY_CHANGED;x->site=i;__leave;}
  for(i=0;i<XSI_SITE_COUNT;++i){
   if(!xsi_write(image+xsi_sites[i].rva,replacement[i],xsi_sites[i].len))break;
   ++x->written;
  }
  if(i==XSI_SITE_COUNT)x->status=XSI_APPLIED;
  else{ /* put back everything including the failed one */
   unsigned j,restored=1;x->why=XSI_WHY_WRITE;x->site=i;
   for(j=0;j<=i;++j)restored&=(unsigned)xsi_write(image+xsi_sites[j].rva,xsi_sites[j].expected,xsi_sites[j].len);
   /* REFUSED claims stock code, so read every site again after the whole rollback. */
   for(j=0;j<XSI_SITE_COUNT;++j)restored&=(unsigned)xsi_equal(image+xsi_sites[j].rva,xsi_sites[j].expected,xsi_sites[j].len);
   x->status=restored?XSI_REFUSED:XSI_UNCERTAIN;
  }
 } __finally {release_holds(&x->pause);}
 if(x->pause.count||x->pause.release_failure){x->why=XSI_WHY_RESUME;x->status=XSI_UNCERTAIN;}
 return x->status;
}
#endif
