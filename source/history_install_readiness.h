/* Dormant INSTALL integrity only. Not runtime owner/session admission or enable.
 * Providers/configuration must be stable on their setup owner thread. */
#ifndef EIF_HISTORY_INSTALL_READINESS_H
#define EIF_HISTORY_INSTALL_READINESS_H
#include "history_game_provider.h"
#include "presentation_startup_binding.h"
static int hir_dormant_ready(HistoryGameProvider* writer,PresentationStartupBinding* hud,int(*hud_dormant)(void*),void* user)
{
 uint8_t actual[14],expected[14];unsigned i,j,found=0;HistoryPatchBatch* batch;uintptr_t site;
 if(!writer||!hud||!hud_dormant||!hud_dormant(user)||writer->phase!=STARTUP_APPLIED_DORMANT||hud->setup.phase!=STARTUP_APPLIED_DORMANT||
 !writer->patch_may_exist||!writer->resources_may_exist||!hud->setup.patch_may_exist||!hud->setup.resources_may_exist||writer->commits!=3||writer->resumes!=1||hud->commits!=1||hud->resumes!=1||
 writer->pause.count||writer->pause.release_failure||writer->pause.lost_holds||hud->pause.count||hud->pause.release_failure||hud->pause.lost_holds||
 !writer->reader.game||writer->reader.game!=hud->reader.game||writer->reader.size!=hud->reader.size||writer->admitted.game!=writer->reader.game||hud->admitted.game!=hud->reader.game||writer->admitted.size!=writer->reader.size||hud->admitted.size!=hud->reader.size||
 !startup_witness_valid(&writer->admitted)||!startup_witness_valid(&hud->admitted)||!psb_role_valid(hud)||hud->site_rva!=PSB_HISTORY_SITE||!hud->registry||!hgp_ready(writer)||!psb_wrapper_unchanged(hud)||!psb_relay_ready(hud)||
 !hud->published_before_commit||hud->original!=hud->reader.game+PSB_TARGET||psb_forward(hud)!=(void*)hud->original||InterlockedCompareExchange(&writer->transaction.busy,0,0)||InterlockedCompareExchange(&hud->registry->busy,0,0))return 0;
 for(i=0;i<HPT_BATCHES;++i){batch=&writer->transaction.batches[i];if(!batch->owner)continue;
  if(found||batch->owner!=1||batch->status!=HFCR_APPLIED||batch->attempted!=3||batch->verified!=3)return 0;
  ++found;for(j=0;j<3;++j)if(batch->sites[j].site!=writer->sites[j].site||batch->sites[j].wrapper!=writer->sites[j].wrapper||batch->sites[j].length!=writer->sites[j].length)return 0;
 }
 if(found!=1)return 0;
 site=hud->reader.game+hud->site_rva;found=0;
 for(i=0;i<16;++i){const HfCallResearchEntry* entry=&hud->registry->entries[i];if(entry->owner&&entry->site==site){if(entry->owner!=4||entry->status!=HFCR_APPLIED||entry->target!=hud->relay)return 0;++found;}}
 if(found!=1)return 0;
 for(i=0;i<3;++i){HistoryPatchSite* p=&writer->sites[i];
  if(p->length!=(i==0?6u:i==1?8u:14u)||p->site!=writer->reader.game+(i==0?0xa94037u:i==1?0xa94064u:0xa94195u)||p->wrapper!=writer->relay+i*32)return 0;
  memset(expected,0x90,sizeof(expected));if(!hfcr_encode(p->site,p->wrapper,expected)||gp_raw_read(p->site,actual,p->length)||memcmp(actual,expected,p->length))return 0;
  if(site<p->site+p->length&&p->site<site+5)return 0;
 }
 if(!hfcr_encode(site,hud->relay,expected)||pk_raw_read(site,actual,5)||memcmp(actual,expected,5))return 0;
 return hud_dormant(user)&&hgp_ready(writer);
}
#endif
