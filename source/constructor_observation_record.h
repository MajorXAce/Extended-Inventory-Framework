/* Pure, finite recording policy. No game addresses, calls, reads or writes. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_RECORD_H
#define USS_CONSTRUCTOR_OBSERVATION_RECORD_H
#include <stdint.h>
#include <string.h>
enum { CTOR_MAX_ARMS=4,CTOR_RING_SLOTS=32,CTOR_MAX_LIVE=31 };
enum { CTOR_NONE,CTOR_COMPLETE,CTOR_INCOMPLETE,CTOR_CONTEXT_CHANGED,CTOR_EXPIRED,CTOR_CANCELLED };
typedef struct ConstructorIdentity {uint64_t epoch,controller;uint32_t actor,weapon,selector,thread;} ConstructorIdentity;
typedef struct ConstructorSnapshot {
    ConstructorIdentity identity;
    uint32_t valid,head,tail,count;
    unsigned char admission[8],prefix[CTOR_MAX_LIVE][16];
} ConstructorSnapshot;
typedef struct ConstructorRecording {
    ConstructorIdentity expected;
    uint64_t deadline,serial,token,caller,entered_at,returned_at;
    unsigned armed,busy,ready,arms,nested,outcome;
    ConstructorSnapshot before,after;
} ConstructorRecording;
static inline int constructor_identity_equal(const ConstructorIdentity* a,const ConstructorIdentity* b)
{return a->epoch==b->epoch && a->controller==b->controller && a->actor==b->actor && a->weapon==b->weapon && a->selector==b->selector && a->thread==b->thread;}
static inline int constructor_snapshot_valid(const ConstructorSnapshot* s,const ConstructorIdentity* expected)
{return s && s->valid==1 && constructor_identity_equal(&s->identity,expected) && s->head<32 && s->tail<32 && s->count<=31 && s->count==((s->tail+32-s->head)%32);}
static inline int constructor_record_arm(ConstructorRecording* s,const ConstructorIdentity* expected,uint64_t now,uint64_t duration)
{
    if(!s || !expected || s->armed || s->busy || s->ready || s->arms>=CTOR_MAX_ARMS || s->serial==UINT64_MAX ||
       !expected->epoch || !expected->controller || !expected->actor || expected->actor==UINT32_MAX ||
       !expected->weapon || expected->weapon==UINT32_MAX || !expected->thread ||
       (expected->selector!=3 && expected->selector!=EIF163_EXTRA_SELECTOR) || !duration || duration>15000 || now>UINT64_MAX-duration)return 0;
    s->expected=*expected;s->deadline=now+duration;s->armed=1;s->outcome=CTOR_NONE;s->nested=0;++s->arms;return 1;
}
/* Call identity is trusted argument/owner metadata from the future adapter, not a graph scan. */
static inline uint64_t constructor_record_begin(ConstructorRecording* s,const ConstructorIdentity* call,uint64_t now,const ConstructorSnapshot* before)
{
    if(!s || !call)return 0;
    if(s->busy){if(s->nested<UINT32_MAX)++s->nested;return 0;}
    if(!s->armed)return 0;
    if(now>=s->deadline){s->armed=0;s->outcome=CTOR_EXPIRED;return 0;}
    if(!constructor_identity_equal(call,&s->expected))return 0;
    s->armed=0;s->busy=1;s->token=++s->serial;
    memset(&s->before,0,sizeof(s->before));memset(&s->after,0,sizeof(s->after));
    if(before)s->before=*before;
    return s->token;
}
static inline int constructor_record_finish(ConstructorRecording* s,uint64_t token,const ConstructorIdentity* current,const ConstructorSnapshot* after)
{
    if(!s || !s->busy || !token || token!=s->token)return 0;
    if(after)s->after=*after;
    s->busy=0;s->ready=1;
    if(!current || !constructor_identity_equal(current,&s->expected))s->outcome=CTOR_CONTEXT_CHANGED;
    else if(!constructor_snapshot_valid(&s->before,&s->expected) || !constructor_snapshot_valid(&s->after,&s->expected))s->outcome=CTOR_INCOMPLETE;
    else s->outcome=CTOR_COMPLETE; /* Coherent observation, NOT successful native scope creation. */
    return 1;
}
static inline void constructor_record_cancel(ConstructorRecording* s)
{if(s){s->armed=0;s->busy=0;s->outcome=CTOR_CANCELLED;}}
static inline int constructor_record_ack(ConstructorRecording* s)
{if(!s || !s->ready || s->busy)return 0;s->ready=0;return 1;}
static inline int constructor_snapshot_has_scope(const ConstructorSnapshot* s,const ConstructorIdentity* expected)
{
    unsigned i;uint16_t type;uint32_t actor,weapon;
    if(!constructor_snapshot_valid(s,expected))return 0;
    for(i=0;i<s->count;++i){memcpy(&type,s->prefix[i],2);memcpy(&actor,s->prefix[i]+4,4);memcpy(&weapon,s->prefix[i]+8,4);
        if(type==6 && actor==expected->actor && weapon==expected->weapon)return 1;}
    return 0;
}
#endif
