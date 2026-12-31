/* R829 one-shot diagnostic. Rows are copied from the owning native frame.
 * The actor side never borrows the private wheel. */
#include "r829_publication.h"
enum { R829_ACTOR=1,R829_UPDATE_RETURN,R829_SELECT_END,R829_CONFIRM_END,
       R829_CANCEL_END,R829_TAKEOVER,R829_RELEASE,R829_DIRECT_CLOSE };
/* R832: actor and update samples are a ring of the newest rows. Terminal rows
 * have their own slots, so samples cannot push out the click. A few actor rows
 * are still taken after the first terminal event, for correlation. */
enum { R829_ROWS=512,R829_RESERVED=32,R829_SAMPLES=R829_ROWS-R829_RESERVED,
       R829_TAIL=8,R829_LIMIT_MS=10000 };
/* click= on terminal rows. NONE: not inside an admitted update. CLEAN: the
 * completed publication was the same before the native UPDATE and at the END. */
enum { R832_NONE=0,R832_CLEAN,R832_NO_ENTRY,R832_CHANGED,R832_NO_EXIT };
typedef struct R829Row {
    uint64_t activation,generation,publication,root,parent,child;
    LONG64 order_begin,order_end;
    uint32_t kind,thread,actor,index,select_bits,root_select,detail,sector,eligible,click;
} R829Row;
static R829Publication r829_publication;
typedef struct R829PublisherFrame { LONG64 ticket; int canonical; } R829PublisherFrame;
static SRWLOCK r829_lock=SRWLOCK_INIT;
static volatile LONG r829_on,r829_lost,r829_claimed,r829_inflight;
static volatile LONG64 r829_order;
static uint64_t r829_started,r829_activation;
static unsigned r829_count,r829_printed,r832_terminals,r832_tail;
/* One admitted update's sample. Only its own thread uses it. */
static struct { R829Row entry; uint64_t publication; uint32_t thread,state; int decided; } r832_click;
static R829Row r829_rows[R829_ROWS];

static void r829_publisher_enter(uintptr_t root,R829PublisherFrame* frame)
{
    uintptr_t current=0;
    if(!ewn_read(&current,ewn_select_input_cell,sizeof current)||current!=root)
        current=0;
    frame->ticket=r829_pub_begin(&r829_publication,current);
    frame->canonical=current&&
        InterlockedCompareExchange64(&r829_publication.root,0,0)==(LONG64)current;
}

static void r829_publisher_leave(R829PublisherFrame* frame,int normal)
{
    LONG64 ticket=frame->ticket;
    if(!ticket)return;
    frame->ticket=0;
    r829_pub_end(&r829_publication,ticket,normal&&frame->canonical);
}

EXCEPTION_DISPOSITION r829_publisher_unwind(EXCEPTION_RECORD* record,void* establisher,
                                             CONTEXT* context,void* dispatcher)
{
    (void)context;(void)dispatcher;
    if(record->ExceptionFlags&(EXCEPTION_UNWINDING|EXCEPTION_EXIT_UNWIND))
        r829_publisher_leave((R829PublisherFrame*)((unsigned char*)establisher+0x100),0);
    return ExceptionContinueSearch;
}

static void r829_begin(uint64_t activation)
{
    if(!activation||InterlockedCompareExchange(&r829_claimed,1,0))return;
    r829_started=GetTickCount64();
    r829_activation=activation;
    InterlockedExchange(&r829_on,1);
    InterlockedExchange(&r829_claimed,2);
}

static void r829_stop(void){InterlockedExchange(&r829_on,0);}

static int r829_enter(void)
{
    InterlockedIncrement(&r829_inflight);
    if(InterlockedCompareExchange(&r829_on,0,0))return 1;
    InterlockedDecrement(&r829_inflight);
    return 0;
}

static void r829_record(R829Row row)
{
    row.order_end=InterlockedIncrement64(&r829_order);
    const int terminal=row.kind>=R829_SELECT_END;
    /* The lock covers only this array. A terminal row waits for it. */
    if(terminal)AcquireSRWLockExclusive(&r829_lock);
    else if(!TryAcquireSRWLockExclusive(&r829_lock)){
        InterlockedIncrement(&r829_lost);
        return;
    }
    row.thread=GetCurrentThreadId();
    if(!terminal){
        r829_rows[r829_count++%R829_SAMPLES]=row;
        if(row.kind==R829_ACTOR&&r832_tail&&!--r832_tail)r829_stop();
    }else if(r832_terminals<R829_RESERVED)
        r829_rows[R829_SAMPLES+r832_terminals++]=row;
    else InterlockedIncrement(&r829_lost);
    ReleaseSRWLockExclusive(&r829_lock);
}

/* The first terminal event starts the short actor tail instead of stopping. */
static void r829_terminal(void)
{
    AcquireSRWLockExclusive(&r829_lock);
    if(!r832_tail&&InterlockedCompareExchange(&r829_on,0,0))r832_tail=R829_TAIL;
    ReleaseSRWLockExclusive(&r829_lock);
}

static void r829_input(R829Row* row)
{
    uintptr_t actor_root=0,current=0;
    uint32_t lanes=0;
    Reader reader={0};
    row->index=UINT32_MAX;
    row->select_bits=UINT32_MAX;
    row->root_select=UINT32_MAX;
    if(!ewn_read(&current,ewn_select_input_cell,sizeof current)||!current)return;
    row->root=current;
    uint64_t publication=r829_pub_snapshot(&r829_publication,current);
    if(!publication)return;
    unsigned char select=0;
    if(ewn_read(&select,current+0x328+10*32,sizeof select))row->root_select=select;
    reader.api=cand_api;
    reader.slot=-1;
    if(ewn_read(&actor_root,ewn_game+0x3326d20,sizeof actor_root)&&actor_root&&
       ewn_read(&lanes,actor_root+0x70,sizeof lanes)&&
       lookup(&reader,actor_root+0xf8,row->actor,&row->index)&&row->index<lanes){
        uintptr_t value=actor_root+(uintptr_t)row->index*0xa7aec+0x47c+10*32;
        (void)ewn_read(&row->select_bits,value,sizeof row->select_bits);
    }else row->index=UINT32_MAX;
    if(ewn_read(&current,ewn_select_input_cell,sizeof current)&&current==row->root&&
       r829_pub_snapshot(&r829_publication,current)==publication)
        row->publication=publication;
}

static void r829_actor(uintptr_t actor_frame)
{
    R829Row row={.sector=UINT32_MAX,.eligible=UINT32_MAX};
    uintptr_t game=0;
    if(!r829_enter())return;
    __try{
        row.order_begin=InterlockedIncrement64(&r829_order);
        if(!actor_frame||!ewn_read(&row.actor,actor_frame+0x2c,sizeof row.actor)||
           !ewn_read(&game,ewn_game+0x346d538,sizeof game)||!game){
            InterlockedIncrement(&r829_lost);
            __leave;
        }
        row.kind=R829_ACTOR;
        row.parent=game+0x24e340;
        r829_input(&row);
        r829_record(row);
    }__finally{
        if(AbnormalTermination())InterlockedIncrement(&r829_lost);
        InterlockedDecrement(&r829_inflight);
    }
}

/* Before the native UPDATE that may accept Select. Values here are the ones
 * that update is about to read; native consumes Select inside it. */
static void r832_update_enter(uint64_t activation,uint32_t actor)
{
    r832_click.thread=0;
    if(!r829_enter())return;
    __try{
        if(activation&&activation==r829_activation){
            R829Row row={.actor=actor,.index=UINT32_MAX,.select_bits=UINT32_MAX,
                         .root_select=UINT32_MAX,.activation=activation};
            row.order_begin=InterlockedIncrement64(&r829_order);
            r829_input(&row);
            r832_click.entry=row;
            r832_click.publication=0;
            r832_click.state=R832_NO_ENTRY;
            r832_click.decided=0;
            r832_click.thread=GetCurrentThreadId();
        }
    }__finally{
        InterlockedDecrement(&r829_inflight);
    }
}

static void r832_update_leave(void){r832_click.thread=0;}

/* Copies the sample into a terminal row. The publication is kept only when
 * no tracked publisher entered or returned since the sample. */
static void r832_attach(R829Row* row)
{
    if(r832_click.thread!=GetCurrentThreadId()||r832_click.entry.activation!=row->activation)return;
    const R829Row* entry=&r832_click.entry;
    if(!r832_click.decided){
        uintptr_t root=0;
        r832_click.decided=1;
        if(entry->publication){
            const uint64_t now=ewn_read(&root,ewn_select_input_cell,sizeof root)&&root==entry->root
                ?r829_pub_snapshot(&r829_publication,root):0;
            r832_click.state=!now?R832_NO_EXIT:now!=entry->publication?R832_CHANGED:R832_CLEAN;
            if(r832_click.state==R832_CLEAN)r832_click.publication=now;
        }
    }
    row->order_begin=entry->order_begin;
    row->publication=r832_click.publication;
    row->root=entry->root;
    row->actor=entry->actor;
    row->index=entry->index;
    row->select_bits=entry->select_bits;
    row->root_select=entry->root_select;
    row->click=r832_click.state;
}

static void r829_worker(unsigned kind,uint64_t activation,uint64_t generation,
                        uintptr_t parent,uintptr_t child,uint32_t actor,uint32_t detail)
{
    if(!r829_enter())return;
    __try {
        if(activation!=r829_activation)__leave;
        R829Row row={.activation=activation,.generation=generation,.parent=parent,.child=child,
                     .kind=kind,.actor=actor,.index=UINT32_MAX,.select_bits=UINT32_MAX,.root_select=UINT32_MAX,.detail=detail,
                     .sector=UINT32_MAX,.eligible=UINT32_MAX};
        row.order_begin=InterlockedIncrement64(&r829_order);
        if(kind==R829_UPDATE_RETURN){
            r829_input(&row);
            if(detail&&child&&ewn_read(&row.sector,child+0x1cd8,sizeof row.sector)&&row.sector<8){
                unsigned char available=0;
                if(ewn_read(&available,child+0x1cc8+row.sector,sizeof available))
                    row.eligible=available!=0;
            }
        }
        if(kind>=R829_SELECT_END)r832_attach(&row);
        r829_record(row);
    }__finally{
        if(AbnormalTermination())InterlockedIncrement(&r829_lost);
        InterlockedDecrement(&r829_inflight);
    }
}

static void r829_flush(void)
{
    if(InterlockedCompareExchange(&r829_claimed,0,0)!=2||r829_printed)return;
    if(GetTickCount64()-r829_started<R829_LIMIT_MS&&InterlockedCompareExchange(&r829_on,0,0))return;
    r829_stop();
    if(InterlockedCompareExchange(&r829_inflight,0,0))return;
    if(!TryAcquireSRWLockExclusive(&r829_lock))return;
    const unsigned samples=r829_count<R829_SAMPLES?r829_count:R829_SAMPLES;
    const unsigned overwritten=r829_count-samples,terminals=r832_terminals;
    const unsigned count=samples+terminals;
    r829_printed=1;
    ReleaseSRWLockExclusive(&r829_lock);
    for(unsigned i=0;i<count;++i){
        const R829Row* row=&r829_rows[i<samples?(overwritten+i)%R829_SAMPLES:R829_SAMPLES+i-samples];
        char line[400];
        _snprintf_s(line,sizeof line,_TRUNCATE,
            "EQUIPWHEEL ADMISSION ordinal=%u bracket=%lld/%lld kind=%u tid=%u activation=%llu generation=%llu pub=%llu root=%llx parent=%llx child=%llx actor=%x lane=%u select_bits=%08x root_select=%u detail=%u sector=%u eligible=%u click=%u",
            i,row->order_begin,row->order_end,row->kind,row->thread,row->activation,row->generation,row->publication,row->root,
            row->parent,row->child,row->actor,row->index,row->select_bits,row->root_select,row->detail,row->sector,row->eligible,row->click);
        ewn_log(ewn_log_user,line);
    }
    char seal[160];
    _snprintf_s(seal,sizeof seal,_TRUNCATE,"EQUIPWHEEL ADMISSION_SEAL rows=%u lost=%ld timeout=%u overwritten=%u terminal=%u",
        count,InterlockedCompareExchange(&r829_lost,0,0),
        (unsigned)(GetTickCount64()-r829_started>=R829_LIMIT_MS),overwritten,terminals);
    ewn_log(ewn_log_user,seal);
}
