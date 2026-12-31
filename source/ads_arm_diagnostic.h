/* Private diagnostic equivalent of the existing arm path. No added game reads,
 * native effects, relaxed predicates or retry. Stage is the first failed check. */
#ifndef EIF_ADS_ARM_DIAGNOSTIC_H
#define EIF_ADS_ARM_DIAGNOSTIC_H
#include "constructor_observation_sdk.h"
enum { AAD_ARGUMENT,AAD_SCOPE,AAD_ROOT,AAD_REGISTRY,AAD_OWNER,AAD_MEMBER,AAD_SNAPSHOT,AAD_RECORD,AAD_READY };
typedef struct AdsArmDetail {unsigned stage,detail,ok,calls,bytes,read_failed;} AdsArmDetail;
static inline int ads_constructor_arm_detail(ConstructorSdkObservation* s,uint32_t member,uint64_t resource,uint32_t selector,uint64_t now,AdsArmDetail* result)
{
 ConstructorReadBudget budget={0};ConstructorScope scope={0};ConstructorSnapshot check={0};uint64_t roots[4]={0};unsigned i,prior_calls=0,prior_bytes=0;int ok=0;
 static const uint32_t offsets[3]={0x3326738,0x3326dc0,0x346d560};
 if(!result)return 0;memset(result,0,sizeof *result);
 if(!s||s->record.armed||s->record.busy||s->record.ready||s->record.arms>=CTOR_MAX_ARMS||!member||member==UINT32_MAX||!resource||
    (selector!=3&&selector!=EIF163_EXTRA_SELECTOR)||!uss_sdk_compatible(s->scope.api)||!s->scope.api->session||!s->scope.mod)goto done;
 memset(&s->scope.armed_session,0,sizeof s->scope.armed_session);s->scope.api->session(s->scope.mod,&s->scope.armed_session);
 s->native=(ConstructorNativeIo){0};s->native.memory_user=&s->scope;s->native.read=constructor_sdk_read;
 s->native.plan.scope_user=&s->scope;s->native.plan.scope=constructor_sdk_scope;s->native.plan.exe=s->scope.exe;s->native.plan.resource=resource;
 s->io=(ConstructorReadIo){&s->native,s->scope.game,constructor_native_read,constructor_native_context};budget.io=&s->io;
 result->stage=AAD_SCOPE;if(!constructor_sdk_scope(&s->scope,&budget,&scope))goto done;
 result->stage=AAD_ROOT;for(i=0;i<3;++i){result->detail=i;if(!constructor_read(&budget,s->scope.game+offsets[i],&roots[i],8))goto done;}
 result->stage=AAD_REGISTRY;result->detail=3;if(!constructor_read(&budget,s->scope.exe+0x1b135b8,&roots[3],8))goto done;
 result->stage=AAD_OWNER;result->detail=0;if(!bound_snapshot_capture(constructor_budget_read,&budget,scope.epoch,roots[3],roots[0],scope.actor,&s->native.plan.owner))goto done;
 result->stage=AAD_MEMBER;if(!extra_member_capture(constructor_budget_read,&budget,scope.epoch,roots[3],roots[1],member,resource,&s->native.plan.member))goto done;
 s->native.plan.expected=(ConstructorIdentity){scope.epoch,roots[2],scope.actor,member,selector,scope.thread};
 result->stage=AAD_SNAPSHOT;if(!constructor_sdk_observation_final(&s->scope,&budget,scope.epoch,scope.thread))goto done;
 prior_calls=budget.calls;prior_bytes=budget.bytes;if(!constructor_memory_snapshot(&s->io,&s->native.plan.expected,&check,&budget))goto done;
 result->stage=AAD_RECORD;ok=constructor_record_arm(&s->record,&s->native.plan.expected,now,15000);if(ok)result->stage=AAD_READY;
done:result->ok=(unsigned)ok;result->calls=prior_calls+budget.calls;result->bytes=prior_bytes+budget.bytes;result->read_failed=budget.failed;return ok;
}
#endif
