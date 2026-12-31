/* Internal metadata design prototype only; no native or SDK effects/public ABI. */
#ifndef EIF_CONSUMER_REQUEST_METADATA_PROTOTYPE_H
#define EIF_CONSUMER_REQUEST_METADATA_PROTOTYPE_H
#include "extra_membership_release.h"
enum CrResult {CR_OK=0,CR_ARGUMENT,CR_SOURCE,CR_OWNER,CR_DUPLICATE,CR_CAPACITY,CR_CATEGORY,CR_STALE,CR_CLOSED,CR_BUSY,CR_MEMBER,CR_AMBIGUOUS,CR_NONE,CR_CONFLICT};
typedef struct CrSource {const void* api;const void* framework_mod;uint64_t generation;unsigned alive;} CrSource;
typedef struct CrCatalog CrCatalog;
typedef struct CrConsumer {uint64_t key,generation,registered_generation;unsigned open;CrCatalog* catalog;} CrConsumer;
typedef struct CrDefinition {uint32_t local_name,category,group,placement;uint64_t resource;uint32_t selector;} CrDefinition;
typedef struct CrHandle {uint64_t domain,consumer,serial;unsigned index;} CrHandle;
/* A metadata borrow token, NEVER a native operation/admission ticket. */
typedef struct CrBorrow {CrHandle definition;uint64_t serial;} CrBorrow;
typedef struct CrUsage {unsigned budget,occupied,draining,borrowing,bound;} CrUsage;
typedef struct CrRequest {
 unsigned used,closing,bound;CrConsumer* consumer;uint64_t consumer_generation,serial,borrow_serial;unsigned borrowing;
 CrDefinition definition;InventorySlotHandle member;
} CrRequest;
struct CrCatalog {
 unsigned initialized;CrSource* source;const void* api;const void* framework_mod;uint64_t generation,next_consumer,next_definition,next_borrow;
 InventoryMembershipRegistry* registry;CrRequest requests[IMR_CAPACITY];
};
static unsigned cr_init(CrCatalog* c,CrSource* source,InventoryMembershipRegistry* registry){
 if(!c||c->initialized||!source||!source->alive||!source->generation||!source->api||!source->framework_mod||!registry)return CR_ARGUMENT;
 c->source=source;c->api=source->api;c->framework_mod=source->framework_mod;c->generation=source->generation;c->registry=registry;c->initialized=1;return CR_OK;}
static int cr_source(const CrCatalog* c){return c&&c->initialized&&c->source&&c->source->alive&&c->generation==c->source->generation&&c->api==c->source->api&&c->framework_mod==c->source->framework_mod;}
static unsigned cr_consumer(CrCatalog* c,CrConsumer* owner){
 if(!cr_source(c))return CR_SOURCE;if(!owner||owner->key||!owner->generation||c->next_consumer==UINT64_MAX)return CR_ARGUMENT;
 owner->key=++c->next_consumer;owner->registered_generation=owner->generation;owner->open=1;owner->catalog=c;return CR_OK;}
static CrRequest* cr_resolve(CrCatalog* c,CrHandle h){CrRequest* r;if(!c||!c->initialized||h.domain!=c->generation||h.index>=IMR_CAPACITY)return NULL;r=&c->requests[h.index];return r->used&&r->serial==h.serial&&r->consumer->key==h.consumer?r:NULL;}
static unsigned cr_request(CrCatalog* c,CrConsumer* owner,const CrDefinition* definition,CrHandle* output){unsigned i,free=IMR_CAPACITY;CrRequest* r;
 if(!cr_source(c))return CR_SOURCE;if(!owner||!owner->key||!owner->open||owner->catalog!=c||owner->generation!=owner->registered_generation)return CR_OWNER;
 if(!definition||!output||!definition->local_name||!definition->resource)return CR_ARGUMENT;
 if(definition->selector<IMR_FIRST_EXTRA_SELECTOR||definition->selector==UINT32_MAX)return CR_ARGUMENT;
 if(definition->category!=1)return CR_CATEGORY; /* proposed supported WEAPON category, not native classification */
 for(i=0;i<IMR_CAPACITY;++i){r=&c->requests[i];if(!r->used){if(free==IMR_CAPACITY)free=i;continue;}
  if(r->consumer==owner&&r->definition.local_name==definition->local_name)return CR_DUPLICATE;
  /* A closing definition keeps its claim until exact collection. */
  if(r->definition.selector==definition->selector)return CR_CONFLICT;}
 if(free==IMR_CAPACITY||c->next_definition==UINT64_MAX)return CR_CAPACITY;
 r=&c->requests[free];memset(r,0,sizeof *r);r->used=1;r->consumer=owner;r->consumer_generation=owner->generation;r->serial=++c->next_definition;r->definition=*definition;
 *output=(CrHandle){c->generation,owner->key,r->serial,free};return CR_OK;}
static unsigned cr_begin(CrCatalog* c,CrConsumer* owner,CrHandle h,CrBorrow* output){CrRequest* r;
 if(!cr_source(c))return CR_SOURCE;if(!output||!(r=cr_resolve(c,h)))return CR_STALE;
 if(owner!=r->consumer||!owner->open||owner->generation!=r->consumer_generation)return CR_OWNER;
 if(r->closing)return CR_CLOSED;if(r->borrowing||c->next_borrow==UINT64_MAX)return CR_BUSY;
 r->borrowing=1;r->borrow_serial=++c->next_borrow;*output=(CrBorrow){h,r->borrow_serial};return CR_OK;}
static unsigned cr_end(CrCatalog* c,CrBorrow borrow){CrRequest* r=cr_resolve(c,borrow.definition);
 if(!r||!r->borrowing||r->borrow_serial!=borrow.serial)return CR_STALE;r->borrowing=0;return CR_OK;}
/* Metadata admission only. A successful lookup is not a native draw ticket. */
static int cr_lookup_member(const CrCatalog* c,const CrRequest* r,unsigned thread,
    const InventorySlotHandle* member,const ExtraSlotEvidence* current,InventoryMemberResult* output)
{
 InventoryMemberQuery q={IMR_OWNED,c->registry->owner.binding.owner,r->definition.selector,0,thread,1,c->registry->session};
 return member&&current&&binding_u64(current->descriptor)==r->definition.resource&&
    imr_lookup(c->registry,&q,member,current,output)==IMR_MEMBER;
}

/* Framework-only association of an ALREADY validated canonical membership. */
static unsigned cr_bind(CrCatalog* c,CrConsumer* owner,CrHandle h,const InventorySlotHandle* member,const ExtraSlotEvidence* current,uint32_t logical_selector)
{
 CrRequest* r;InventoryMemberResult found;unsigned i;
 if(!cr_source(c))return CR_SOURCE;
 if(!(r=cr_resolve(c,h)))return CR_STALE;
 if(owner!=r->consumer||!owner->open||owner->generation!=r->consumer_generation)return CR_OWNER;
 if(r->closing||r->bound)return CR_CLOSED;
 if(r->borrowing)return CR_BUSY;
 if(logical_selector!=r->definition.selector||
    !cr_lookup_member(c,r,c->registry->thread,member,current,&found))return CR_MEMBER;
 for(i=0;i<IMR_CAPACITY;++i)
  if(c->requests[i].used&&c->requests[i].bound&&imr_handle_equal(c->requests[i].member,*member))return CR_DUPLICATE;
 r->member=*member;r->bound=1;return CR_OK;
}

/* A resident owning route supplies current evidence and its actual thread. */
static unsigned cr_draw_member(CrCatalog* c,CrConsumer* owner,CrHandle h,unsigned thread,
    const ExtraSlotEvidence* current,InventoryMemberResult* output)
{
 const CrRequest* r;
 if(!cr_source(c))return CR_SOURCE;
 if(!output)return CR_ARGUMENT;
 if(!(r=cr_resolve(c,h)))return CR_STALE;
 if(owner!=r->consumer||!owner->open||owner->generation!=r->consumer_generation)return CR_OWNER;
 if(r->closing)return CR_CLOSED;
 if(!r->bound||!cr_lookup_member(c,r,thread,&r->member,current,output))return CR_MEMBER;
 return CR_OK;
}
static unsigned cr_withdraw(CrCatalog* c,CrConsumer* owner){unsigned i;if(!c||!c->initialized||!owner||!owner->key||owner->catalog!=c)return CR_OWNER;
 owner->open=0;for(i=0;i<IMR_CAPACITY;++i)if(c->requests[i].used&&c->requests[i].consumer==owner)c->requests[i].closing=1;return CR_OK;}
static unsigned cr_collect(CrCatalog* c,CrHandle h){CrRequest* r=cr_resolve(c,h);
 if(!r)return CR_STALE;if(!r->closing||r->borrowing)return CR_BUSY;
 if(r->bound)return CR_BUSY;
 memset(r,0,sizeof *r);return CR_OK;}
/* Only metadata candidate matching. The framework must FIRST qualify native category,
 * resource/EntityInstance/full completion. This helper provides NO such authority. */
/* The one open claim of a position, whatever resource it currently names. */
static unsigned cr_position(CrCatalog* c,uint32_t selector,CrHandle* output){unsigned i,count=0;CrHandle h={0};
 if(!cr_source(c))return CR_SOURCE;if(!output)return CR_ARGUMENT;
 for(i=0;i<IMR_CAPACITY;++i){CrRequest* r=&c->requests[i];if(!r->used||r->closing||!r->consumer->open||r->consumer_generation!=r->consumer->generation||r->definition.selector!=selector)continue;
  ++count;h=(CrHandle){c->generation,r->consumer->key,r->serial,i};}
 if(!count)return CR_NONE;if(count!=1)return CR_AMBIGUOUS;*output=h;return CR_OK;}
static unsigned cr_destination(CrCatalog* c,uint32_t category,uint64_t exact_resource,CrHandle* output){unsigned i,count=0;CrHandle h={0};
 if(!cr_source(c))return CR_SOURCE;if(category!=1)return CR_CATEGORY;if(!output||!exact_resource)return CR_ARGUMENT;
 for(i=0;i<IMR_CAPACITY;++i){CrRequest* r=&c->requests[i];if(!r->used||r->closing||!r->consumer->open||r->consumer_generation!=r->consumer->generation||r->definition.resource!=exact_resource)continue;
  ++count;h=(CrHandle){c->generation,r->consumer->key,r->serial,i};}
 if(!count)return CR_NONE;if(count!=1)return CR_AMBIGUOUS;*output=h;return CR_OK;}
/* Called on the owner lane from the exact EMD_OK continuation. The ledger
 * stays available to the existing native successor path. */
static inline unsigned cr_retired_member(CrCatalog* c,unsigned thread,InventorySlotHandle member,
    const ExtraSlotState* state,const EmdLedger* ledger,const EmdReceipt* receipt)
{
 InventoryMembershipRegistry* reg;
 const InventoryRegistryEntry* entry;
 if(!cr_source(c))return CR_SOURCE;
 reg=c->registry;
 if(!reg||reg->retired||thread!=reg->thread||!state||!ledger||!receipt||!receipt->valid||
    !ledger->releases||ledger->consumed||ledger->uncertain||!emd_receipt_equal(&ledger->last,receipt)||
    member.index>=IMR_CAPACITY||member.session!=reg->session||member.incarnation!=reg->incarnation||
    member.owner!=reg->owner.binding.owner||receipt->session!=member.session||receipt->incarnation!=member.incarnation||
    receipt->owner!=member.owner||receipt->index!=member.index||receipt->serial!=member.serial||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED))return CR_MEMBER;
 entry=&reg->entries[member.index];
 if(entry->used||entry->serial!=member.serial||entry->state!=state||
    entry->selector!=receipt->selector||entry->registration!=receipt->registration||
    state->phase!=EXTRA_EMPTY||state->registration!=receipt->registration||
    state->evidence.member.entity!=receipt->member)return CR_MEMBER;
 for(unsigned i=0;i<IMR_CAPACITY;++i){
    CrRequest* r=&c->requests[i];
    if(!r->used||!r->bound||!imr_handle_equal(r->member,member))continue;
    r->bound=0;r->member=(InventorySlotHandle){0};return CR_OK;
 }
 return CR_NONE;
}

static CrUsage cr_usage(const CrCatalog* c){CrUsage usage={IMR_CAPACITY,0,0,0,0};unsigned i;
 if(c&&c->initialized)for(i=0;i<IMR_CAPACITY;++i)if(c->requests[i].used){++usage.occupied;usage.draining+=c->requests[i].closing!=0;usage.borrowing+=c->requests[i].borrowing!=0;usage.bound+=c->requests[i].bound!=0;}return usage;}
#endif
