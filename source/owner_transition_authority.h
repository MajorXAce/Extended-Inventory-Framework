/* OFFLINE owner-level transition model. No SDK, game writes, native calls or
 * mutation of borrowed slot/registry states. A future native adapter must prove
 * origin, fresh evidence and effect boundaries; this model cannot do that. */
#ifndef USS_OWNER_TRANSITION_AUTHORITY_H
#define USS_OWNER_TRANSITION_AUTHORITY_H
#include "inventory_membership_registry.h"

struct OwnerTransitionAuthority;
/* One retained domain per owner/session, shared by all attempts to claim it. */
typedef struct OtaDomain {unsigned thread;uint32_t owner;uint64_t session,next_incarnation;struct OwnerTransitionAuthority* live;} OtaDomain;
typedef struct OtaToken {uint64_t session,incarnation,serial;uint32_t owner;} OtaToken;
/* Fresh unexposed domain, retained for the session. Never reset while tokens live. */
static inline int ota_domain_init(OtaDomain* d,unsigned thread,uint64_t session,uint32_t owner)
{if(!d||!thread||!session||!owner)return 0;memset(d,0,sizeof(*d));d->thread=thread;d->session=session;d->owner=owner;return 1;}
static inline int ota_token_equal(OtaToken a,OtaToken b)
{return a.session==b.session&&a.incarnation==b.incarnation&&a.serial==b.serial&&a.owner==b.owner;}
typedef enum OtaKind { OTA_NATIVE=1, OTA_EXTRA=2 } OtaKind;
typedef struct OtaEndpoint {
    OtaKind kind; uint32_t selector; unsigned resolved;
    EntityInstance owner,member;
    uint64_t manager,row,registration;
    InventorySlotHandle handle;
} OtaEndpoint;
typedef enum OtaPhase { OTA_IDLE=0,OTA_PREPARED,OTA_ENTERED,OTA_WAITING,OTA_COMMITTED,OTA_CANCELLED,OTA_INTERRUPTED,OTA_RETIRED } OtaPhase;
typedef enum OtaIntent { OTA_CHOICE=0,OTA_TEMPORARY,OTA_RETURN } OtaIntent;
typedef struct OwnerTransitionAuthority {
    unsigned thread,initialized,publishable,return_valid;
    uint64_t incarnation,serial,revision,deadline,last_tick,action,return_action,return_revision;
    OtaDomain* domain;OtaToken token;OtaPhase phase; OtaIntent intent;
    OtaEndpoint selected,outgoing,requested,incoming,return_to,temporary;
} OwnerTransitionAuthority;

/* Endpoint comparisons span independently fresh captures. Registry extent may
 * grow on item creation; it is not lifetime identity. Capture coherence/bounds
 * remain the producer's strict responsibility. Storage relocation still refuses. */
static inline int ota_owner_equal(const OtaEndpoint* a,const OtaEndpoint* b)
{return a&&b&&entity_instance_same_lifetime(&a->owner,&b->owner)&&a->manager==b->manager&&a->row==b->row;}
static inline int ota_endpoint_valid(const OtaEndpoint* e)
{
    if(!e||!e->owner.session||!e->owner.entity||!e->manager||!e->row||!e->selector)return 0;
    if(e->resolved&&(!e->member.entity||e->member.entity==UINT32_MAX||e->member.session!=e->owner.session))return 0;
    if(e->kind==OTA_NATIVE)return e->selector<IMR_FIRST_EXTRA_SELECTOR;
    return e->kind==OTA_EXTRA&&e->selector>=IMR_FIRST_EXTRA_SELECTOR&&e->resolved&&e->registration&&
        e->handle.session==e->owner.session&&e->handle.owner==e->owner.entity&&e->handle.incarnation&&e->handle.serial&&e->handle.index<IMR_CAPACITY;
}
static inline int ota_endpoint_equal(const OtaEndpoint* a,const OtaEndpoint* b)
{
    return ota_endpoint_valid(a)&&ota_endpoint_valid(b)&&ota_owner_equal(a,b)&&a->kind==b->kind&&a->selector==b->selector&&a->resolved==b->resolved&&
        (!a->resolved||entity_instance_same_lifetime(&a->member,&b->member))&&
        (a->kind!=OTA_EXTRA||(a->registration==b->registration&&imr_handle_equal(a->handle,b->handle)));
}
/* Native codes below9 are merely reserved here, not certified engine-valid.
 * The caller supplies platform-validated owner/member evidence. NULL member is
 * an unresolved creation intent and cannot become committed selection. */
static inline int ota_native_endpoint(const BoundSnapshot* owner,uint32_t selector,const EntityInstance* member,OtaEndpoint* out)
{
    OtaEndpoint e={0};
    if(!owner||!out||owner->instance.entity!=owner->binding.owner)return 0;
    e.kind=OTA_NATIVE;e.selector=selector;e.owner=owner->instance;e.manager=owner->binding.manager;e.row=owner->binding.row;
    if(member){e.member=*member;e.resolved=1;}
    if(!ota_endpoint_valid(&e))return 0;
    *out=e;return 1;
}
/* Fresh OWNED proof is necessary, never sufficient permission for a native effect. */
static inline int ota_extra_endpoint(const InventoryMembershipRegistry* registry,unsigned thread,uint32_t selector,
    const InventorySlotHandle* handle,const ExtraSlotEvidence* current,OtaEndpoint* out)
{
    InventoryMemberQuery q={0};InventoryMemberResult m={0};OtaEndpoint e={0};
    if(!registry||!current||!handle||!out)return 0;
    q.use=IMR_OWNED;q.owner=current->owner.binding.owner;q.selector=selector;q.thread=thread;q.session_ready=1;q.session=current->owner.instance.session;
    if(imr_lookup(registry,&q,handle,current,&m)!=IMR_MEMBER)return 0;
    e.kind=OTA_EXTRA;e.selector=selector;e.resolved=1;e.owner=current->owner.instance;e.member=current->member;
    e.manager=current->owner.binding.manager;e.row=current->owner.binding.row;e.registration=m.member_registration;e.handle=m.handle;
    if(!ota_endpoint_valid(&e))return 0;
    *out=e;return 1;
}
/* Initialize fresh zeroed/unexposed storage; caller drains old users before reuse. */
static inline int ota_init(OwnerTransitionAuthority* a,OtaDomain* domain,const OtaEndpoint* selected)
{
    if(!a||a->initialized||!domain||!domain->thread||!domain->session||domain->live||domain->next_incarnation==UINT64_MAX||
       !ota_endpoint_valid(selected)||!selected->resolved||selected->owner.session!=domain->session||selected->owner.entity!=domain->owner)return 0;
    memset(a,0,sizeof(*a));a->initialized=1;a->thread=domain->thread;a->incarnation=++domain->next_incarnation;a->domain=domain;domain->live=a;a->selected=*selected;a->revision=1;a->publishable=1;return 1;
}
static inline int ota_context(const OwnerTransitionAuthority* a,unsigned thread)
{return a&&a->initialized&&a->thread==thread&&a->phase!=OTA_RETIRED&&a->domain&&a->domain->live==a&&
    a->domain->session==a->selected.owner.session&&a->domain->owner==a->selected.owner.entity;}
static inline int ota_busy(const OwnerTransitionAuthority* a)
{return a&&(a->phase==OTA_PREPARED||a->phase==OTA_ENTERED||a->phase==OTA_WAITING);}
/* PREPARED has made no modeled effect. After ENTERED, timeout means unknown
 * native effects: withdraw authority, never rollback or automatically retry. */
static inline int ota_live(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now)
{
    if(!ota_context(a,thread)||!ota_busy(a)||!token.serial||!ota_token_equal(token,a->token))return 0;
    if(now<a->last_tick){a->phase=OTA_INTERRUPTED;a->publishable=0;a->return_valid=0;return 0;}
    a->last_tick=now;
    if(now>=a->deadline){
        if(a->phase==OTA_PREPARED)a->phase=OTA_CANCELLED;
        else {a->phase=OTA_INTERRUPTED;a->publishable=0;a->return_valid=0;}
        return 0;
    }
    return 1;
}
static inline int ota_prepare(OwnerTransitionAuthority* a,unsigned thread,const OtaEndpoint* current,const OtaEndpoint* requested,
    OtaIntent intent,uint64_t action,uint64_t now,uint64_t timeout,OtaToken* token)
{
    if(!token||!ota_context(a,thread)||ota_busy(a)||a->phase==OTA_INTERRUPTED||!a->publishable||
       a->serial==UINT64_MAX||a->revision==UINT64_MAX||!timeout||timeout>UINT64_MAX-now||
       !ota_endpoint_equal(&a->selected,current)||!ota_endpoint_valid(requested)||!ota_owner_equal(current,requested)||
       (unsigned)intent>(unsigned)OTA_RETURN)return 0;
    if(intent==OTA_TEMPORARY&&(!action||current->kind!=OTA_EXTRA||requested->kind!=OTA_NATIVE))return 0;
    if(intent==OTA_RETURN&&(!a->return_valid||action!=a->return_action||a->revision!=a->return_revision||
       !ota_endpoint_equal(current,&a->temporary)||!ota_endpoint_equal(requested,&a->return_to)))return 0;
    a->token.session=a->selected.owner.session;a->token.owner=a->selected.owner.entity;
    a->token.incarnation=a->incarnation;a->token.serial=++a->serial;a->deadline=now+timeout;a->last_tick=now;a->outgoing=*current;a->requested=*requested;a->incoming=*requested;
    a->intent=intent;a->action=action;a->phase=OTA_PREPARED;
    if(intent!=OTA_RETURN)a->return_valid=0;
    *token=a->token;return 1;
}
/* Grants one modeled entry. No native callback is present in this core. */
static inline int ota_enter(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now,const OtaEndpoint* outgoing)
{
    if(!ota_live(a,thread,token,now)||a->phase!=OTA_PREPARED||!ota_endpoint_equal(&a->outgoing,outgoing))return 0;
    a->publishable=0;a->phase=OTA_ENTERED;return 1;
}
static inline int ota_leave(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now)
{
    if(!ota_live(a,thread,token,now)||a->phase!=OTA_ENTERED)return 0;
    a->phase=OTA_WAITING;return 1;
}
/* Native incoming creation can be resolved once, after entry, using a newly
 * validated native endpoint. A registered-extra request is already pinned. */
static inline int ota_resolve_incoming_diagnostic(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now,const OtaEndpoint* incoming,const char** stage)
{
 #define OTA_CHECK(label,condition) do {if(stage)*stage=(label);if(!(condition))return 0;} while(0)
 OTA_CHECK("AUTHORITY_LIVE",ota_live(a,thread,token,now));
 OTA_CHECK("AUTHORITY_PHASE",a->phase==OTA_ENTERED||a->phase==OTA_WAITING);
 OTA_CHECK("ALREADY_RESOLVED",!a->incoming.resolved);
 OTA_CHECK("ENDPOINT_VALID",ota_endpoint_valid(incoming)&&incoming->resolved&&incoming->kind==OTA_NATIVE);
 OTA_CHECK("REQUEST_KIND",a->requested.kind==OTA_NATIVE);
 OTA_CHECK("REQUEST_SELECTOR",incoming->selector==a->requested.selector);
 OTA_CHECK("OWNER_EQUAL",ota_owner_equal(&a->requested,incoming));
 a->incoming=*incoming;if(stage)*stage="ADMITTED";return 1;
 #undef OTA_CHECK
}
static inline int ota_resolve_incoming(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now,const OtaEndpoint* incoming)
{return ota_resolve_incoming_diagnostic(a,thread,token,now,incoming,NULL);}
/* Both participants must have fresh lifetime proof. Does not mutate registry,
 * ExtraSlotState.active, the game, or a cross-thread publication. */
static inline int ota_commit(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now,
    const OtaEndpoint* outgoing,const OtaEndpoint* incoming)
{
    if(!ota_live(a,thread,token,now)||a->phase!=OTA_WAITING||!a->incoming.resolved||
       !ota_endpoint_equal(&a->outgoing,outgoing)||!ota_endpoint_equal(&a->incoming,incoming))return 0;
    a->selected=*incoming;++a->revision;a->phase=OTA_COMMITTED;a->publishable=1;
    if(a->intent==OTA_TEMPORARY){a->return_to=*outgoing;a->temporary=*incoming;a->return_action=a->action;a->return_revision=a->revision;a->return_valid=1;}
    else a->return_valid=0;
    return 1;
}
/* Only cancellation BEFORE entry is proven effect-free in this model. */
static inline int ota_cancel(OwnerTransitionAuthority* a,unsigned thread,OtaToken token,uint64_t now,const OtaEndpoint* current)
{
    if(!ota_live(a,thread,token,now)||a->phase!=OTA_PREPARED||!ota_endpoint_equal(&a->selected,current))return 0;
    a->phase=OTA_CANCELLED;return 1;
}
static inline int ota_selected(const OwnerTransitionAuthority* a,unsigned thread,const OtaEndpoint* current,OtaEndpoint* out)
{
    if(!out||!ota_context(a,thread)||ota_busy(a)||!a->publishable||!ota_endpoint_equal(&a->selected,current))return 0;
    *out=a->selected;return 1;
}
/* Bad/stale return evidence never produces an endpoint; explicit invalidation
 * can revoke a ticket when a platform observes consumption or replacement. */
static inline int ota_return_target(const OwnerTransitionAuthority* a,unsigned thread,uint64_t action,
    const OtaEndpoint* selected,const OtaEndpoint* target,OtaEndpoint* out)
{
    if(!out||!ota_context(a,thread)||ota_busy(a)||!a->publishable||!a->return_valid||action!=a->return_action||a->revision!=a->return_revision||
       !ota_endpoint_equal(&a->selected,selected)||!ota_endpoint_equal(&a->temporary,selected)||!ota_endpoint_equal(&a->return_to,target))return 0;
    *out=a->return_to;return 1;
}
static inline int ota_revoke_return(OwnerTransitionAuthority* a,unsigned thread)
{if(!ota_context(a,thread))return 0;a->return_valid=0;return 1;}
static inline int ota_interrupt(OwnerTransitionAuthority* a,unsigned thread,OtaToken token)
{
    if(!ota_context(a,thread)||!ota_busy(a)||!ota_token_equal(token,a->token))return 0;
    a->phase=OTA_INTERRUPTED;a->publishable=0;a->return_valid=0;return 1;
}
static inline int ota_retire(OwnerTransitionAuthority* a,unsigned thread)
{
    if(!ota_context(a,thread))return 0;
    a->domain->live=NULL;a->phase=OTA_RETIRED;a->publishable=0;a->return_valid=0;return 1;
}
#endif
