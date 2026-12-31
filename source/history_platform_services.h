/* Concrete SDK services for the history helper. Not an installer or state hook.
 * Session/module admission remains external; each member capture is fresh and
 * pinned to a registry entry through a private platform-reader copy. */
#ifndef EIF_HISTORY_PLATFORM_SERVICES_H
#define EIF_HISTORY_PLATFORM_SERVICES_H
#include "history_writer_helper.h"
#include "extra_platform_reader.h"
typedef struct HistoryPlatformServices {
 const HfApi* api;const ExtraPlatformReader* platform;
 HistoryRequestLifetime* lifetime;HistoryPublication* publication;
 const InventoryMembershipRegistry* registry;
 unsigned captures,reads,writes;
} HistoryPlatformServices;
static int hps_context(const HistoryPlatformServices* p)
{return p&&p->api&&uss_sdk_compatible(p->api)&&p->api->read&&p->lifetime&&p->registry&&p->publication&&p->lifetime->thread==GetCurrentThreadId()&&p->registry->thread==GetCurrentThreadId()&&!p->registry->retired&&!p->lifetime->failed&&p->registry->session==p->lifetime->session&&p->publication->owner==p->lifetime->owner&&p->publication->session==p->lifetime->session&&p->lifetime->ready&&p->lifetime->ready(p->lifetime->user);}
static int hps_words(void* user,HistoryNativeWords* output)
{
 HistoryPlatformServices* p=user;uint32_t row[4];HistoryNativeWords result;
 if(!output||!hps_context(p)||!p->lifetime->active||!binding_address(p->lifetime->record,sizeof(row)))return 0;
 ++p->reads;if(p->api->read(p->lifetime->record,row,sizeof(row)))return 0;
 result=(HistoryNativeWords){row[0],row[1],row[2],row[3]};if(result.owner!=p->lifetime->owner)return 0;
 *output=result;return 1;
}
static int hps_scalars(void* user,uint32_t* recent,uint32_t* weapon)
{
 HistoryPlatformServices* p=user;uint32_t row[4];
 /* HUD readback may run outside the synchronous request; it still requires
  * owner-thread/current admission. Caller brackets read with publication seq. */
 if(!recent||!weapon||!hps_context(p)||!binding_address(p->lifetime->record,sizeof(row)))return 0;
 ++p->reads;if(p->api->read(p->lifetime->record,row,sizeof(row))||row[0]!=p->lifetime->owner)return 0;
 *recent=row[2];*weapon=row[3];return 1;
}
static int hps_member(void* user,uint32_t selector,InventorySlotHandle* handle,ExtraSlotEvidence* evidence)
{
 HistoryPlatformServices* p=user;ExtraPlatformReader local={0};ExtraPlatformCapture capture={0};InventoryMemberQuery query={0};InventoryMemberResult result={0};InventorySlotHandle expected={0};uint64_t registration=0;
 if(!handle||!evidence||!hps_context(p)||!p->platform||!p->lifetime->active||selector<IMR_FIRST_EXTRA_SELECTOR)return 0;
 const InventoryMembershipRegistry* registry=p->registry;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 InventoryMemberResult publication={0};
 if(ct_local_selected(registry,selector,NULL,0,&publication)!=IMR_MEMBER)return 0;
 expected=publication.handle;
 registration=publication.member_registration;
 const ExtraSlotState* state=registry->entries[expected.index].state;
 local=*p->platform;local.member=publication.member;local.resource=binding_u64(state->evidence.descriptor);
#else
 for(unsigned i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* entry=&registry->entries[i];
  if(!entry->used||entry->selector!=selector)continue;
  if(!entry->state||entry->state->phase!=EXTRA_BOUND||entry->state->registration!=entry->registration)return 0;
  local=*p->platform;local.member=entry->state->evidence.member.entity;local.resource=binding_u64(entry->state->evidence.descriptor);
  expected=(InventorySlotHandle){p->registry->session,p->registry->incarnation,entry->serial,p->lifetime->owner,i};
  registration=entry->registration;
  break;
 }
#endif
 if(!expected.serial||local.epoch!=p->lifetime->session)return 0;
 ++p->captures;if(!extra_platform_capture(&local,&capture)||!capture.valid||p->registry!=registry||
    !hps_context(p)||!p->lifetime->active)return 0;
 query.use=IMR_OWNED;query.owner=p->lifetime->owner;query.selector=selector;query.thread=GetCurrentThreadId();query.session_ready=1;query.session=p->lifetime->session;
 if(imr_lookup(registry,&query,&expected,&capture.evidence,&result)!=IMR_MEMBER||result.member_registration!=registration)return 0;
 *handle=result.handle;*evidence=capture.evidence;return 1;
}
static int hps_write(void* user,uint32_t recent,uint32_t weapon)
{
 HistoryPlatformServices* p=user;
 if(!hps_context(p)||!p->api->write||!p->lifetime->active||!p->lifetime->scope.open||!p->lifetime->scope.busy||atomic_load(&p->publication->poisoned)||!(atomic_load(&p->publication->sequence)&1)||!binding_address(p->lifetime->record,16))return 0;
 ++p->writes;if(p->api->write(p->lifetime->record+8,&recent,4))return 0;
 /* Native reentry during the first store expires this observer. Preserve the
  * entered/possibly landed store; do not supply a second unqualified word. */
 if(!p->lifetime->scope.open||!hps_context(p))return 0;
 ++p->writes;if(p->api->write(p->lifetime->record+12,&weapon,4))return 0;
 return 1; /* Helper performs coherent readback/commit; partial failure poisons. */
}
#endif
