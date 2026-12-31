/* Read-only qualification of a consumer body containing our owned CALL patch.
 * Caller must supply the current owner-thread/startup gate and SDK read_code.
 * This does not install hooks, establish global patch ownership or stop writers. */
#ifndef USS_ADS_CONSUMER_CODE_PIN_H
#define USS_ADS_CONSUMER_CODE_PIN_H
#include "startup_game_provider.h"
#ifndef USS_ACTIVE_CALLER_ASSIGNMENT
#error Consumer qualification requires the seven-byte assignment provider
#endif
enum { ACP_RVA=0x1286330, ACP_SIZE=0x25d8, ACP_PATCH_OFFSET=0x16a };
static int acp_owned(const GameProvider* p,const StartupSetup* setup,uintptr_t game,uint8_t patch[7])
{
 unsigned i,found=0;uintptr_t site;
 if(!p||!setup||!game||game>UINTPTR_MAX-ACP_RVA-ACP_SIZE||
    p->reader.game!=game||p->reader.size<ACP_RVA+ACP_SIZE||
    setup->phase!=STARTUP_APPLIED_DORMANT||!setup->claimed||!setup->patch_may_exist||
    p->transaction.busy||p->pause.count||p->pause.release_failure||p->pause.lost_holds||
    p->commits!=1||p->resumes!=1||p->original!=game+0xfd9d40||!p->relay)return 0;
 site=game+ACP_RVA+ACP_PATCH_OFFSET;
 for(i=0;i<16;++i){const AssignmentPatchEntry* e=&p->transaction.entries[i];
  if(!e->owner)continue;
  if(!e->site||e->site>UINTPTR_MAX-7)return 0;
  if(e->site<site+7&&site<e->site+7){
   if(e->site!=site||e->owner!=1||e->target!=p->relay||e->status!=HFCR_APPLIED)return 0;
   ++found;
  }
 }
 return found==1&&assignment_encode(site,p->relay,patch);
}
static int acp_qualify(const GameProvider* p,const StartupSetup* setup,const HfApi* api,
                       uintptr_t game,const uint8_t* pristine,size_t size)
{
 uint8_t patch[7],after[7],current[64],expected[64];uintptr_t target=0;size_t at,n,i;
 if(!api||!api->read_code||!pristine||size!=ACP_SIZE||!acp_owned(p,setup,game,patch)||
    !assignment_original_target(game+ACP_RVA+ACP_PATCH_OFFSET,pristine+ACP_PATCH_OFFSET,&target)||
    target!=p->original)return 0;
 for(at=0;at<size;at+=n){
  n=size-at;if(n>sizeof current)n=sizeof current;
  memcpy(expected,pristine+at,n);
  for(i=0;i<n;++i)if(at+i>=ACP_PATCH_OFFSET&&at+i<ACP_PATCH_OFFSET+7)
   expected[i]=patch[at+i-ACP_PATCH_OFFSET];
  if(api->read_code(game+ACP_RVA+at,current,n)!=0||memcmp(current,expected,n))return 0;
 }
 /* Fresh ownership and bytes bracket qualification; not atomicity or ABA proof. */
 return acp_owned(p,setup,game,after)&&!memcmp(patch,after,7)&&
        api->read_code(game+ACP_RVA+ACP_PATCH_OFFSET,current,7)==0&&!memcmp(current,patch,7);
}
#endif
