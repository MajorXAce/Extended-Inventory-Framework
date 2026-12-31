/* Mod-added copies of the Silo and C4 (EIF-COPY-SUPPORT-034), recognised as old USS did (utility_lineage.h).
 *
 * The SDK lists what mods added. An entity whose direct base is the Silo or C4 takes that utility's family, which is
 * what pickup admission reads (uss_utility_family). One pass per session, once a mission is running. Direct copies
 * only: a copy of a copy, and copies of expendable weapons, stay ordinary. A missing callback leaves the built-in list.
 * Each PC scans its own installed mods; nothing is sent. */
#ifndef EIF_UTILITY_COPIES_INC
#define EIF_UTILITY_COPIES_INC
#include <stddef.h>
enum {UCP_CONTENT_CAP=2048};
static unsigned ucp_done;
static void utility_copies_scan(const HfApi* api,HfMod* mod)
{
 HfContent entry;unsigned index,seen=0;
 if(ucp_done||!api||!mod||api->size<offsetof(HfApi,content)+sizeof api->content||!api->content||
    !api->game_state||api->game_state(mod)!=HF_STATE_MISSION)return;
 ucp_done=1;
 for(index=0;index<UCP_CONTENT_CAP;++index){
  unsigned char identity[8];unsigned types;UssUtilityFamily family;
  memset(&entry,0,sizeof entry);entry.size=(uint32_t)sizeof entry;
  if(!api->content(mod,index,&entry))break;
  ++seen;
  types=uss_known_base_types(entry.base);family=uss_known_base_family(entry.base);
  if(entry.kind!=HF_KIND_ENTITY||!entry.id||!(types&USS_SUPPORT_TYPE_UTILITY))continue;
  memcpy(identity,&entry.id,8);
  if(uss_derived_support_add_family(identity,types,family))
   cand_log("UTILITY-COPY id=%016llx base=%016llx family=%u name=%s",(unsigned long long)entry.id,
    (unsigned long long)entry.base,(unsigned)family,entry.name?entry.name:"?");
  else cand_log("UTILITY-COPY full id=%016llx left_ordinary=1",(unsigned long long)entry.id);
 }
 cand_log("UTILITY-COPY scan content=%u copies=%u",seen,uss_derived_support_count);
}
#endif
