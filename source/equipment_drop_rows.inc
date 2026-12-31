/* Radial 069: two utility rows on the stock Drop wheel (mode 0).
 *
 * Stock builds eight row objects and uses four. While a utility consumer is bound,
 * the layout count becomes six, so native geometry, hit selection, dimming and
 * closing cover ordinals 4 and 5: Utility 1 and Utility 2, fixed in that order.
 * The owner thread publishes what each position holds; the wheel only reads that.
 * Stock's confirm ignores ordinals above 3. EIF adds the drop: it submits the stock
 * default drop action under a manual_drop scope, so the three drop hooks turn the
 * Support Weapon slot into this utility's own selector and release only it. The
 * Support Weapon wedge itself stays stock. */
enum { EWD_STOCK_ROWS=4, EWD_UTILITY_ROWS=2, EWD_ROWS=EWD_STOCK_ROWS+EWD_UTILITY_ROWS };
#define EWD_DEFAULT_PICTURE UINT64_C(0x94726d034bd1eb38)   /* stock drop icon; also the vacancy */

/* Read by the asm thunks. Declared in every profile because the asm always links. */
volatile LONG ewd_enabled;                                 /* rows exist at the next layout */
volatile uint16_t ewd_available;                           /* one byte per utility row */
uint64_t ewd_pictures[EWD_UTILITY_ROWS]={EWD_DEFAULT_PICTURE,EWD_DEFAULT_PICTURE};
static void (*ewd_layout_original)(void* wheel);
uintptr_t ewd_picture_original;
static void (*ewd_name_original)(void* widget,uint32_t key,uint32_t value);
extern void ewd_picture_thunk(void),ewd_name_thunk(void);
/* Six wedges put a divider at twelve o'clock. Turned back half a wedge, ordinal 0
 * (Support Weapon) is centred there, as the live game draws it. */
#define EWD_SIX_WEDGE_ANGLE (-30.0f)

/* The HUD writes the Drop wheel's title once, when it builds the wheel. While the six-wedge
 * wheel is offered, this widget alone gets EIF's own string; the stock string is not
 * changed, so anything else that reads it is unaffected. Without EIF's table, or with no
 * consumer, the stock title is put back. */
#define EWD_STOCK_TITLE 0x6989844cu   /* INVENTORY OPTIONS */
static void ewd_title(unsigned char* wheel,int ours)
{
    uint32_t kind=0,current=0;
    if(!ewn_read(&kind,(uintptr_t)(wheel+0xf50),sizeof kind)||((kind>>18)&15u)!=7||
       !ewn_read(&current,(uintptr_t)(wheel+0x1060),sizeof current))return;
    if(ours&&InterlockedCompareExchange(&eif_text_ready,0,0))ewn_title_original(wheel+0xf50,EIF_TEXT_DROP);
    else if(current==EIF_TEXT_DROP)ewn_title_original(wheel+0xf50,EWD_STOCK_TITLE);
}

/* Replaces the stock Drop setup's tail jump into layout (182CF33). The setup has just
 * set the angle to 0. Art, pictures, highlight and every pointer path read that one
 * angle, so setting it here turns them together. Count and angle are decided at once:
 * ewd_enabled can change on the game thread. */
static void ewd_layout_tail_thunk(unsigned char* wheel)
{
    if(*(const uint32_t*)(wheel+0x1ce0)==0){
        const int six=InterlockedCompareExchange(&ewd_enabled,0,0)!=0;
        if(six){
            *(uint32_t*)(wheel+0x1cd4)=EWD_ROWS;
            ewn_angle_original(wheel+0x488,EWD_SIX_WEDGE_ANGLE);
        }
        ewd_title(wheel,six);
    }
    ewd_layout_original(wheel);
}

static SRWLOCK ewd_lock=SRWLOCK_INIT;
static struct { uint64_t epoch; uint32_t selector[EWD_UTILITY_ROWS]; } ewd_view;
/* One confirmed row. Stock confirms on whichever HUD worker runs the wheel; only the
 * owner thread can read what is in a position, so it takes the request from there. */
static struct { uint32_t row; uint64_t epoch, posted; } ewd_wanted;   /* row 0 = none */
enum { EWD_REQUEST_MS=500 };

#ifdef EIF_ART_PROBE
#include "equipment_art_probe.inc"
#endif

static void ewd_clear(void)
{
    ewd_available=0;
    AcquireSRWLockExclusive(&ewd_lock);
    memset(&ewd_view,0,sizeof ewd_view);
    memset(&ewd_wanted,0,sizeof ewd_wanted);
    ReleaseSRWLockExclusive(&ewd_lock);
}

/* The owner is gone or paused. An already open wheel dims both rows on its next update. */
static void ewd_close(void)
{
    InterlockedExchange(&ewd_enabled,0);
    ewd_clear();
}

#if defined(EIF_SPLIT_PROVIDER)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
#if defined(EIF_MANUAL_DROP)&&defined(EIF_R765_HOST)
enum { EWD_DROP_ACTION=0x5f };   /* stock's default drop for an item that is not the held support weapon */
int mdn_linked(void);            /* the ported drop hooks are all installed */
static const unsigned char* (*ewd_action_record)(const uintptr_t* descriptor);
static void (*ewd_submit)(void* unused,uint32_t actor,uint32_t action,float argument);
static void (*ewd_notify)(void* target,uint32_t actor,uint32_t action,float argument);

/* An item whose type overrides the drop action is not dropped, as in the held drop.
 * Unreadable counts as overridden. */
static int ewd_default_drop(uint32_t entity)
{
    const uintptr_t* descriptor=ewn_label_entity(entity);
    if(!descriptor)return 0;
    const unsigned char* record=ewd_action_record(descriptor);
    uint32_t override=0;
    return !record||(ewn_read(&override,(uintptr_t)(record+0xbc),sizeof override)&&!override);
}
#endif

/* The member in a position. Owner thread only. With the drop linked, a row is offered
 * only for an item a confirm would act on; without the hooks it must never be tried,
 * because stock would then drop the Support Weapon slot instead. */
static PairSelectionMember* ewd_position_member(EifSplitTicket ticket,uint32_t row,
                                                ExtraPlatformCapture* capture)
{
    const uint32_t selector=split_provider_uss_selector(ticket,row+1);
    PairSelectionMember* member=selector?pair_selector(selector):NULL;
    if(!member||!member->pickup||
       !pex_capture(member,cand_registry()->owner.binding.owner,capture))return NULL;
#if defined(EIF_MANUAL_DROP)&&defined(EIF_R765_HOST)
    if(!mdn_linked()||psh_departures[member-pair_selection.members].used||
       !ewd_default_drop(capture->evidence.member.entity))return NULL;
#endif
    return member;
}

/* Drop the item that is in the position now. Every refusal leaves it where it is. */
static void ewd_confirm(uint32_t row)
{
#if defined(EIF_MANUAL_DROP)&&defined(EIF_R765_HOST)
    static unsigned reported;
    EifSplitTicket ticket={0};
    ExtraPlatformCapture capture={0};
    ManualDropScope scope={0};
    PairSelectionMember* member=NULL;
    uint32_t selector=0;
    const char* outcome="off the owner lane or no owner";
    if(split_provider_resolve_uss(&ticket)==EIF_SPLIT_OK&&pair_owner()&&pair_identity()&&
       !pex_invocation&&!manual_drop_scope){
        outcome="no droppable item";
        member=ewd_position_member(ticket,row,&capture);
    }
    if(member){
        const ManualDropFrame frame={
            .manager=(void*)(uintptr_t)capture.evidence.owner.binding.manager,
            .row=capture.inventory.row_address,.owner=capture.inventory.avatar,
            .selected=member->pickup->selector};
        selector=frame.selected;
        outcome="refused before the action";
        manual_drop_scope=&scope;
        __try{
            if(manual_drop_capture(&frame,&member,&scope.subject,&capture)){
                ewd_submit(NULL,frame.owner,EWD_DROP_ACTION,1.0f);
                /* Stock tells the other players after submitting. That notice names no item, so
                 * their copy of this character would drop the Support Weapon. With teammate
                 * replication it goes only when playing alone, never in a lobby; the released item
                 * is reported by its own slot number. */
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
                const int tell=eif_pair_actor.session.role==HF_SESSION_SOLO;
#else
                const int tell=eif_pair_actor.session.role!=HF_SESSION_JOINER;
#endif
                if(scope.release_returned&&tell)
                    ewd_notify((void*)(intptr_t)-2,frame.owner,EWD_DROP_ACTION,1.0f);
                outcome=scope.release_returned?"released":
                        scope.funnel_entered?"refused at release":"action did not reach the funnel";
            }
        }__finally{manual_drop_scope=NULL;}
    }
    if(reported<16&&ewn_log){
        char line[160];
        ++reported;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL DROP utility=%u selector=%u %s",
                    row+1,selector,outcome);
        ewn_log(ewn_log_user,line);
    }
#else
    (void)row;
#endif
}

/* Any thread: the stock Drop wheel confirmed one of the utility rows. */
static void ewd_action(const unsigned char* wheel,uint32_t ordinal)
{
    uint32_t mode=UINT32_MAX;
    if(ordinal<EWD_STOCK_ROWS||ordinal>=EWD_ROWS||
       !ewn_read(&mode,(uintptr_t)(wheel+0x1ce0),4)||mode!=0||
       !InterlockedCompareExchange(&ewd_enabled,0,0))return;
    AcquireSRWLockExclusive(&ewd_lock);
    ewd_wanted.row=ordinal-EWD_STOCK_ROWS+1;
    ewd_wanted.epoch=ewd_view.epoch;
    ewd_wanted.posted=GetTickCount64();
    ReleaseSRWLockExclusive(&ewd_lock);
}

/* Owner thread, beside the Equipment wheel's own confirm. A request is used once
 * and expires, so a stalled owner never drops something later. */
static void ewd_take_request(void)
{
    uint32_t row=0;
    if(!pair_owner())return;
    AcquireSRWLockExclusive(&ewd_lock);
    if(ewd_wanted.row&&ewd_wanted.epoch==pair_selection.epoch&&
       GetTickCount64()-ewd_wanted.posted<=EWD_REQUEST_MS)row=ewd_wanted.row;
    memset(&ewd_wanted,0,sizeof ewd_wanted);
    ReleaseSRWLockExclusive(&ewd_lock);
    if(row)ewd_confirm(row-1);
}

/* Owner thread, once per owner observation. */
static void ewd_publish(void)
{
    EifSplitTicket ticket={0};
    uint32_t selector[EWD_UTILITY_ROWS]={0};
    uint64_t picture[EWD_UTILITY_ROWS]={EWD_DEFAULT_PICTURE,EWD_DEFAULT_PICTURE};
    uint16_t available=0;
#ifdef EIF_ART_ITEMS
    uint64_t resource[EWD_UTILITY_ROWS]={0};
#endif
    if(split_provider_resolve_uss(&ticket)!=EIF_SPLIT_OK){ewd_close();return;}
    if(pair_owner()&&pair_identity()){
        for(unsigned i=0;i<EWD_UTILITY_ROWS;++i){
            ExtraPlatformCapture cap={0};
            PairSelectionMember* member=ewd_position_member(ticket,i,&cap);
            if(!member)continue;
            EwnRowCapture capture={0};
            uint64_t icon=0;
            if(ewn_resolve_row_icon(member->pickup->runtime.platform.resource,&icon,&capture))picture[i]=icon;
#ifdef EIF_ART_ITEMS
            resource[i]=member->pickup->runtime.platform.resource;
#endif
            selector[i]=member->pickup->selector;
            available|=(uint16_t)(1u<<(8*i));
        }
    }
#ifdef EIF_ART_ITEMS
    for(unsigned i=0;i<EWD_UTILITY_ROWS;++i)picture[i]=ewa_item_picture(resource[i],picture[i]);
#elif defined(EIF_ART_PROBE)
    if(InterlockedCompareExchange(&ewa_ready,0,0))for(unsigned i=0;i<EWD_UTILITY_ROWS;++i)
        picture[i]=ewa_icons[2*InterlockedCompareExchange(&ewa_set,0,0)+i];
#endif
    AcquireSRWLockExclusive(&ewd_lock);
    ewd_view.epoch=pair_selection.epoch;
    memcpy(ewd_view.selector,selector,sizeof selector);
    ReleaseSRWLockExclusive(&ewd_lock);
    memcpy(ewd_pictures,picture,sizeof picture);
    ewd_available=available;
    InterlockedExchange(&ewd_enabled,1);
}
#endif

/* The item name in a position, read the same way the Equipment wheel reads a hover:
 * under the member's presenter lease, and only for this session. 0 when unknown. */
static uint32_t ewd_position_name(uint32_t row)
{
    uint32_t selector=0,name=0;
    uint64_t epoch=0;
    AcquireSRWLockShared(&ewd_lock);
    selector=ewd_view.selector[row];
    epoch=ewd_view.epoch;
    ReleaseSRWLockShared(&ewd_lock);
    if(!selector||!InterlockedCompareExchange(&pair_selection.ready,0,0)||epoch!=pair_selection.epoch||
       InterlockedCompareExchange(&pair_selection.blocked,0,0))return 0;
    for(unsigned i=0;i<IMR_CAPACITY;++i){
        PairSelectionMember* member=&pair_selection.members[i];
        if(member->presentation.selector!=selector)continue;
        CurrentPresenterReaders* readers=PAIR_READERS(member);
        CurrentPresenterRead read={0};
        if(!cpr_enter(readers,&read))return 0;
        __try{
            const MemberPresentation* bank=read.lifecycle;
            if(bank&&bank->selector==selector&&bank->epoch==epoch&&bank->registered_entity&&
               bank->registered_entity!=UINT32_MAX&&!atomic_load(&bank->blocked)&&
               !atomic_load(&bank->retired)&&cpr_current(readers,&read)){
                name=ewn_drop_name(bank->registered_entity);
                if(!cpr_current(readers,&read))name=0;
            }
        }__finally{cpr_leave(readers,&read);}
        break;
    }
    return name;
}

/* Replaces the stock name-parameter CALL at 182AC40. Stock already chose the
 * DROP #ITEM template and has no name for ordinals above 3. */
void ewd_name(void* widget,uint32_t key,uint32_t value,unsigned char* wheel)
{
    uint32_t mode=UINT32_MAX,ordinal=UINT32_MAX;
    if(ewn_read(&mode,(uintptr_t)(wheel+0x1ce0),4)&&mode==0&&
       ewn_read(&ordinal,(uintptr_t)(wheel+0x1cd8),4)&&
       ordinal>=EWD_STOCK_ROWS&&ordinal<EWD_ROWS)
        value=ewd_position_name(ordinal-EWD_STOCK_ROWS);
    ewd_name_original(widget,key,value);
}

static void ewd_link_image(uintptr_t image)
{
    ewd_layout_original=(void(*)(void*))(image+0x182baf0);
    ewd_picture_original=image+0x1450230;
    ewd_name_original=(void(*)(void*,uint32_t,uint32_t))(image+0x1441c20);
#if defined(EIF_MANUAL_DROP)&&defined(EIF_R765_HOST)&&defined(EIF_SPLIT_PROVIDER)&&defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
    ewd_action_record=(const unsigned char*(*)(const uintptr_t*))(image+0x5092b0);
    ewd_submit=(void(*)(void*,uint32_t,uint32_t,float))(image+0xb6e350);
    ewd_notify=(void(*)(void*,uint32_t,uint32_t,float))(image+0xbe0d60);
#endif
}
