/* Shared-registry member presentation. PRIVATE, NEW, uncalled. Compatibility path presentation_lifecycle.h (pl_*) is untouched.
 *
 * Model: ONE stable owner/session registry (InventoryMembershipRegistry + its domain) is OWNED BY THE SESSION and only BORROWED here. Each registered extra member gets ITS OWN resident
 * MemberPresentation: its own immutable full handle/registration, its own publication (prp) and its own ready/blocked/retired atomics. Withdrawing or retiring a member closes THAT member's
 * publication only. It never retires the registry, never touches a sibling's publication, and never removes or releases a registry entry: entry removal/unregister stays with the existing
 * receipt-qualified lifecycle (imr_remove / the 146 release), and this header adds no gameplay effect, no drain flag and no native call.
 * Whole-registry retirement is SESSION SHUTDOWN ONLY (mps_shutdown); after it every member refuses.
 *
 * Storage contract (borrowers): every MemberPresentation and the MemberPresentationSession are caller-supplied RESIDENT storage, zero-initialized, constructed ONCE by the owner thread BEFORE any reader
 * runs (mp_init, then mp_bind), never copied, reset, freed or reused after a reader may have seen them. A later registration of the same selector gets a NEW MemberPresentation object; a retired object
 * stays retired forever. The paired presenter owns a separate pair of successor banks. Only its CPR-counted readers borrow those banks, and only an inactive bank
 * can be reconstructed after the previously published generation closed and drained. The general immutable storage contract still applies outside that owner. Readers (mp_consume) take only atomics and frozen identity and read no state, registry entry or game memory; they may run on any thread.
 * No Silo/C4 or selector policy lives here: the selector is supplied by the consumer at mp_init and must be an extra selector. */
#ifndef EIF_MEMBER_PRESENTATION_H
#define EIF_MEMBER_PRESENTATION_H
#include "presentation_registry_publication.h"
typedef struct MemberPresentationSession {
 InventoryMembershipRegistry* registry;        /* borrowed; owned by the session */
 unsigned thread,bound;uint64_t epoch;uint32_t owner;
 _Atomic unsigned shutdown;                    /* session shutdown only */
} MemberPresentationSession;
typedef struct MemberPresentation {
 PresentationRegistryPublication publication;  /* this member's own publication */
 const MemberPresentationSession* session;InventorySlotHandle handle;
 unsigned thread,initialized,bound_once;uint32_t selector,owner;uint64_t epoch,registration;
 uint32_t registered_entity;                  /* full native member ID, frozen before counted admission */
 _Atomic unsigned ready,blocked,retired;
} MemberPresentation;
/* Owner thread, once, before readers: borrow the session's stable registry. Validates the registry's own thread/session/owner; allocates nothing and registers nothing. */
static inline int mps_bind(MemberPresentationSession* s,InventoryMembershipRegistry* registry,unsigned thread,uint64_t epoch)
{
 if(!s||s->bound||!registry||!thread||!epoch||registry->retired||registry->thread!=thread||registry->session!=epoch||!registry->incarnation||!registry->owner.binding.owner)return 0;
 s->registry=registry;s->thread=thread;s->epoch=epoch;s->owner=registry->owner.binding.owner;atomic_init(&s->shutdown,0);s->bound=1;return 1;
}
/* Session shutdown only (any member's publication is irrelevant after this: mp_consume refuses on the session flag). */
static inline int mps_shutdown(MemberPresentationSession* s,unsigned thread)
{
 if(!s||!s->bound||thread!=s->thread)return 0;
 atomic_store(&s->shutdown,1);return imr_retire(s->registry,thread);
}
/* Owner thread, once, on zero storage, before readers. selector is supplied by the consumer and must be a registrable extra selector: at least IMR_FIRST_EXTRA_SELECTOR and not UINT32_MAX (imr_register
 * refuses that value, so accepting it here would defer a certain refusal to a later mutation). Binds nothing. */
static inline int mp_init(MemberPresentation* m,const MemberPresentationSession* s,unsigned thread,uint32_t selector,uint64_t max_age)
{
 if(!m||!s||!s->bound||thread!=s->thread||selector<IMR_FIRST_EXTRA_SELECTOR||selector==UINT32_MAX||m->initialized||m->bound_once||atomic_load(&s->shutdown))return 0;
 memset(m,0,sizeof *m);m->session=s;m->thread=thread;m->selector=selector;m->epoch=s->epoch;
 atomic_init(&m->ready,0);atomic_init(&m->blocked,0);atomic_init(&m->retired,0);
 if(!prp_init(&m->publication,thread,max_age))return 0;
 m->initialized=1;return 1;
}
/* Owner thread, once: register this member in the SHARED registry through the existing prp/imr path. It poisons and invalidates only THIS member's own publication (it has no readers yet). */
static inline int mp_bind(MemberPresentation* m,ExtraSlotState* state,const ExtraSelectionEntry* transition,const ExtraSlotEvidence* current)
{
 if(!m||!m->initialized||m->bound_once||!current||GetCurrentThreadId()!=m->thread||atomic_load(&m->blocked)||atomic_load(&m->retired)||atomic_load(&m->session->shutdown))return 0;
 m->bound_once=1;   /* single attempt: a failed registration never recycles visible storage */
 if(!prp_registry_register(&m->publication,m->session->registry,m->thread,m->selector,state,transition,current,&m->handle))return 0;
 m->registration=state->registration;m->owner=current->owner.binding.owner;
 return m->owner==m->session->owner&&m->handle.session==m->epoch;
}
/* Owner thread. Closes THIS member's publication NOW: every consumer decision after it returns refuses. The member is NOT finished: the poison counter only moves forward, so a later mp_publish from a fresh
 * prp_sample publishes again. mp_retire and mp_guard are the permanent closes. No registry, entry, state or sibling is touched. */
static inline int mp_withdraw(MemberPresentation* m,unsigned thread)
{
 if(!m||!m->initialized||thread!=m->thread)return 0;
 atomic_store(&m->ready,0);prp_poison(&m->publication);return prp_invalidate(&m->publication,thread);
}
/* Any thread (a hook-side guard): this member only. PERMANENT: blocked is never cleared and mp_publish refuses forever. */
static inline void mp_guard(MemberPresentation* m){if(m){atomic_store(&m->blocked,1);atomic_store(&m->ready,0);prp_poison(&m->publication);}}
/* Owner thread: this member is finished. PERMANENT: its publication is closed, mp_publish refuses forever and the object stays retired; the registry entry is NOT removed here (that remains the receipt-qualified lifecycle). */
static inline int mp_retire(MemberPresentation* m,unsigned thread)
{
 if(!m||!m->initialized||thread!=m->thread)return 0;
 atomic_store(&m->retired,1);return mp_withdraw(m,thread);
}
/* Owner thread. native_admitted is a freshly established producer fact, as in pl_publish; it is not proved by this API. */
static inline int mp_publish(MemberPresentation* m,PrpSample before,const ExtraSlotEvidence* current,const PresentationMemberQuery* query,unsigned native_admitted)
{
 if(!m||!query||query->thread!=m->thread)return 0;
 atomic_store(&m->ready,0);
 if(!m->bound_once||!native_admitted||atomic_load(&m->blocked)||atomic_load(&m->retired)||atomic_load(&m->session->shutdown)||
    query->epoch!=m->epoch||query->registration!=m->registration||query->owner!=m->owner||query->mode!=m->selector||
    !prp_publish(&m->publication,before,m->session->registry,&m->handle,current,query)){(void)mp_withdraw(m,query->thread);return 0;}
 atomic_store(&m->ready,1);return 1;
}
/* Any thread. Zero-read. Refuses unless THIS member is ready and neither it nor the session is closed. */
static inline int mp_consume(const MemberPresentation* m,uint32_t mode,uint32_t owner,uint64_t now,uint32_t* output)
{
 if(!m||!m->session||!atomic_load(&m->ready)||atomic_load(&m->blocked)||atomic_load(&m->retired)||atomic_load(&m->session->shutdown)||mode!=m->selector)PRP_OBS_RET0(1);
 return prp_consume(&m->publication,mode,owner,now,m->epoch,m->registration,&m->handle,1,output);
}
#endif
