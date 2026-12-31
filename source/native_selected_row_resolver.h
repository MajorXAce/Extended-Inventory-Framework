/* Native row/key supplied before the platform switch. Reuse the existing small
 * entity-generation reader; native held-candidate/query code remains authority
 * for actual weapon use. No full inventory capture or native effect permission. */
#ifndef EIF_NATIVE_SELECTED_ROW_RESOLVER_H
#define EIF_NATIVE_SELECTED_ROW_RESOLVER_H
#include "point_selected_bridge.h"
#include "inventory_native_selected_lookup.h"
#include "sdk_compat.h"
typedef struct NativeSelectedFrame {PointSelectedFrame saved;} NativeSelectedFrame;
_Static_assert(sizeof(NativeSelectedFrame)==0x198,"native row bridge frame");
typedef struct NativeSelectedResolver {
 const HfApi* api;const InventoryMembershipRegistry* registry;const uint64_t* epoch;
 const InventorySlotHandle* expected;uint64_t game;unsigned thread,enabled;
} NativeSelectedResolver;
typedef struct NativeSelectedResolution {unsigned reason,reads,bytes,status,read_failed;uint32_t member;uint64_t tagged;} NativeSelectedResolution;
enum {NRR_ARGUMENT,NRR_DISABLED,NRR_NATIVE,NRR_CONTEXT,NRR_ROW,NRR_READ,NRR_CHANGED,NRR_REGISTRY,NRR_OK,NRR_LIFETIME};
typedef struct NrrRead {const NativeSelectedResolver* context;NativeSelectedResolution* result;} NrrRead;
static inline int nsr_read(void* user,uint64_t address,void* out,unsigned bytes)
{
 NrrRead* io=user;++io->result->reads;io->result->bytes+=bytes;
 if(io->context->api->read((uintptr_t)address,out,bytes)){++io->result->read_failed;return 0;}return 1;
}
/* Outer adapter admits its established owner thread and catches owned read faults. */
static inline uint64_t native_selected_resolve(const NativeSelectedResolver* c,const NativeSelectedFrame* f,NativeSelectedResolution* output)
{
 NativeSelectedResolution result={0};InventoryMemberResult member={0},closing={0};InventoryNativeSelectedRow native={0};
 EntityInstance current={0},expected_member={0};NrrRead io={c,&result};uint64_t row;uint32_t actor,selector=0;const ExtraSlotState* state;
 if(!c||!f||!output)goto done;
 result.reason=NRR_DISABLED;if(!c->enabled)goto done;
 result.reason=NRR_NATIVE;if((uint32_t)f->saved.rax<IMR_FIRST_EXTRA_SELECTOR)goto done;
 result.reason=NRR_CONTEXT;actor=(uint32_t)f->saved.rcx;
 if(!uss_sdk_compatible(c->api)||!c->api->read||!c->registry||c->registry->retired||!c->epoch||!c->thread||
    c->registry->thread!=c->thread||*c->epoch!=c->registry->session||
    !binding_address(c->game,0x82a8bb)||f->saved.return_address!=c->game+0x82a8b7||
    f->saved.r14!=c->registry->owner.binding.manager||actor!=c->registry->owner.binding.owner||f->saved.r15||
    f->saved.rdx>(UINT64_MAX-f->saved.r8)/8)goto done;
 row=f->saved.r8+f->saved.rdx*8;result.reason=NRR_ROW;
 if(!binding_address(row,32)||row!=c->registry->owner.binding.row||(uint32_t)f->saved.rax==UINT32_MAX)goto done;
 native=(InventoryNativeSelectedRow){*c->epoch,f->saved.r14,row,actor,(uint32_t)f->saved.rax,c->thread};
 result.reason=NRR_REGISTRY;result.status=inventory_native_selected_lookup(c->registry,&native,c->expected,&member);
 if(result.status!=IMR_MEMBER)goto done;
 state=c->registry->entries[member.handle.index].state;result.reason=NRR_LIFETIME;
 expected_member=state->evidence.member;
 if(!entity_instance_capture(nsr_read,&io,*c->epoch,expected_member.registry,member.member,&current)){
  if(result.read_failed)result.reason=NRR_READ;goto done;
 }
 if(!entity_instance_same_lifetime(&current,&expected_member))goto done;
 result.reason=NRR_READ;if(!nsr_read(&io,row+28,&selector,4))goto done;
 result.reason=NRR_CHANGED;if(selector!=(uint32_t)f->saved.rax||!c->enabled||*c->epoch!=c->registry->session)goto done;
 result.reason=NRR_REGISTRY;
 if(inventory_native_selected_lookup(c->registry,&native,c->expected,&closing)!=IMR_MEMBER||
    closing.member!=member.member||closing.member_registration!=member.member_registration||!imr_handle_equal(closing.handle,member.handle))goto done;
 result.reason=NRR_OK;result.member=member.member;result.tagged=UINT64_C(0x8000000000000000)|member.member;
done:if(output)*output=result;return result.tagged;
}
#endif