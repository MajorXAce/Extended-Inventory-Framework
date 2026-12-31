/* R790 by-value observations of the native Equipment icon lookup and the class-3 binder. Names and roles are inferences from
 * R743-R789 and HF-RESEARCH-326, not official APIs. Nothing here is read back to make a decision, and no native row or
 * Equipment record pointer is kept after the call that supplied it.
 *
 * Two kinds of record, kept apart from the periodic counters:
 *   configured rows  one record per distinct private resource (at most EWN_CAP_ROWS, one per drawable position), written by the worker pass
 *                    that already prepares the rows (ewn_prepare_rows). It adds no lookup and no material query.
 *   stock control    one record for the first pair of stock Drop Item calls at 182BE14 (type lookup 508E90) and 182BE47 (class-3
 *                    setter 1450230). Both are the stock function's own calls, redirected through two relays that call the
 *                    original with the same operands and then return its result. The stock path is never called from here.
 * Everything unavailable stays zero and is named by the outcome text, never guessed. */
static void ewn_event(const char* line);   /* defined with the other receipts below */
#define EWN_CAP_STYLE UINT64_C(0x358512d85e35b47d)
enum {EWN_CAP_ROWS=EWN_DRAW_POSITIONS};   /* one record per drawable position: two by default, four in the private four-wedge build */

typedef struct EwnRowCapture {
    volatile LONG ready;
    uint32_t slot,selector,flags_read,class_nibble,lookup_attempted,lookup_found,icon_read,setter_ran,setter_flag,readback_read,material_evaluated,material_found;
    uint64_t resource,icon,setter_style,setter_icon,readback;
} EwnRowCapture;
static EwnRowCapture ewn_row_capture[EWN_CAP_ROWS];
static volatile LONG ewn_row_capture_used,ewn_row_capture_repeat,ewn_row_capture_overflow,ewn_flushed_row_capture[EWN_CAP_ROWS];

typedef struct EwnStockCapture {
    volatile LONG ready;
    uint32_t thread,found,icon_read,setter_flag,readback_read;
    uint64_t key,record_icon,setter_style,setter_icon,readback;
} EwnStockCapture;
static EwnStockCapture ewn_stock_capture;
static volatile LONG ewn_stock_claim,ewn_flushed_stock_capture,ewn_stock_lookups,ewn_stock_found,ewn_stock_nonzero,ewn_stock_setters;

/* Worker lane only (the update pass that prepares the private rows). The record is complete before it is published, so a reader on
 * the owner tick sees all of it or none of it. A resource already recorded only bumps a counter. */
static void ewn_capture_publish(const EwnRowCapture* capture)
{
    LONG used=ewn_row_capture_used;
    for(LONG i=0;i<used;++i)
        if(ewn_row_capture[i].resource==capture->resource){InterlockedIncrement(&ewn_row_capture_repeat);return;}
    if(used>=EWN_CAP_ROWS){InterlockedIncrement(&ewn_row_capture_overflow);return;}
    ewn_row_capture[used]=*capture;
    ewn_row_capture[used].ready=0;
    InterlockedExchange(&ewn_row_capture_used,used+1);
    InterlockedExchange(&ewn_row_capture[used].ready,1);
}

/* Stock Drop Item, first call: 182BE14 `call 508E90` with RCX = the member's type key. The original runs first with the same operand;
 * the +0x98 qword is then copied while the borrowed record is still valid. The stock code reads the same qword itself two instructions later. */
static const unsigned char* ewn_stock_lookup_relay(uint64_t key)
{
    const unsigned char* record=ewn_equipment_type(key);
    uint64_t icon=0;
    unsigned icon_read=0;
    InterlockedIncrement(&ewn_stock_lookups);
    if(record){
        InterlockedIncrement(&ewn_stock_found);
        icon_read=ewn_read(&icon,(uint64_t)(uintptr_t)record+0x98,8)!=0;
        if(icon_read&&icon)InterlockedIncrement(&ewn_stock_nonzero);
    }
    if(!InterlockedCompareExchange(&ewn_stock_claim,1,0)){
        ewn_stock_capture.thread=GetCurrentThreadId();
        ewn_stock_capture.key=key;
        ewn_stock_capture.found=record!=NULL;
        ewn_stock_capture.icon_read=icon_read;
        ewn_stock_capture.record_icon=icon;
    }
    return record;
}

/* Stock Drop Item, setter: 182BE47 `call 1450230` with RCX=row, RDX=style, R8=icon the stock code chose, R9D=flag. The original runs first
 * with the same operands. Only the pair observed by the lookup relay on this same thread is completed; the row +0x150 readback is one
 * guarded copy and the native material is not queried (the stock path never queries it). */
static void ewn_stock_bind_relay(void* row,uint64_t style,uint64_t icon,unsigned flag)
{
    const int observe=InterlockedCompareExchange(&ewn_stock_claim,1,1)==1&&ewn_stock_capture.thread==GetCurrentThreadId();
    InterlockedIncrement(&ewn_stock_setters);
    ewn_bind_item_row(row,style,icon,flag);
    if(observe){
        uint64_t readback=0;
        ewn_stock_capture.setter_style=style;
        ewn_stock_capture.setter_icon=icon;
        ewn_stock_capture.setter_flag=flag;
        ewn_stock_capture.readback_read=ewn_read(&readback,(uint64_t)(uintptr_t)row+0x150,8)!=0;
        ewn_stock_capture.readback=readback;
        InterlockedExchange(&ewn_stock_claim,2);
        InterlockedExchange(&ewn_stock_capture.ready,1);
    }
}

/* Text for the outcome classes the task needs kept apart. */
static const char* ewn_row_capture_outcome(const EwnRowCapture* c)
{
    if(!c->selector)return "no-offer";
    if(!c->lookup_attempted)return c->flags_read?"row-not-class3-lookup-not-attempted":"row-flags-unreadable-lookup-not-attempted";
    if(!c->lookup_found)return "record-absent";
    if(!c->icon_read)return "icon-read-failed";
    if(!c->icon)return "zero-icon-setter-not-run";
    if(!c->setter_ran)return "setter-not-run";
    if(!c->readback_read)return "readback-failed";
    if(c->readback!=c->icon)return "nonzero-icon-binder-readback-differs";
    if(!c->material_evaluated)return "readback-ok-material-unevaluated";
    return c->material_found?"nonzero-icon-accepted-material-found":"nonzero-icon-readback-ok-material-null";
}
static void ewn_capture_flush(void)
{
    char line[560];
    for(unsigned i=0;i<EWN_CAP_ROWS;++i){
        const EwnRowCapture* c=&ewn_row_capture[i];
        if(!ewn_log||!c->ready||InterlockedExchange(&ewn_flushed_row_capture[i],1))continue;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL ROWCAP slot=%u selector=%u resource=%016llx flags_read=%u class=%u lookup_attempted=%u found=%u icon_read=%u icon=%016llx setter_ran=%u style=%016llx setter_icon=%016llx flag=%u readback_read=%u readback=%016llx material_evaluated=%u material_found=%u outcome=%s",
            c->slot,c->selector,(unsigned long long)c->resource,c->flags_read,c->class_nibble,c->lookup_attempted,c->lookup_found,c->icon_read,(unsigned long long)c->icon,c->setter_ran,
            (unsigned long long)c->setter_style,(unsigned long long)c->setter_icon,c->setter_flag,c->readback_read,(unsigned long long)c->readback,c->material_evaluated,c->material_found,ewn_row_capture_outcome(c));
        ewn_event(line);
    }
    if(ewn_log&&ewn_stock_capture.ready&&!InterlockedExchange(&ewn_flushed_stock_capture,1)){
        const EwnStockCapture* s=&ewn_stock_capture;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL STOCKCAP thread=%u key=%016llx found=%u icon_read=%u record_icon=%016llx setter_style=%016llx setter_icon=%016llx setter_flag=%u setter_icon_is_record_icon=%u readback_read=%u readback=%016llx material=unavailable",
            s->thread,(unsigned long long)s->key,s->found,s->icon_read,(unsigned long long)s->record_icon,(unsigned long long)s->setter_style,(unsigned long long)s->setter_icon,s->setter_flag,
            s->icon_read&&s->setter_icon==s->record_icon,s->readback_read,(unsigned long long)s->readback);
        ewn_event(line);
    }
}
