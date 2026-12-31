/* RESEARCH owned-process snapshot component; no thread-creation barrier. Storage is caller-reserved before any hold (pause_reserve*); capacity is checked, never grown while holds exist. */
#ifndef HF_OWNED_SNAPSHOT_PAUSE_H
#define HF_OWNED_SNAPSHOT_PAUSE_H
#include <windows.h>
#include <tlhelp32.h>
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
/* Count the threads of THIS process now (system-wide snapshot, closed before returning). Not a barrier: threads can appear later. */
static unsigned pause_count_threads(void)
{
 HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);THREADENTRY32 item={0};DWORD process=GetCurrentProcessId();unsigned n=0;BOOL more;
 if(snapshot==INVALID_HANDLE_VALUE)return 0;
 item.dwSize=sizeof(item);more=Thread32First(snapshot,&item);
 while(more){if(item.th32OwnerProcessID==process)++n;item.dwSize=sizeof(item);more=Thread32Next(snapshot,&item);}
 CloseHandle(snapshot);return n;
}
/* Capacity = current thread count + margin (margin absorbs ordinary thread growth between this call and acquisition; acquire_holds still
 * REFUSES with ERROR_INSUFFICIENT_BUFFER if more threads exist then). */
static int pause_reserve_for_process(Pause* p,unsigned margin)
{unsigned n=pause_count_threads();return n&&margin<=4096&&n<=4096-margin&&pause_reserve(p,n+margin);}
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
 p->enumerated=p->count;CloseHandle(snapshot);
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
