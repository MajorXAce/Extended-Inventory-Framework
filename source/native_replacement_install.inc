/* Replacement 019: installs the three native group replacement seams, all or none. Built with EIF_NATIVE_REPLACEMENT.
 *   9AE0F9  stub: which key native looks up and releases
 *   9AE215  call: C wrapper around 9AA290, between release and attach
 *   9AA491  stub: whether the stock support-cell store runs
 * Until all three are applied r019_installed stays 0, the group feature flag stays clear, and every entry point
 * behaves as stock: that also covers an UNCERTAIN patch transaction that left some branches written. */
#ifndef EIF_R019_INSTALL_INC
#define EIF_R019_INSTALL_INC
#include "nested_frame_proof.h"

/* Reuse the all-or-none call-site installer with these three sites instead of the expenditure sites. */
#define XSI_PINS_H
static const unsigned char r019_entry[32]={0x40,0x53,0x55,0x41,0x55,0x48,0x83,0xec,0x40,0x48,0x89,0x7c,0x24,0x68,0x41,0x8b,0xe8,0x4c,0x89,0x64,0x24,0x70,0x8b,0xda,0x4c,0x89,0x7c,0x24,0x30,0x45,0x8b,0xe1};
static const unsigned char r019_dispatch[30]={0x45,0x85,0xe4,0x0f,0x84,0x49,0x01,0x00,0x00,0x4c,0x8d,0x0c,0x52,0x49,0xc1,0xe1,0x04,0x41,0x8d,0x44,0x24,0xff,0x4d,0x03,0xc8,0x83,0xf8,0x05,0x0f,0x87};
static const unsigned char r019_after_victim[16]={0x41,0x8b,0x79,0x0c,0xeb,0x04,0x41,0x8b,0x79,0x10,0x4c,0x8d,0x34,0x52,0x49,0xc1};
static const unsigned char r019_before_release[41]={0x44,0x0f,0xb6,0x8c,0x24,0x80,0x00,0x00,0x00,0x44,0x8b,0xc7,0x48,0xc7,0x44,0x24,0x60,0x00,0x00,0x00,0x00,0x8b,0xd3,0x48,0x8b,0x44,0x24,0x60,0x49,0x8b,0xcd,0xc6,0x44,0x24,0x28,0x01,0x48,0x89,0x44,0x24,0x20};
static const unsigned char r019_between[24]={0xeb,0x0b,0x4c,0x8d,0x34,0x52,0x49,0xc1,0xe6,0x04,0x4d,0x03,0xf0,0x45,0x8b,0xcc,0x44,0x8b,0xc5,0x8b,0xd3,0x49,0x8b,0xcd};
static const unsigned char r019_after_assign[24]={0x4c,0x8b,0x7c,0x24,0x30,0x41,0x83,0xfc,0x06,0x4c,0x8b,0x64,0x24,0x70,0x48,0x8b,0x7c,0x24,0x68,0x75,0x2b,0x8b,0xcd,0xe8};
static const unsigned char r019_assign_entry[32]={0x48,0x8b,0xc4,0x44,0x89,0x48,0x20,0x89,0x50,0x10,0x55,0x56,0x48,0x81,0xec,0x88,0x00,0x00,0x00,0x48,0x89,0x58,0xe8,0x41,0x8b,0xf0,0x4c,0x89,0x60,0xd8,0x8b,0xea};
static const unsigned char r019_before_store[56]={0xe8,0x92,0x01,0x16,0x00,0x44,0x8b,0xb4,0x24,0xb8,0x00,0x00,0x00,0x8b,0xd3,0x41,0x8b,0xc6,0x48,0x8d,0x0c,0x52,0x48,0xc1,0xe1,0x04,0x49,0x03,0x4c,0x24,0x50,0x83,0xe8,0x01,0x74,0x1e,0x83,0xe8,0x01,0x74,0x14,0x83,0xe8,0x01,0x74,0x0a,0x83,0xf8,0x03,0x75,0x11,0x89,0x71,0x0c,0xeb,0x0c};
static const unsigned char r019_after_store[23]={0x89,0x71,0x04,0xeb,0x02,0x89,0x31,0x83,0xfb,0xff,0x0f,0x84,0x7e,0x02,0x00,0x00,0x49,0x8b,0x44,0x24,0x40,0x48,0x8b};
static const unsigned char r019_site_victim[6]={0x41,0x8b,0x79,0x08,0xeb,0x0a};
static const unsigned char r019_site_assign[5]={0xe8,0x76,0xc0,0xff,0xff};
static const unsigned char r019_site_store[5]={0x89,0x71,0x08,0xeb,0x07};
/* 97CB62..97CBE8: the handler's switch step. Not patched; the deferred switch checks it with read_code when it arms. */
static const unsigned char r019_after_pickup[]={0x80,0x7c,0x24,0x54,0x00,0x0f,0x84,0xcd,0x0a,0x00,0x00,0x4c,0x8b,0x65,0x88,0x4d,0x85,0xe4,0x0f,0x84,0xc0,0x0a,0x00,0x00,0x48,0x8b,0x0d,0xb7,0x9b,0x9a,0x02,0x8b,0xd3,0xe8,0x18,0xb9,0x02,0x00,0x83,0xf8,0x05,0x0f,0x84,0xa9,0x0a,0x00,0x00,0x3b,0x1d,0x89,0x70,0xb0,0x02,0x48,0x8b,0x05,0x82,0xa1,0x9a,0x02,0x48,0x89,0x45,0xc0,0x74,0x1f,0x48,0x8d,0x88,0xf8,0x00,0x00,0x00,0x41,0xb0,0x01,0x8b,0xd3,0xe8,0xbb,0x2a,0xdb,0x00,0x48,0x85,0xc0,0x74,0x09,0x39,0x18,0x75,0x05,0x8b,0x40,0x04,0xeb,0x02,0x8b,0xc7,0x8b,0x54,0x24,0x50,0x45,0x33,0xc0,0x8b,0xc8,0x48,0x69,0xc1,0x38,0x12,0x00,0x00,0x48,0x8b,0x4d,0xc0,0x48,0x81,0xc1,0xd0,0xdc,0x53,0x00,0x48,0x03,0xc8,0xe8,0xa8,0x72,0x11,0x00};
#define XSI_SITE_COUNT 3
#define XSI_SITES {{0x9ae0f9,6,0xe9,0x0,r019_site_victim},{0x9ae215,5,0xe8,0x9aa290,r019_site_assign},{0x9aa491,5,0xe9,0x0,r019_site_store}}
#define XSI_CONTEXT {{0x9ae030,32,r019_entry},{0x9ae0ad,30,r019_dispatch},{0x9ae0ff,16,r019_after_victim},{0x9ae1cf,41,r019_before_release},{0x9ae1fd,24,r019_between},{0x9ae21a,24,r019_after_assign},{0x9aa290,32,r019_assign_entry},{0x9aa459,56,r019_before_store},{0x9aa496,23,r019_after_store}}
#include "expenditure_site_install.h"

extern void dp_pickup_after_native(void);
/* native_group_replacement.inc, compiled later in this unit */
static inline PickupFrameChoice* ngr_frame(PickupFrameContexts*);
static uint32_t ngr_victim(PickupFrameContexts*,uint64_t,uint64_t,uint32_t,uint32_t,uint32_t,uint32_t);
static void ngr_released(PickupFrameContexts*,uint32_t,uint32_t,uint32_t,unsigned);
static int ngr_keep_support(PickupFrameContexts*,uint64_t,uint32_t);
extern void r019_victim_stub(void),r019_victim_stub_end(void),r019_store_stub(void),r019_store_stub_end(void);
extern void r019_victim_tail(void),r019_store_tail(void);
extern uint64_t r019_victim_target,r019_victim_resume,r019_store_target,r019_store_resume;
typedef uint64_t (*R019Assign)(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t);
enum {R019_BLOCK=0x1000,R019_VICTIM_AT=0,R019_STORE_AT=0x200,R019_VICTIM_INFO=0x400,R019_STORE_INFO=0x500,R019_INFO_BYTES=0x80,R019_CHAIN_LIMIT=8,R019_PROLOG=4};
static void* r019_alloc(uintptr_t near_address,size_t bytes){return gp_alloc_near(near_address,bytes);}
static Xsi r019_sites;
static R019Assign r019_assign_native;
static uintptr_t r019_assign_return;
static NfpPre r019_pre;
static RUNTIME_FUNCTION r019_unwind[6]; /* per stub: first instruction, body, final jump */static size_t r019_size;
static unsigned char* r019_block;
static unsigned r019_installed;

/* ---- the three entry points. Each is stock unless the frame's group replacement qualified. ---- */
static uint32_t r019_victim(uint64_t manager,uint64_t row,uint32_t owner,uint32_t role,uint32_t incoming,uint32_t stock)
{
 uint32_t operand=stock;
 __try{if(hpc_frame_contexts)operand=ngr_victim(hpc_frame_contexts,manager,row,owner,role,incoming,stock);}
 __except(EXCEPTION_EXECUTE_HANDLER){operand=stock;}
 return operand;
}
/* The proof that this 9AA290 call is the assignment of the bridge frame the pickup choice recorded. */
static unsigned r019_proved(uint32_t owner,uint32_t incoming,uint32_t role)
{
 PickupFrameChoice* c=hpc_frame_contexts?ngr_frame(hpc_frame_contexts):NULL;NuaResult detail=NUA_INVALID;NfpResult proof;
 NfpRegs regs={owner,incoming,role};
 if(!c||!c->native_victim)return 0; /* nothing was substituted, so there is nothing to prove */
 proof=nfp_check(&r019_pre,&regs,(uint64_t)(uintptr_t)dp_pickup_after_native,r019_assign_return,&detail);
 if(proof==NFP_OK&&(uint64_t)(uintptr_t)c->bridge==r019_pre.frame_address)return 1;
 cand_log("NATIVE-REPLACE unproved result=%u detail=%u",(unsigned)proof,(unsigned)detail);
 return 0;
}
static __declspec(noinline) uint64_t r019_assign(uint64_t manager,uint64_t owner,uint64_t incoming,uint64_t role,uint64_t a5,uint64_t a6)
{
 __try{if(hpc_frame_contexts)ngr_released(hpc_frame_contexts,(uint32_t)owner,(uint32_t)incoming,(uint32_t)role,
        r019_proved((uint32_t)owner,(uint32_t)incoming,(uint32_t)role));}
 __except(EXCEPTION_EXECUTE_HANDLER){cand_log("NATIVE-REPLACE fault=after_release");}
 return r019_assign_native(manager,owner,incoming,role,a5,a6);
}
static void r019_store(uint32_t* cell,uint32_t incoming,uint64_t manager)
{
 int keep=0;
 __try{if(hpc_frame_contexts)keep=ngr_keep_support(hpc_frame_contexts,manager,incoming);}
 __except(EXCEPTION_EXECUTE_HANDLER){keep=0;}
 if(!keep)*cell=incoming; /* the stock store; a fault here is the stock instruction's own fault */
}
/* From dp_pickup_before, for the proof above. */
static void r019_pickup_before(const DpPickupCallFrame* frame){if(r019_installed)nfp_record(&r019_pre,frame);}
/* Called wherever the frame contexts are published. */
static void r019_publish(PickupFrameContexts* contexts){if(contexts)contexts->native_replacement=r019_installed;}

/* One block ABOVE the image: its unwind records are registered relative to the game base, so their offsets must be
 * positive 32-bit numbers. */
static unsigned char* r019_alloc_above(uintptr_t game,size_t size)
{
 for(uintptr_t at=(game+size+0xffff)&~(uintptr_t)0xffff;at<game+0x70000000;at+=0x10000){
  unsigned char* p=VirtualAlloc((void*)at,R019_BLOCK,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
  if(p)return p;
 }
 return NULL;
}
/* One standalone unwind record for a stub range, from the game's records for the interrupted code. The game splits a
 * function's data into a chain (the site's fragment first, the root last); their codes are joined in that order.
 * framed adds the stub's own "sub rsp,70h". The joined record cannot simply chain to the game's: Windows reads
 * saved-register slots from the stack pointer it started with, so each slot offset has to grow by the stub's 70h.
 * Returns NULL, or why the record at *record was refused. */
static const char* r019_unwind_info(const unsigned char* game,size_t size,uint32_t rva,unsigned framed,
                                    unsigned char* out,uint32_t* record)
{
 unsigned used=0,link;
 if(framed){out[4]=0;out[5]=0xd2;used=1;} /* UWOP_ALLOC_SMALL 70h */
 for(link=0;link<R019_CHAIN_LIMIT;++link){
  const unsigned char* info;unsigned count,at=0;size_t body;
  *record=rva;
  if((rva&3u)||rva>size||size-rva<4)return "range";
  info=game+rva;count=info[2];body=4+2*(size_t)((count+1u)&~1u);
  if(info[0]!=0x01&&info[0]!=0x21)return "version_or_handler"; /* version 1, plain or chained */
  if(info[3])return "frame_register";
  if(size-rva<body+(info[0]==0x21?sizeof(RUNTIME_FUNCTION):0))return "range";
  while(at<count){
   const unsigned char* in=info+4+2*at;unsigned char* copy=out+4+2*used;
   const unsigned op=in[1]&0x0f,extra=in[1]>>4;unsigned slots;uint32_t offset=0,add=0,width=0;
   switch(op){
   case 0:case 2:slots=1;break;               /* push; small stack allocation */
   case 1:slots=extra?3:2;break;              /* large stack allocation */
   case 4:slots=2;width=2;add=0x70/8;break;   /* saved register */
   case 8:slots=2;width=2;add=0x70/16;break;  /* saved xmm */
   case 5:case 9:slots=3;width=4;add=0x70;break;
   default:return "unknown_code";
   }
   if(at+slots>count)return "truncated_code";
   if(4+2*(used+slots)>R019_INFO_BYTES)return "too_long";
   memcpy(copy,in,2*slots);copy[0]=0; /* offset 0: the whole record applies anywhere in the range */
   if(width&&framed){memcpy(&offset,in+2,width);offset+=add;if(width==2&&offset>0xffff)return "offset_overflow";
    memcpy(copy+2,&offset,width);}
   at+=slots;used+=slots;
  }
  if(info[0]==0x01){out[0]=0x01;out[1]=0;out[2]=(unsigned char)used;out[3]=0;return NULL;}
  {RUNTIME_FUNCTION next;memcpy(&next,info+body,sizeof next);rva=next.UnwindData;}
 }
 return "chain_depth";
}
static void r019_log_refusal(const unsigned char* game,size_t size,unsigned site,const char* why,uint32_t record)
{
 static const char digits[]="0123456789abcdef";char hex[65];size_t n=0;
 if(record<size){n=size-record<32?size-record:32;
  for(size_t i=0;i<n;++i){hex[2*i]=digits[game[record+i]>>4];hex[2*i+1]=digits[game[record+i]&15];}}
 hex[2*n]=0;
 cand_log("NATIVE-REPLACE unwind-refused site=%x why=%s record=%x bytes=%s",site,why,record,hex);
}
/* Copy one template, fill its slots and describe its three ranges. */
static int r019_stub(uintptr_t game,unsigned at,unsigned info_at,unsigned site,void* begin,void* tail,void* end,
                     uint64_t* target_slot,uint64_t* resume_slot,void* target,uintptr_t resume,RUNTIME_FUNCTION* entry)
{
 static const unsigned char prolog[R019_PROLOG]={0x48,0x83,0xec,0x70};
 const size_t bytes=(size_t)((unsigned char*)end-(unsigned char*)begin);
 const size_t body_end=(size_t)((unsigned char*)tail-(unsigned char*)begin);
 const size_t code_end=(size_t)((unsigned char*)target_slot-(unsigned char*)begin); /* the address slots are data */
 DWORD64 base=0;PRUNTIME_FUNCTION parent=RtlLookupFunctionEntry(game+site,&base,NULL);
 unsigned char* code=r019_block+at;uint64_t value;uint32_t record=0;const char* why;unsigned i;
 if(!parent||base!=game){r019_log_refusal((const unsigned char*)game,r019_size,site,"no_record",~0u);return 0;}
 cand_log("NATIVE-REPLACE game-unwind site=%x begin=%x end=%x record=%x",site,(unsigned)parent->BeginAddress,
  (unsigned)parent->EndAddress,(unsigned)parent->UnwindData);
 why=r019_unwind_info((const unsigned char*)game,r019_size,parent->UnwindData,1,r019_block+info_at,&record);
 if(!why)why=r019_unwind_info((const unsigned char*)game,r019_size,parent->UnwindData,0,r019_block+info_at+R019_INFO_BYTES,&record);
 if(why){r019_log_refusal((const unsigned char*)game,r019_size,site,why,record);return 0;}
 if(bytes>R019_STORE_AT||body_end<=R019_PROLOG||body_end>=code_end||memcmp(begin,prolog,R019_PROLOG)){
  r019_log_refusal((const unsigned char*)game,r019_size,site,"template",~0u);return 0;}
 memcpy(code,begin,bytes);
 value=(uint64_t)(uintptr_t)target;memcpy(code+((unsigned char*)target_slot-(unsigned char*)begin),&value,8);
 value=resume;memcpy(code+((unsigned char*)resume_slot-(unsigned char*)begin),&value,8);
 {const size_t edges[4]={0,R019_PROLOG,body_end,code_end};
  for(i=0;i<3;++i){
   entry[i].BeginAddress=(DWORD)((uintptr_t)(code+edges[i])-game);entry[i].EndAddress=(DWORD)((uintptr_t)(code+edges[i+1])-game);
   entry[i].UnwindData=(DWORD)((uintptr_t)(r019_block+info_at+(i==1?0:R019_INFO_BYTES))-game);
  }}
 return 1;
}
static unsigned r019_install(uintptr_t game,size_t size)
{
 void* targets[XSI_SITE_COUNT];HMODULE pinned=NULL;DWORD old;DWORD64 base=0;unsigned status,i,registered=0;const char* refused=NULL;
 if(r019_block||r019_sites.claimed)return XSI_REFUSED; /* one attempt per process */
 r019_size=size;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)(void*)&r019_install,&pinned))
  refused="module_pin";
 else if(!(r019_block=r019_alloc_above(game,size)))refused="stub_block";
 else{
  /* Both sites are always examined, so one run reports everything the live records have to say. */
  const int victim=r019_stub(game,R019_VICTIM_AT,R019_VICTIM_INFO,0x9ae0f9,(void*)r019_victim_stub,(void*)r019_victim_tail,
   (void*)r019_victim_stub_end,&r019_victim_target,&r019_victim_resume,(void*)r019_victim,game+0x9ae109,&r019_unwind[0]);
  const int store=r019_stub(game,R019_STORE_AT,R019_STORE_INFO,0x9aa491,(void*)r019_store_stub,(void*)r019_store_tail,
   (void*)r019_store_stub_end,&r019_store_target,&r019_store_resume,(void*)r019_store,game+0x9aa49d,&r019_unwind[3]);
  if(!victim||!store)refused="parent_unwind";
 }
 if(!refused&&(!VirtualProtect(r019_block,R019_BLOCK,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),r019_block,R019_BLOCK)))
  refused="stub_protect";
 if(!refused&&!(registered=RtlAddFunctionTable(r019_unwind,6,game)!=0))refused="unwind_register";
 if(!refused)for(i=0;i<6;++i){
  PRUNTIME_FUNCTION found=RtlLookupFunctionEntry(game+r019_unwind[i].BeginAddress,&base,NULL);
  if(!found||base!=game||found->UnwindData!=r019_unwind[i].UnwindData)refused="unwind_lookup";
 }
 if(!refused){
  r019_assign_native=(R019Assign)(game+0x9aa290);r019_assign_return=game+0x9ae21a;
  targets[0]=r019_block+R019_VICTIM_AT;targets[1]=(void*)r019_assign;targets[2]=r019_block+R019_STORE_AT;
  status=xsi_install(&r019_sites,game,size,targets,r019_alloc);
  if(status==XSI_APPLIED)r019_installed=1;
 }else status=XSI_REFUSED;
 /* Free only when the game is known to hold stock bytes. After UNCERTAIN a branch may still reach the block. */
 if(status==XSI_REFUSED&&r019_block){
  if(registered)(void)RtlDeleteFunctionTable(r019_unwind);
  (void)VirtualFree(r019_block,0,MEM_RELEASE);r019_block=NULL;
 }
 cand_log("NATIVE-REPLACE install status=%u refused=%s why=%u site=%u written=%u",status,refused?refused:"none",
  r019_sites.why,r019_sites.site,r019_sites.written);
 return status;
}
#endif
