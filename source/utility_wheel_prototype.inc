/* One private wheel region. The adapter supplies a typed class-3 display
 * scalar for the configured resource. Native widgets and pointers stay with
 * the future presentation owner. All functions operate on the pair owner lane. */
typedef struct UtilityWheelRegion {
    uint64_t typed_name;
    unsigned sector;
} UtilityWheelRegion;

static struct {
    uint64_t next_open, open, epoch, incarnation, typed_name;
    uint32_t selector;
    unsigned confirming,opening,closing,presenter_failed;
} utility_wheel;

/* Presenter ownership: EIF owns this region, its presentation hook and withdrawal. A consumer chooses the trigger, the slot and the
 * typed label and passes them in by value (see utility_wheel_open). Presentation authority belongs to a native owner that registers this
 * presenter; with none registered the key opens nothing. open() receives the by-value region (typed label, sector) and
 * returns nonzero only if it really presents it. close() withdraws that presentation and is called before wheel storage ends.
 * The presenter reports confirm/cancel back through utility_wheel_confirm / utility_wheel_close. */
typedef struct UtilityWheelPresenter {
    int (*open)(uint64_t open,const UtilityWheelRegion* region);
    void (*close)(uint64_t open);
} UtilityWheelPresenter;
static const UtilityWheelPresenter* utility_wheel_presenter;
static const UtilityWheelPresenter* utility_wheel_active_presenter;

/* The activation owns the original presenter until it closes. Its open
 * callback borrows region only for the call. Close must handle cancellation
 * of a partial open and prevent any later publication of that activation. */
static void utility_wheel_release(uint64_t open)
{
    const UtilityWheelPresenter* presenter;
    volatile unsigned normal=0;

    if(!open||utility_wheel.open!=open)return;
    presenter=utility_wheel_active_presenter;
    utility_wheel_active_presenter=NULL;
    utility_wheel.open=0;
    utility_wheel.selector=0;
    utility_wheel.typed_name=0;
    if(!presenter)return;
    utility_wheel.closing=1;
    __try {
        presenter->close(open);
        normal=1;
    } __finally {
        utility_wheel.closing=0;
        if(!normal)utility_wheel.presenter_failed=1;
    }
}

static void utility_wheel_close(uint64_t open)
{
    if(pair_owner())utility_wheel_release(open);
}

/* The actor-close caller already established the owning thread. */
static void utility_wheel_withdraw(void)
{
#ifdef EIF_R776_HOST
    ewn_worker_withdraw();
#endif
    utility_wheel.epoch=0;
    utility_wheel.incarnation=0;
    utility_wheel_release(utility_wheel.open);
}

static int utility_wheel_owner_current(void)
{
    return pair_identity()&&utility_wheel.epoch==pair_selection.epoch&&
        utility_wheel.incarnation==cand_registry()->incarnation;
}

static uint64_t utility_wheel_begin(uint32_t selector,uint64_t resource,uint64_t typed_name)
{
    PairSelectionMember* member;

    if(!pair_identity()||utility_wheel.open||utility_wheel.confirming||
       utility_wheel.next_open==UINT64_MAX||!typed_name)return 0;
    member=pair_selector(selector);
    if(!member||member->pickup->runtime.platform.resource!=resource)return 0;
    if(!utility_wheel_owner_current())utility_wheel_withdraw();
    utility_wheel.epoch=pair_selection.epoch;
    utility_wheel.incarnation=cand_registry()->incarnation;
    utility_wheel.selector=selector;
    utility_wheel.typed_name=typed_name;
    utility_wheel.open=++utility_wheel.next_open;
    return utility_wheel.open;
}

static int utility_wheel_population(uint64_t open,UtilityWheelRegion* region)
{
    if(!region||!utility_wheel_owner_current()||!open||utility_wheel.open!=open)return 0;
    *region=(UtilityWheelRegion){utility_wheel.typed_name,0};
    return 1;
}

static enum PairDrawResult utility_wheel_confirm(uint64_t open,unsigned sector)
{
    uint32_t selector;
    enum PairDrawResult result=PAIR_DRAW_REFUSED;

    if(!utility_wheel_owner_current()||!open||utility_wheel.open!=open||sector!=0||
       utility_wheel.opening)
        return PAIR_DRAW_REFUSED;
    selector=utility_wheel.selector;
    utility_wheel.confirming=1;
    /* EIF-only (R750): the configured slot is resolved to its current member inside pair_wheel_draw.
     * No preference is stored; the Draw Utility binding is deferred to the USS consumer. */
    __try {
        utility_wheel_close(open);
        if(utility_wheel_owner_current())result=pair_wheel_draw(selector);
    } __finally { utility_wheel.confirming=0; }
    return result;
}

enum UtilityWheelOpenResult {WHEEL_OPEN_BUSY,WHEEL_OPEN_NO_PRESENTER,WHEEL_OPEN_REFUSED,WHEEL_OPEN_PRESENT_FAILED,WHEEL_OPEN_OPENED};

/* The consumer boundary: one by-value open intent (configured slot selector, its resource, a typed label). Resolution of the
 * slot's current member is repeated on confirm. Returns WHEEL_OPEN_OPENED only after the presenter really presented it. */
static enum UtilityWheelOpenResult utility_wheel_open(uint32_t selector,uint64_t resource,uint64_t typed_name,uint64_t* open_id)
{
    const UtilityWheelPresenter* presenter;
    UtilityWheelRegion region={0};
    volatile unsigned presented=0;
    uint64_t open;

    if(!pair_owner()||!pair_identity()||utility_wheel.open||utility_wheel.confirming||
       utility_wheel.opening||utility_wheel.closing||pair_selection.pending)return WHEEL_OPEN_BUSY;
    presenter=utility_wheel_presenter;
    if(utility_wheel.presenter_failed||!presenter||!presenter->open||!presenter->close)
        return WHEEL_OPEN_NO_PRESENTER;
    open=utility_wheel_begin(selector,resource,typed_name);
    if(!open)return WHEEL_OPEN_REFUSED;
    if(!utility_wheel_population(open,&region)){
        utility_wheel_release(open);
        return WHEEL_OPEN_PRESENT_FAILED;
    }
    utility_wheel_active_presenter=presenter;
    utility_wheel.opening=1;
    __try {
        presented=presenter->open(open,&region)&&utility_wheel.open==open&&utility_wheel_owner_current();
    } __finally {
        utility_wheel.opening=0;
        if(!presented)utility_wheel_release(open);
    }
    if(!presented)return WHEEL_OPEN_PRESENT_FAILED;
    if(open_id)*open_id=open;
    return WHEEL_OPEN_OPENED;
}
