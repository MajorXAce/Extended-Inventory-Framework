/* RESEARCH owned-process snapshot component; no thread-creation barrier. Storage is caller-reserved before any hold (pause_reserve*); capacity is checked, never grown while holds exist. */
#ifndef HF_OWNED_SNAPSHOT_PAUSE_H
#define HF_OWNED_SNAPSHOT_PAUSE_H
#include <windows.h>
#include <tlhelp32.h>
#include <processsnapshot.h>
#include <stdint.h>
#include <string.h>
/* Storage is PREALLOCATED before any hold: pause_reserve/pause_reserve_for_process run before acquire_holds, which never allocates.
 * `limit` may be lowered for tests; it can never exceed `capacity`. */
typedef struct Pause {
 HANDLE* held;DWORD* ids;DWORD* prior;unsigned char* suspended;void* block;unsigned capacity;
 unsigned count,limit,lost_holds,release_failures,exit_probes,exit_before_suspend,exit_after_suspend;
 unsigned suspend_calls,resume_calls,context_calls,deny_suspend_at,deny_resume_at,throw_context_at;
 DWORD failure,release_failure; unsigned failure_stage; DWORD failure_thread; unsigned enumerated,opened,enumeration_call,vanished,absence_checks;
} Pause;
/* Allocate storage for `capacity` threads (1..4096). Returns 0 on failure or when storage already exists. Call BEFORE any hold. */
static int pause_reserve(Pause* p,unsigned capacity)
{
 size_t bytes;unsigned char* m;
 if(p->block||p->count||!capacity||capacity>4096)return 0;
 bytes=(size_t)capacity*(sizeof(HANDLE)+2*sizeof(DWORD)+1);
 m=(unsigned char*)VirtualAlloc(NULL,bytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
 if(!m)return 0;
 p->block=m;p->held=(HANDLE*)m;p->ids=(DWORD*)(m+(size_t)capacity*sizeof(HANDLE));
 p->prior=p->ids+capacity;p->suspended=(unsigned char*)(p->prior+capacity);
 p->capacity=p->limit=capacity;return 1;
}
/* List THIS process's live threads with the documented process snapshot. The Toolhelp list covers every thread in Windows:
 * with 11,600 of them it took 110 ms per call against 0.6 ms here, and startup makes about 20 calls on the loader's thread.
 * `ids` may be NULL to count. Returns 0 when the list is unavailable; the caller then uses Toolhelp. *count can exceed
 * `limit`, which means it did not fit. Allocates, so never call it while a hold is taken. Not a barrier: threads can
 * appear later. The functions are looked up because a missing import would stop the whole mod from loading. */
static int pause_list_own(DWORD skip,DWORD* ids,unsigned limit,unsigned* count)
{
 typedef DWORD (WINAPI *Capture)(HANDLE,PSS_CAPTURE_FLAGS,DWORD,HPSS*);typedef DWORD (WINAPI *Free)(HANDLE,HPSS);
 typedef DWORD (WINAPI *MarkerCreate)(PSS_ALLOCATOR const*,HPSSWALK*);typedef DWORD (WINAPI *MarkerFree)(HPSSWALK);
 typedef DWORD (WINAPI *Walk)(HPSS,PSS_WALK_INFORMATION_CLASS,HPSSWALK,void*,DWORD);
 const HMODULE kernel=GetModuleHandleW(L"kernel32.dll");HPSS snapshot=NULL;HPSSWALK marker=NULL;PSS_THREAD_ENTRY item;
 const DWORD process=GetCurrentProcessId();DWORD status;unsigned n=0;
 const Capture capture=kernel?(Capture)(void*)GetProcAddress(kernel,"PssCaptureSnapshot"):NULL;
 const Free release=kernel?(Free)(void*)GetProcAddress(kernel,"PssFreeSnapshot"):NULL;
 const MarkerCreate marker_create=kernel?(MarkerCreate)(void*)GetProcAddress(kernel,"PssWalkMarkerCreate"):NULL;
 const MarkerFree marker_free=kernel?(MarkerFree)(void*)GetProcAddress(kernel,"PssWalkMarkerFree"):NULL;
 const Walk walk=kernel?(Walk)(void*)GetProcAddress(kernel,"PssWalkSnapshot"):NULL;
 *count=0;
 if(!capture||!release||!marker_create||!marker_free||!walk||capture(GetCurrentProcess(),PSS_CAPTURE_THREADS,0,&snapshot))return 0;
 status=marker_create(NULL,&marker);
 while(!status&&!(status=walk(snapshot,PSS_WALK_THREADS,marker,&item,sizeof item))){
  if(item.ProcessId!=process||item.ThreadId==skip||(item.Flags&PSS_THREAD_FLAGS_TERMINATED))continue;
  if(ids&&n<limit)ids[n]=item.ThreadId;
  ++n;
 }
 if(marker)marker_free(marker);
 release(GetCurrentProcess(),snapshot);
 if(status!=ERROR_NO_MORE_ITEMS)return 0;
 *count=n;return 1;
}
/* Count the threads of THIS process now. Not a barrier: threads can appear later. */
static unsigned pause_count_threads(void)
{
 {unsigned own=0;if(pause_list_own(0,NULL,0,&own)&&own)return own;}
 HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);THREADENTRY32 item={0};DWORD process=GetCurrentProcessId();unsigned n=0;BOOL more;
 if(snapshot==INVALID_HANDLE_VALUE)return 0;
 item.dwSize=sizeof(item);more=Thread32First(snapshot,&item);
 while(more){if(item.th32OwnerProcessID==process)++n;item.dwSize=sizeof(item);more=Thread32Next(snapshot,&item);}
 CloseHandle(snapshot);return n;
}
/* Capacity = current thread count + margin (margin absorbs ordinary thread growth between this call and acquisition; acquire_holds still
 * REFUSES with ERROR_INSUFFICIENT_BUFFER if more threads exist then). */
/* The game and its loader start worker threads while mods install. A margin of 8 was too small: three live startups on
 * December 25 refused with ERROR_INSUFFICIENT_BUFFER and left the extra slots off. The floor costs about 6 KB per pause. */
#define PAUSE_THREAD_MARGIN_MIN 256u
static int pause_reserve_for_process(Pause* p,unsigned margin)
{unsigned n=pause_count_threads();if(margin<PAUSE_THREAD_MARGIN_MIN)margin=PAUSE_THREAD_MARGIN_MIN;return n&&margin<=4096&&n<=4096-margin&&pause_reserve(p,n+margin);}
/* Free storage only when no hold or handle is retained. Returns 0 (storage kept) otherwise. */
static int pause_free(Pause* p)
{
 if(p->count||!p->block)return 0;
 if(!VirtualFree(p->block,0,MEM_RELEASE))return 0;
 p->block=NULL;p->held=NULL;p->ids=p->prior=NULL;p->suspended=NULL;p->capacity=p->limit=0;return 1;
}
static void release_error(Pause* p,DWORD error)
{if(!p->release_failure)p->release_failure=error;++p->release_failures;}
static void release_holds(Pause* p)
{
 unsigned remaining=0;
 /* Do not close/free anything until all successfully acquired holds are released. */
 for(unsigned i=0;i<p->count;++i)if(p->suspended[i]){
  DWORD previous;
  ++p->resume_calls;
  if(p->resume_calls==p->deny_resume_at){release_error(p,ERROR_ACCESS_DENIED);continue;}
  previous=ResumeThread(p->held[i]);
  if(previous==(DWORD)-1){release_error(p,GetLastError());continue;}
  if(previous==0){++p->lost_holds;release_error(p,ERROR_INVALID_STATE);}
  else if(previous!=p->prior[i]+1)release_error(p,ERROR_INVALID_STATE);
  p->suspended[i]=0;
 }
 for(unsigned i=0;i<p->count;++i)remaining+=p->suspended[i]!=0;
 if(remaining)return; /* Retain every handle; explicit recovery owns the failed holds. */
 for(unsigned i=0;i<p->count;++i)if(p->held[i]){
  if(CloseHandle(p->held[i]))p->held[i]=NULL;
  else{release_error(p,GetLastError());++remaining;}
 }
 if(!remaining)p->count=0;
}
/* A second system-wide snapshot is evidence about this ID, not a thread-
 * creation barrier. Never call after suspending peers: enumeration can allocate.
 * Only a completed enumeration with no match permits the failed open to skip. */
static int pause_thread_absent(DWORD id)
{
 HANDLE snapshot;THREADENTRY32 item={0};BOOL more;DWORD error;int found=0;
 snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
 if(snapshot==INVALID_HANDLE_VALUE)return 0;
 item.dwSize=sizeof(item);more=Thread32First(snapshot,&item);
 while(more){
  if(item.th32ThreadID==id){found=1;break;}
  item.dwSize=sizeof(item);more=Thread32Next(snapshot,&item);
 }
 error=GetLastError();
 if(!CloseHandle(snapshot))return 0;
 return !found && error==ERROR_NO_MORE_FILES;
}
static int acquire_holds(Pause* p,uintptr_t site,unsigned length)
{
 HANDLE snapshot;THREADENTRY32 item={0};DWORD self=GetCurrentThreadId(),process=GetCurrentProcessId();BOOL more;int success=0;
 if(p->count||!p->block||!p->limit||p->limit>p->capacity)return 0;
 memset(p->held,0,(size_t)p->capacity*sizeof(HANDLE));memset(p->suspended,0,p->capacity);
 p->failure_stage=0;p->failure_thread=0;p->enumerated=p->opened=p->enumeration_call=p->vanished=p->absence_checks=0;p->failure=p->release_failure=0;p->release_failures=p->lost_holds=0;
 p->suspend_calls=p->resume_calls=p->context_calls=0;
 p->exit_probes=p->exit_before_suspend=p->exit_after_suspend=0;
 {unsigned own=0;
  if(pause_list_own(self,p->ids,p->limit,&own)&&own){
   if(own>p->limit){p->failure_stage=2;p->failure=ERROR_INSUFFICIENT_BUFFER;own=p->limit;}
   p->count=own;goto listed;
  }
 }
 snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
 if(snapshot==INVALID_HANDLE_VALUE){p->failure_stage=1;p->failure=GetLastError();return 0;}
 /* Enumerate and close the system-wide snapshot BEFORE taking any holds. */
 item.dwSize=sizeof(item);p->enumeration_call=1;more=Thread32First(snapshot,&item);
 if(more)do{
  if(item.th32OwnerProcessID==process&&item.th32ThreadID!=self){
   if(p->count==p->limit){p->failure_stage=2;p->failure=ERROR_INSUFFICIENT_BUFFER;break;}
   p->ids[p->count++]=item.th32ThreadID;
  }
  item.dwSize=sizeof(item);p->enumeration_call=2;more=Thread32Next(snapshot,&item);
 }while(more);
 if(!p->failure&&GetLastError()!=ERROR_NO_MORE_FILES){p->failure_stage=3;p->failure=GetLastError();}
 CloseHandle(snapshot);
listed:
 p->enumerated=p->count;
 __try {
  if(p->failure)goto done;
  /* Open/identify all handles before suspending any thread. */
  for(unsigned i=0;i<p->count;++i){
   p->held[i]=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION|SYNCHRONIZE,FALSE,p->ids[i]);
   if(!p->held[i]){
    DWORD error=GetLastError();
    /* All opens precede suspension. Refuse ambiguous/live IDs and other errors. */
    if(error==ERROR_INVALID_PARAMETER){
     ++p->absence_checks;
     if(pause_thread_absent(p->ids[i])){++p->vanished;continue;}
    }
    p->failure_stage=4;p->failure_thread=p->ids[i];p->failure=error;goto done;
   }
   ++p->opened;
   if(GetProcessIdOfThread(p->held[i])!=process){p->failure_stage=5;p->failure_thread=p->ids[i];p->failure=ERROR_INVALID_OWNER;goto done;}
  }
  for(unsigned i=0;i<p->count;++i){CONTEXT context={0};DWORD previous;
   if(!p->held[i])continue; /* Confirmed absent during the pre-suspend open pass. */
   {DWORD state;++p->exit_probes;state=WaitForSingleObject(p->held[i],0);
    if(state==WAIT_OBJECT_0){++p->exit_before_suspend;continue;}
    if(state!=WAIT_TIMEOUT){p->failure_stage=9;p->failure_thread=p->ids[i];p->failure=state==WAIT_FAILED?GetLastError():ERROR_INVALID_DATA;goto done;}
   }
   if(++p->suspend_calls==p->deny_suspend_at){p->failure_stage=6;p->failure_thread=p->ids[i];p->failure=ERROR_ACCESS_DENIED;goto done;}
   previous=SuspendThread(p->held[i]);
   if(previous==(DWORD)-1){
    DWORD error=GetLastError();
    /* A retained SYNCHRONIZE handle identifies the same thread object. A zero
     * timeout never enumerates/allocates or blocks while peers are held. */
    if(error==ERROR_ACCESS_DENIED){++p->exit_probes;
     if(WaitForSingleObject(p->held[i],0)==WAIT_OBJECT_0){++p->exit_after_suspend;continue;}
    }
    p->failure_stage=6;p->failure_thread=p->ids[i];p->failure=error;goto done;
   }
   p->prior[i]=previous;p->suspended[i]=1;
   if(++p->context_calls==p->throw_context_at)RaiseException(0xe0010051,0,0,NULL);
   context.ContextFlags=CONTEXT_CONTROL;
   if(!GetThreadContext(p->held[i],&context)){p->failure_stage=7;p->failure_thread=p->ids[i];p->failure=GetLastError();goto done;}
   if(length&&context.Rip>=site&&context.Rip-site<length){p->failure_stage=8;p->failure_thread=p->ids[i];p->failure=ERROR_BUSY;goto done;}
  }
  success=1;
done: ;
 } __finally {if(!success)release_holds(p);}
 return success;
}

#endif
