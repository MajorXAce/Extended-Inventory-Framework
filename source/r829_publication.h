#ifndef EIF_R829_PUBLICATION_H
#define EIF_R829_PUBLICATION_H

/* Only observation metadata. A clean ticket has one normal, non-overlapping
 * original publisher call. Low bits count live publisher frames. */
#include <windows.h>
#include <stdint.h>

#define R829_PUB_STEP 65536LL
#define R829_PUB_ACTIVE 65535LL
typedef struct R829Publication {
    volatile LONG64 state, complete, root;
} R829Publication;

static inline LONG64 r829_pub_begin(R829Publication* p, uintptr_t root)
{
    if (root) (void)InterlockedCompareExchange64(&p->root,(LONG64)root,0);
    return InterlockedAdd64(&p->state,R829_PUB_STEP+1);
}

static inline void r829_pub_end(R829Publication* p, LONG64 entered, int returned)
{
    if (!entered) return;
    LONG64 exited = InterlockedAdd64(&p->state,R829_PUB_STEP-1);
    if (returned && (entered & R829_PUB_ACTIVE)==1 &&
        exited==entered+R829_PUB_STEP-1) {
        LONG64 prior = InterlockedCompareExchange64(&p->complete,0,0);
        while (prior<exited) {
            LONG64 old=InterlockedCompareExchange64(&p->complete,exited,prior);
            if (old==prior) break;
            prior=old;
        }
    }
}

static inline uint64_t r829_pub_snapshot(R829Publication* p, uintptr_t root)
{
    LONG64 state=InterlockedCompareExchange64(&p->state,0,0);
    if (!state || (state&R829_PUB_ACTIVE) ||
        InterlockedCompareExchange64(&p->root,0,0)!=(LONG64)root ||
        InterlockedCompareExchange64(&p->complete,0,0)!=state ||
        InterlockedCompareExchange64(&p->state,0,0)!=state) return 0;
    return (uint64_t)state/R829_PUB_STEP;
}

#endif
