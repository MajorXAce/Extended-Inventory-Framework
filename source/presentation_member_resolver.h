/* Pure presentation lookup policy. Adapter supplies coherent capture, OS thread, session readiness and monotonic time. No native calls or writes. Age bounds staleness; invalidation remains mandatory. */
#ifndef USS_PRESENTATION_MEMBER_RESOLVER_H
#define USS_PRESENTATION_MEMBER_RESOLVER_H
#include "extra_selection_entry.h"
enum {PMR_NATIVE=0,PMR_EXTRA=1,PMR_REFUSE=2};
typedef struct PresentationMemberQuery {
    uint32_t mode,owner,selected,held;
    unsigned thread;                       /* the calling thread, read by the adapter from the OS; compared with the ENTRY's immutable thread, not with a second caller value */
    unsigned session_ready;                /* adapter: the session is ACTIVE and not retired (dis_selection_ready equivalent, minus its own thread test) */
    uint64_t epoch,registration;
    uint64_t captured_tick,now_tick,max_age_ticks;   /* freshness of the SUPPLIED capture: the resolver cannot see time, so it is passed in */
} PresentationMemberQuery;
static inline unsigned presentation_member_resolve(const ExtraSlotState* registered,const ExtraSelectionEntry* request_entry,const ExtraSlotEvidence* current,
    const PresentationMemberQuery* query,uint32_t* output)
{
    if(!query)return PMR_REFUSE;
    if(query->mode!=EIF163_EXTRA_SELECTOR)return PMR_NATIVE;  /* every native mode and default is preserved */
    if(!registered||!request_entry||!current||!output||!query->session_ready||!query->thread||query->thread!=request_entry->thread||!query->epoch||
       request_entry->active||                                                                 /* an outstanding request is derived from the REAL entry, not a caller flag */
       query->now_tick<query->captured_tick||query->now_tick-query->captured_tick>query->max_age_ticks||
       !registered->active||registered->phase!=EXTRA_BOUND||registered->registration!=query->registration||
       current->owner.instance.session!=query->epoch||current->owner.binding.owner!=query->owner||
       query->selected!=EIF163_EXTRA_SELECTOR||binding_u32(current->owner.row+28)!=EIF163_EXTRA_SELECTOR||query->held!=current->member.entity||
       !extra_slot_current(registered,current))return PMR_REFUSE;
    *output=current->member.entity;
    return PMR_EXTRA;
}
#endif
