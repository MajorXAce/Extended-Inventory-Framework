/* Verify the one-site diagnostic binding after installation, while capture is dormant. */
#ifndef EIF_SELECTION_ROUTE_PROVIDER_H
#define EIF_SELECTION_ROUTE_PROVIDER_H
#include "selection_route_binding.generated.h"
static int selection_route_provider_ready(SelectionRouteBinding* p,void* volatile* expected_slot)
{
 uint8_t actual[64],call[5];unsigned i,found=0;
 if(!p||!expected_slot||p->forward_slot!=expected_slot||!rcb_role_valid(p)||
  p->setup.phase!=STARTUP_APPLIED_DORMANT||!p->setup.patch_may_exist||!p->setup.resources_may_exist||
  p->commits!=1||p->resumes!=1||p->pause.count||p->pause.release_failure||p->pause.lost_holds||
  !p->published_before_commit||!startup_witness_valid(&p->admitted)||
  p->admitted.game!=p->reader.game||p->admitted.size!=p->reader.size||
  p->original!=p->reader.game+rcb_target(p)||rcb_forward(p)!=(void*)p->original||
  !p->registry||InterlockedCompareExchange(&p->registry->busy,0,0)||
  !rcb_wrapper_unchanged(p)||!rcb_relay_ready(p)||
  !hfcr_encode(p->reader.game+p->site_rva,p->relay,call)||
  pk_raw_read(p->reader.game+p->site_rva,actual,5)||memcmp(actual,call,5))return 0;
 for(i=0;i<16;++i){const HfCallResearchEntry* entry=&p->registry->entries[i];
  if(entry->owner&&entry->site==p->reader.game+p->site_rva){
   if(entry->owner!=p->patch_owner||entry->status!=HFCR_APPLIED||entry->target!=p->relay)return 0;
   ++found;
  }
 }
 if(found!=1)return 0;
 /* Only the CALL changes. Qualify every other pinned byte again after setup. */
 for(i=0;i<p->reader.pin_count;++i){
  const StartupPin* pin=&p->reader.pins[i];unsigned j;
  if(!pin->bytes||!pin->length||pin->length>sizeof actual||pin->rva>p->reader.size||
   pin->length>p->reader.size-pin->rva||pk_raw_read(p->reader.game+pin->rva,actual,pin->length))return 0;
  for(j=0;j<pin->length;++j){
   uint64_t at=(uint64_t)pin->rva+j;
   if(at>=p->site_rva&&at<p->return_rva)continue;
   if(actual[j]!=pin->bytes[j])return 0;
  }
 }
 return 1;
}
#endif
