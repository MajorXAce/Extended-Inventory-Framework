/* OFFLINE HUD history-fallback resolver. No descriptor/native calls or effects.
 * frame.mode is saved HISTORY+C at this site, not active native mode5. */
#ifndef EIF_HISTORY_DISPLAY_RESOLVER_H
#define EIF_HISTORY_DISPLAY_RESOLVER_H
#include "history_publication.h"
#include "presentation_call_frame.h"
enum {HPD_NATIVE=0,HPD_EXTRA=1,HPD_REFUSE=2};
static inline unsigned hpd_resolve(const HistoryPublication* publication,const PcwFrame* frame,
 uintptr_t expected_return,uint32_t owner,uint64_t session,unsigned ready,uint64_t now_ms,
 HistoryScalarRead read,void* user,HistoryPublishedRef* output)
{
 HistoryPublishedRef result={0};
 if(!frame||!output)return HPD_REFUSE;
 if(frame->return_address!=expected_return||frame->owner!=owner||frame->mode<IMR_FIRST_EXTRA_SELECTOR)return HPD_NATIVE;
 if(frame->mode>UINT32_MAX||ihp_consume(publication,owner,session,ready,IH_WEAPON,IH_DISPLAY,now_ms,read,user,&result)!=IMR_MEMBER||result.selector!=frame->mode)return HPD_REFUSE;
 *output=result;return HPD_EXTRA;
}
static inline int hpd_same(const HistoryPublishedRef* a,const HistoryPublishedRef* b)
{return a&&b&&a->selector==b->selector&&a->member==b->member&&a->registration==b->registration&&a->incarnation==b->incarnation&&a->serial==b->serial&&a->index==b->index&&a->extra==b->extra;}
#endif
