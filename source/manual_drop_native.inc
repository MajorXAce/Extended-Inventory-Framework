/* Native binding of the utility row drop (stock default action 5F). Names and roles are inferences from R741-R771, not
 * official APIs. Included after pair_expenditure.inc, which defines the bodies (manual_drop_*) when EIF_R765_HOST is set.
 *
 * Three sites, all-or-none (fixed_jmp_install.h). Each passes straight through unless the owner thread is inside a row drop:
 *   call    10A2402 A95F30  the default event-zero funnel call: raw selector 3 becomes the row item's selector inside the scope.
 *   splices 9AE787 (je after cmp ebp,3) releases that item instead of the Support Weapon; A95FE9 (jne after the saved-selection
 *           compare) takes the native no-survivor exit when the release was refused.
 * The Support Weapon wedge, its availability and its confirm are stock: EIF patches none of them. */
#if defined(EIF_MANUAL_DROP)&&defined(EIF_R765_HOST)
#include "fixed_jmp_install.h"
#include "fixed_jmp_hooks.h"
#include "manual_drop_site_pins.h"

enum {MDN_FUNNEL=0,MDN_KINDS};
enum {MDN_LINES=12};
typedef struct MdnState {uint64_t rax,rcx,rdx,r8,r9,r10,r11,rbx;unsigned char xmm[6][16];} MdnState;

uintptr_t mdn_original[MDN_KINDS];
extern void mdn_funnel_thunk(void);
extern void fji_stub_d(void),fji_stub_e(void);
extern uint64_t fji_cont_d_fall,fji_cont_d_taken,fji_alt_d,fji_alt2_d,fji_cont_e_fall,fji_cont_e_taken,fji_alt_e;

static uintptr_t mdn_game;static Fji mdn_sites;static void (*mdn_log)(void*,const char*);static void* mdn_log_user;
static volatile LONG mdn_calls[MDN_KINDS],mdn_faults,mdn_unwound,mdn_funnel_edits,mdn_funnel_skips,
    mdn_drop_extra,mdn_drop_cancel,mdn_drop_stock,mdn_surv_forced,mdn_lines;
static volatile LONG mdn_ev_drop;static uint32_t mdn_ev_drop_selected,mdn_ev_drop_owner;

static int mdn_read(void* out,uint64_t from,size_t n)
{
    __try{memcpy(out,(const void*)(uintptr_t)from,n);return 1;}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&mdn_faults);return 0;}
}

/* --- call wrapper --- */
static unsigned mdn_funnel_pre(MdnState* st)
{
    ManualDropScope* scope=manual_drop_scope;
    if(!scope)return 0;
    if(scope->funnel_entered||(uint32_t)st->rcx!=scope->subject.frame.owner||(uint32_t)st->rdx!=3||(uint32_t)st->r8){InterlockedIncrement(&mdn_funnel_skips);return 1;}
    scope->funnel_entered=1;scope->funnel_running=1;
    st->rdx=scope->subject.frame.selected;InterlockedIncrement(&mdn_funnel_edits);   /* raw slot 3 never reaches the funnel for an admitted extra */
    return 0;
}
unsigned mdn_pre(unsigned kind,MdnState* st,void* token,const uint64_t* stack)
{
    (void)token;(void)stack;
    if(kind!=MDN_FUNNEL)return 0;
    InterlockedIncrement(&mdn_calls[kind]);
    return mdn_funnel_pre(st);
}
#if defined(EIF_HOST1_PUBLICATION_FIX) && EIF_HOST1_PUBLICATION_FIX
void h14_publish_survivor(uint32_t actor,uint32_t departed);
#endif
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
void eif_send_drop(uint32_t actor,uint32_t selector);
#endif
void mdn_post(unsigned kind,const MdnState* st,void* token,const uint64_t* stack)
{
    (void)st;(void)token;(void)stack;
    if(kind==MDN_FUNNEL&&manual_drop_scope){
        ManualDropScope* scope=manual_drop_scope;
        scope->funnel_running=0;
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
        /* The drop wheel calls the funnel with publish 0, so the game announces nothing: send it once, and
         * before the survivor's draw. */
        if(scope->release_returned&&pair_session_current())
            eif_send_drop(scope->subject.frame.owner,scope->subject.frame.selected);
#endif
#if defined(EIF_HOST1_PUBLICATION_FIX) && EIF_HOST1_PUBLICATION_FIX
        if(scope->release_returned&&pair_session_current())
            h14_publish_survivor(scope->subject.frame.owner,scope->subject.entity);
#endif
    }
}
EXCEPTION_DISPOSITION mdn_unwind_handler(EXCEPTION_RECORD* record,void* establisher,CONTEXT* context,void* dispatcher)
{
    (void)establisher;(void)context;(void)dispatcher;
    if(record->ExceptionFlags&(EXCEPTION_UNWINDING|EXCEPTION_EXIT_UNWIND)){InterlockedIncrement(&mdn_unwound);manual_drop_scope=NULL;}
    return ExceptionContinueSearch;
}

/* --- splice hooks (run on a copy of the saved state; see fixed_jmp_hooks.h) --- */
static unsigned mdn_hook_drop(FjiState* s)     /* 9AE787: RSI manager, RBX owner, EBP selector, RDI resolved row; ZF is cmp ebp,3 */
{
    ManualDropFrame frame={0};enum ManualDropRoute route;
    frame.manager=(void*)(uintptr_t)s->rsi;frame.row=s->rdi;frame.owner=(uint32_t)s->rbx;frame.selected=(uint32_t)s->rbp;
    route=manual_drop_application(&frame,(EraReleaseFn)(mdn_game+0x9a8840));
    if(route==MANUAL_DROP_EXTRA){InterlockedIncrement(&mdn_drop_extra);if(!mdn_ev_drop){mdn_ev_drop_selected=frame.selected;mdn_ev_drop_owner=frame.owner;InterlockedExchange(&mdn_ev_drop,1);}return 1;}
    if(route==MANUAL_DROP_CANCEL){InterlockedIncrement(&mdn_drop_cancel);return 2;}
    InterlockedIncrement(&mdn_drop_stock);return 0;
}
#ifdef EIF_EMPTY_SLOT_RETURN
static void err_compare(uint32_t,uint32_t,uint32_t); /* empty_slot_return.inc */
#endif
static unsigned mdn_hook_survivor(FjiState* s) /* A95FE9: RBX owner, R15D requested selector; ZF is saved selection vs requested */
{
#ifdef EIF_EMPTY_SLOT_RETURN
    err_compare((uint32_t)s->rbx,(uint32_t)s->r15,(uint32_t)s->rbp);
#endif
    if(manual_drop_survivor_allowed((uint32_t)s->rbx,(uint32_t)s->r15))return 0;
    InterlockedIncrement(&mdn_surv_forced);return 1;                      /* alternate cell A96078: the native no-survivor exit */
}

/* --- startup --- */
static FjiSite mdn_plan_sites[MDN_SITE_COUNT];static FjiPin mdn_plan_context[MDN_CONTEXT_COUNT];
int mdn_startup(uintptr_t image,size_t size,void* (*alloc)(uintptr_t,size_t),void (*log)(void*,const char*),void* user,FjiReadCode read_original)
{
    static const struct {uint32_t rva,len,entry;} rows[MDN_SITE_COUNT]=MDN_SITE_ROWS;
    static const FjiPin context[MDN_CONTEXT_COUNT]=MDN_CONTEXT;
    const unsigned char* expected[MDN_SITE_COUNT]={mdn_site_funnel,mdn_site_drop,mdn_site_survivor};
    void* const targets[MDN_SITE_COUNT]={(void*)mdn_funnel_thunk,(void*)fji_stub_d,(void*)fji_stub_e};
    FjiPlan plan;unsigned status,i;char line[240];
    mdn_original[MDN_FUNNEL]=image+0xa95f30;                              /* published before any site changes */
    mdn_game=image;mdn_log=log;mdn_log_user=user;
    for(i=0;i<MDN_SITE_COUNT;++i)
        mdn_plan_sites[i]=(FjiSite){rows[i].rva,rows[i].len,expected[i],targets[i],(unsigned char)(i?0xe9:0xe8)};
    memcpy(mdn_plan_context,context,sizeof context);
    /* Continuations, from the image's own layout. */
    fji_cont_d_fall=image+0x9ae78d;fji_cont_d_taken=image+0x9ae828;fji_alt_d=image+0x9ae865;fji_alt2_d=image+0x9ae871;
    fji_cont_e_fall=image+0xa95fef;fji_cont_e_taken=image+0xa96078;fji_alt_e=image+0xa96078;
    fji_policy[FJI_SITE_D]=mdn_hook_drop;fji_policy[FJI_SITE_E]=mdn_hook_survivor;
    plan=(FjiPlan){mdn_plan_sites,MDN_SITE_COUNT,mdn_plan_context,MDN_CONTEXT_COUNT,read_original};   /* R778: the loader's pre-hook view admits its own hook jump at an entry pin */
    status=fji_install(&mdn_sites,image,size,&plan,alloc);
    if(log){_snprintf_s(line,sizeof line,_TRUNCATE,"MANUALDROP SITES status=%u why=%u site=%u written=%u of=%u",status,mdn_sites.why,mdn_sites.site,mdn_sites.written,(unsigned)MDN_SITE_COUNT);log(user,line);}
    if(log&&status==FJI_REFUSED&&mdn_sites.why==FJI_WHY_CONTEXT&&mdn_sites.site<MDN_CONTEXT_COUNT){   /* R778: name the live bytes of the refusing pin so a remaining mismatch is a fact, not a guess */
        unsigned char live[16]={0};unsigned k,n;const FjiPin* c=&context[mdn_sites.site];n=_snprintf_s(line,sizeof line,_TRUNCATE,"MANUALDROP CONTEXT pin=%u rva=%x entry=%u live=",mdn_sites.site,c->rva,c->entry);
        if(c->len<=16&&mdn_read(live,image+c->rva,c->len)){for(k=0;k<c->len&&n+3<sizeof line;++k)n+=_snprintf_s(line+n,sizeof line-n,_TRUNCATE,"%02x",live[k]);log(user,line);}
    }
    return !(mdn_sites.pause.count||mdn_sites.pause.release_failure||status==FJI_UNCERTAIN);
}
int mdn_linked(void){return mdn_sites.status==FJI_APPLIED && !mdn_sites.pause.count && !mdn_sites.pause.release_failure;}
static void mdn_emit(const char* line){if(mdn_log&&InterlockedIncrement(&mdn_lines)<=MDN_LINES)mdn_log(mdn_log_user,line);}
void mdn_flush(void)
{
    static LONG reported;
    char line[240];
    LONG calls;
    if(!mdn_log)return;
    if(mdn_ev_drop==1){mdn_ev_drop=2;_snprintf_s(line,sizeof line,_TRUNCATE,"MANUALDROP DROP selected=%u owner=%u",mdn_ev_drop_selected,mdn_ev_drop_owner);mdn_emit(line);}
    /* A native Drop call is a better witness than idle ticks. */
    calls=InterlockedCompareExchange(&mdn_calls[MDN_FUNNEL],0,0);
    if(calls!=reported){
        reported=calls;
        _snprintf_s(line,sizeof line,_TRUNCATE,"MANUALDROP counts funnel=%ld edits=%ld fskips=%ld drop=%ld/%ld/%ld surv=%ld faults=%ld unwound=%ld",
            calls,mdn_funnel_edits,mdn_funnel_skips,mdn_drop_extra,mdn_drop_cancel,mdn_drop_stock,mdn_surv_forced,mdn_faults,mdn_unwound);
        mdn_emit(line);
    }
}
#endif
