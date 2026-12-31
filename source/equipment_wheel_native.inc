/* R762 native binding of the R761 equipment-wheel sibling. Names and roles are inferences from R741-R761, not official APIs.
 *
 * Eight existing direct CALLs are redirected (all or none) to five wrappers:
 *   setup   12E9FD3 -> 144C2C0  state-4 constructor, parent traversal after the last stock sibling. BEFORE it we build W with the stock
 *                               mode-2 constructor 18298F0 and attach it to P with 144C5C0, so the original traversal sees W.
 *   release 12EA8BA -> 144DD70  fixed class release of C+17620. AFTER it we release W (same class release, before P's release).
 *   wins    12EC00F/05C/099/0D3 -> 182D0B0  first END of each stock-winner arm. BEFORE it we withdraw W's activation.
 *   update  12EC104 -> 1825F40  after stock priorities, select Equipment or enter the original fallback arm.
 *   action  182D1DB -> 182BFB0  END's action dispatch. If the receiver is W the original is SKIPPED and the activation is confirmed.
 * Owner C is r15 at setup and r14 at the others (same base: C+19318 and C+17620 are used by both). Parent P is rcx/r12 at setup.
 * W is a static, 16-byte aligned block in this DLL with the stock sibling size 0x1CF8; stock siblings are embedded in C, so the class
 * release does not free the object memory. Native END is only ever issued on W by this file (the other 15 END callers use fixed
 * members of other owners), so no END entry/exit wrapper is installed. */
#ifdef EIF_EQUIPMENT_WHEEL
#if !defined(EIF_R776_HOST)
#error R779 requires the reviewed R776 split and its HOST scope
#endif
#include "equipment_site_install.h"

enum {EWN_SETUP=0,EWN_RELEASE,EWN_WINS,EWN_UPDATE,EWN_ACTION,EWN_PUBLISH,EWN_ACTOR_PASS,EWN_KINDS};
enum {EWN_SITE_SETUP=0,EWN_SITE_RELEASE,EWN_SITE_WINS0,EWN_SITE_WINS1,EWN_SITE_WINS2,EWN_SITE_WINS3,EWN_SITE_UPDATE,EWN_SITE_ACTION};
enum {EWN_KEY_UP=0,EWN_KEY_DOWN=1,EWN_KEY_LOST=2};
enum {EWN_INTENT_MAX_AGE_MS=1500,EWN_LINES=6};   /* R788: only the periodic counts use this cap; first-event lines go through ewn_event and never compete with it */
/* State and pad layout written by the wrapper (see equipment_wheel_native.asm). */
typedef struct EwnState {uint64_t rax,rcx,rdx,r8,r9,r10,r11,rbx;unsigned char xmm[6][16];} EwnState;
typedef struct EwnCallee {uint64_t rbp,rsi,rdi,r12,r13,r14,r15;} EwnCallee;
#define EWN_CALLEE(st) ((const EwnCallee*)((const unsigned char*)(st)+0x160))

uintptr_t ewn_original[EWN_KINDS];
extern void ewn_setup_thunk(void);
extern void ewn_release_thunk(void);
extern void ewn_wins_thunk(void);
extern void ewn_update_thunk(void);
extern void ewn_label_thunk(void);
extern void ewn_active_nav_thunk(void);
extern void ewn_active_pointer_thunk(void);
extern void ewn_backdrop_thunk(void);
extern void r829_publish_thunk(void);
extern void r829_actor_thunk(void);
extern void ewn_native_select_only(void* child);
extern void ewn_action_thunk(void);

typedef struct EwnNative {
    void (*construct)(void*,uint64_t,uint32_t,uint32_t,uint64_t);   /* 18298F0 rcx=W rdx=placement r8d=0x258 r9d=mode [rsp+20h]=flag */
    void (*attach)(void*,void*);                                    /* 144C5C0 rcx=P rdx=W */
    void (*release)(void*);                                         /* 144DD70 rcx=W */
    void (*open)(void*);                                            /* 182CF40 rcx=W */
    void (*update)(void*,float,uint32_t,uint32_t);                  /* 182A550 rcx=W xmm1=dt r8d=input r9d=axis */
    void (*end)(void*,uint32_t);                                    /* 182D0B0 rcx=W dl=cancel */
} EwnNative;
static EwnNative ewn_native;
static uintptr_t ewn_game;
static size_t ewn_game_size;
static uint64_t (*ewn_bind_original)(void*,uint64_t,unsigned);
static void (*ewn_setup_original)(void*,unsigned);
static void (*ewn_angle_original)(void*,float);
static void (*ewn_title_original)(void*,uint32_t);
static void (*ewn_visibility_original)(void*,unsigned);
static __declspec(thread) const EwnPresentation* ewn_setup_presentation;
unsigned ewn_definition_count,ewn_definition_layout_seen; /* consumed by the native layout tail on the worker lane */
static uintptr_t (*ewn_widget_material)(void*);
static const unsigned char* (*ewn_equipment_type)(uint64_t resource);
static void* (*ewn_label_original)(void* result,uint32_t stock_key);
static const uintptr_t* (*ewn_label_entity)(uint32_t entity);
static const unsigned char* (*ewn_label_component)(uintptr_t descriptor);
static void (*ewn_label_fallback)(uint32_t entity,uint32_t* seed);
static void (*ewn_label_template)(void* widget,uint32_t key);
static void (*ewn_label_parameter)(void* widget,uint32_t key,uint32_t value);
static void (*ewn_label_refresh)(void* widget);
static void (*ewn_active_select)(void* child)=ewn_native_select_only;
static void (*ewn_bind_item_row)(void* row,uint64_t style,uint64_t icon,unsigned flag);

/* Change only the original mode-2 resource operands for the private child.
 * The stock material setters that follow still run in their original order. */
static const struct EwnWheelResource {
    unsigned offset;
    uint64_t stock_key, private_key;
} ewn_wheel_resources[]={
    {0x488,UINT64_C(0xaa25349fce5d3eb3),UINT64_C(0x87fafa265a2aac61)},
    {0x890,UINT64_C(0x9c16bf1bb2d8de88),UINT64_C(0xc84e3639280d2d48)},
    {0x5e0,UINT64_C(0xb90233362aed21cc),UINT64_C(0x4332813686a3ebbb)}
};
uintptr_t ewn_private_donor,ewn_layout_original,ewn_direct_open_fade_child;
static __declspec(thread) uintptr_t ewn_direct_setup_child;
uintptr_t ewn_active_route_child; /* exact synchronous native UPDATE receiver */
uintptr_t ewn_select_input_cell,ewn_select_tail,ewn_fade_original;
static void (*ewn_title_place)(void*,uint64_t);
static const float *ewn_title_half,*ewn_title_gap;
static void (*ewn_alpha_original)(void*,float);   /* stock widget opacity setter */
volatile LONG ewn_backdrop_zeroed;   /* R821 receipt only */

static void (*ewn_log)(void*,const char*);
static void* ewn_log_user;
extern void ewn_donor_layout_thunk(void);
static EquipmentWheelSibling ewn_storage;     /* stable, aligned (child is _Alignas(16)); zero until a state-4 setup */

static uint64_t ewn_bind_resource(void* widget,uint64_t key,unsigned flag)
{
    for(unsigned i=0;i<sizeof ewn_wheel_resources/sizeof ewn_wheel_resources[0];++i){
        const struct EwnWheelResource* part=&ewn_wheel_resources[i];
        if(key==part->stock_key&&(widget==ewn_storage.child+part->offset||
           (ewn_direct_setup_child&&(uintptr_t)widget==ewn_direct_setup_child+part->offset))){
            key=ewn_setup_presentation?ewn_setup_presentation->material[i]:part->private_key;
            break;
        }
    }
    return ewn_bind_original(widget,key,flag);
}

static void ewn_bind_angle(void* widget,float degrees)
{
    if(ewn_setup_presentation&&(widget==ewn_storage.child+0x488||
       (ewn_direct_setup_child&&(uintptr_t)widget==ewn_direct_setup_child+0x488)))
        degrees=ewn_setup_presentation->angle;
    ewn_angle_original(widget,degrees);
}

typedef struct EwnEventSetup {volatile LONG ready;uint64_t owner,parent,context,placement,w,link,value;uint32_t constructed,enrolled,count,mode,phase;} EwnEventSetup;
typedef struct EwnEventOpen {volatile LONG ready;uint64_t activation;uint32_t selector,phase_pre,phase_post,thread,owner_thread,result;} EwnEventOpen;
typedef struct EwnEventConfirm {volatile LONG ready;uint64_t activation;uint32_t selected,phase,thread;} EwnEventConfirm;
/* R788 diagnostics only: by-value facts about the FIRST taken F6 offer, written by the worker pass and logged once.
 * Nothing here is read back to make a decision. row[i] = selector_present | class3_read_ok<<1 | value_nonzero<<2 | row_class<<4. */
typedef struct EwnEventDiag {volatile LONG ready;uint32_t key,offer_bits,owner_ok,next_ok,admitted,opened,phase_open,mode_count_read,mode,count,mat_bits,mat_evaluated,row[EWN_DRAW_POSITIONS],enabled,prepared,
    activation_after,open_after,phase_after;} EwnEventDiag;
_Static_assert(sizeof(((EwnEventDiag*)0)->row)/sizeof(uint32_t)==EWN_DRAW_POSITIONS,"diagnostic row capacity");
static EwnEventDiag ewn_ev_diag;static volatile LONG ewn_diag_claimed,ewn_flushed_diag;
static EwnEventSetup ewn_ev_setup;static EwnEventOpen ewn_ev_open;static EwnEventConfirm ewn_ev_confirm;
static volatile LONG ewn_ev_lane_ready;static uint32_t ewn_lane_update_thread,ewn_lane_owner_thread;
static volatile LONG ewn_calls[EWN_KINDS],ewn_setup_shape,ewn_setup_stale,ewn_setup_done,ewn_release_owner_mismatch,ewn_release_done,
    ewn_wins_withdrawn,ewn_update_not_enrolled,ewn_update_other_lane,ewn_update_ran,ewn_intents_offered,ewn_intents_taken,ewn_intents_stale,
    ewn_intents_dropped,ewn_open_ok,ewn_open_refused,ewn_confirm_native,ewn_cancel_key_lost,ewn_action_stock,ewn_action_w,ewn_unwound,ewn_faults;
static Ewi ewn_sites;static void (*ewn_log)(void*,const char*);static void* ewn_log_user;
static volatile LONG ewn_flushed_setup,ewn_flushed_open,ewn_flushed_confirm,ewn_flushed_lane,ewn_lines;
#ifndef EIF_R776_HOST
static __declspec(thread) uint64_t ewn_end_activation;   /* set only around this file's own END(W,0); the action wrapper reads it */

#endif
#ifdef EIF_R776_HOST
#if !defined(EIF_R761_HOST)
#error R776 needs the authored native owner execution scope
#endif
typedef struct EwnOwner {uint64_t epoch, incarnation,presentation;unsigned queue_names;} EwnOwner;
static volatile LONG64 ewn_offer_generation;
#endif

/* --- consumer boundary: one by-value intent mailbox and the key phase. The consumer owns the key, slot and label; EIF owns the rest. --- */
static struct {
    volatile LONG ready;
    unsigned phase_bound;
    EquipmentWheelDefinition d;
    uint64_t tick;
#ifdef EIF_R776_HOST
    EwnOwner owner;
#endif
} ewn_intent;
static volatile LONG ewn_key_state;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
typedef enum EwnInputStage {
    EWN_INPUT_BACKGROUND,EWN_INPUT_EDGE,EWN_INPUT_OWNER,EWN_INPUT_MEMBER,
    EWN_INPUT_OFFER,EWN_INPUT_OFFER_REFUSED,EWN_INPUT_STALE,EWN_INPUT_TAKE,
    EWN_INPUT_TAKE_OWNER,EWN_INPUT_REGISTER,EWN_INPUT_ENROLL,EWN_INPUT_OPEN,
    EWN_INPUT_READBACK,EWN_INPUT_PARENT,EWN_INPUT_END,EWN_INPUT_STAGES
} EwnInputStage;

static void ewn_input_trace(EwnInputStage stage,uint64_t press,unsigned key,uint32_t selector,
                            uint64_t resource,uint64_t activation,uintptr_t receiver)
{
    static volatile LONG quotas[EWN_INPUT_STAGES];
    LONG count=InterlockedCompareExchange(&quotas[stage],0,0);
    if(count>=8||InterlockedCompareExchange(&quotas[stage],count+1,count)!=count)return;
    cand_log("EQUIPWHEEL F6 stage=%u press=%llu key=%u selector=%u resource=%016llx activation=%llu receiver=%llx",
             (unsigned)stage,(unsigned long long)press,key,selector,(unsigned long long)resource,
             (unsigned long long)activation,(unsigned long long)receiver);
}
static void ewn_input_owner_poll_refused(void)
{
    ewn_input_trace(EWN_INPUT_OWNER,0,1,0,0,0,0);
}
#endif
static int ewn_offer_input(const EquipmentWheelDefinition* d,unsigned phase_bound)   /* owner lane; refuses while an earlier offer is still waiting */
{
    if(!d||InterlockedCompareExchange(&ewn_intent.ready,0,0))return 0;
#ifdef EIF_R776_HOST
    if(!pair_identity())return 0;
    ewn_intent.owner=(EwnOwner){pair_selection.epoch,cand_registry()->incarnation,
        (uint64_t)InterlockedCompareExchange64(&ewn_offer_generation,0,0),
#ifdef EIF_SPLIT_PROVIDER
        eif_pair_actor.frames.policy==&split_provider_positions
#else
        0
#endif
    };
    if(!ewn_intent.owner.presentation)return 0;
#endif
    ewn_intent.d=*d;ewn_intent.tick=GetTickCount64();
    ewn_intent.phase_bound=phase_bound;
    if(phase_bound)InterlockedExchange(&ewn_key_state,EWN_KEY_DOWN);
    InterlockedExchange(&ewn_intent.ready,1);
    InterlockedIncrement(&ewn_intents_offered);
    return 1;
}
static int ewn_offer(const EquipmentWheelDefinition* d)
{
    return ewn_offer_input(d,0);
}
#ifdef EIF_R776_HOST
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
static void ewn_direct_apply_title(unsigned char* widget,uint32_t title);
#endif
static void ewn_revoke_confirm(void);
static void ewn_mode_withdraw(uint64_t generation, uint64_t activation);
#endif
static void ewn_key(LONG state)
{
    InterlockedExchange(&ewn_key_state,state);
#ifdef EIF_R776_HOST
    if(state==EWN_KEY_LOST){
        ewn_mode_withdraw(0,0);
        ewn_revoke_confirm();
    }
#endif
}
static const EquipmentWheelDefinition* ewn_take_intent(EquipmentWheelDefinition* out
#ifdef EIF_R776_HOST
    ,EwnOwner* owner
#endif
)
{
    if(InterlockedCompareExchange(&ewn_intent.ready,1,1)!=1)return NULL;
    if(ewn_intent.phase_bound&&InterlockedCompareExchange(&ewn_key_state,0,0)!=EWN_KEY_DOWN){
        InterlockedExchange(&ewn_intent.ready,0);
        return NULL;
    }
    *out=ewn_intent.d;
#ifdef EIF_R776_HOST
    *owner=ewn_intent.owner;
#endif
    if(GetTickCount64()-ewn_intent.tick>EWN_INTENT_MAX_AGE_MS){
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(out->direct_mode3)ewn_input_trace(EWN_INPUT_STALE,out->revision,(unsigned)InterlockedCompareExchange(&ewn_key_state,0,0),
                                               out->entries[0].selector,out->entries[0].resource,0,0);
#endif
        InterlockedIncrement(&ewn_intents_stale);InterlockedExchange(&ewn_intent.ready,0);return NULL;
    }
    InterlockedExchange(&ewn_intent.ready,0);
    InterlockedIncrement(&ewn_intents_taken);
    return out;
}
/* --- guarded by-value reads of stock memory --- */
static int ewn_read(void* out,uint64_t from,size_t n)
{
    __try{memcpy(out,(const void*)(uintptr_t)from,n);return 1;}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&ewn_faults);return 0;}
}

/* The stock mode-2 OPEN already includes native setup when state+AC21C
 * equals 3. For the other case issue that same setup with W,2 before OPEN.
 * The per-open scope also covers the native OPEN's own setup branch. */
static int ewn_open_definition(EquipmentWheelSibling* sibling,const EquipmentWheelDefinition* definition)
{
    unsigned char* w=sibling->child;
    const EwnPresentation* p=&definition->presentation;
    uint64_t game_state=0;
    uint32_t state_mode=0,title_kind=0,title_readback=0,physical=0;
    volatile unsigned opened=0,layout_seen=0;
    if(ewn_setup_presentation||!ewn_valid_presentation(p)||!w[EQUIPMENT_WHEEL_PHASE]||
       !ewn_read(&physical,(uintptr_t)(w+0x1ce0),4)||physical!=EQUIPMENT_WHEEL_MODE||
       !ewn_read(&title_kind,(uintptr_t)(w+0xf50),4)||((title_kind>>18)&15u)!=7||
       !ewn_read(&game_state,ewn_game+0x3326340,8)||!game_state||
       !ewn_read(&state_mode,game_state+0xac21c,4))return 0;
    ewn_setup_presentation=p;
    ewn_definition_count=p->count;
    ewn_definition_layout_seen=0;
    __try{
        ewn_title_original(w+0xf50,p->title);
        if(!ewn_read(&title_readback,(uintptr_t)(w+0x1060),4)||title_readback!=p->title)__leave;
        if(state_mode!=3)ewn_setup_original(w,EQUIPMENT_WHEEL_MODE);
        opened=sibling->ops->open(w,(UtilityWheelRegion){p->title,0});
        layout_seen=ewn_definition_layout_seen;
    }__finally{
        ewn_setup_presentation=NULL;
        ewn_definition_count=0;
        ewn_definition_layout_seen=0;
    }
    if(opened&&!layout_seen){sibling->ops->end(w,1);return 0;}
    return opened!=0;
}

#include "equipment_row_capture.inc"

/* --- ops table for the R761 call-site bodies --- */
static void ewn_op_construct(void* w,uint64_t placement,unsigned bytes,unsigned mode,unsigned flag){ewn_native.construct(w,placement,bytes,mode,flag);}
static void ewn_op_attach(void* parent,void* w){ewn_native.attach(parent,w);}
static void ewn_op_traverse(void* parent){(void)parent;}   /* the wrapped original 144C2C0 runs right after this body */
static void ewn_op_release(void* w){ewn_native.release(w);}
static int ewn_op_open(void* w,UtilityWheelRegion region)
{
    (void)region;                                           /* typed label is not consumed natively in this first test */
    if(!((unsigned char*)w)[EQUIPMENT_WHEEL_PHASE])return 0; /* 182CF40 acts only when the pending byte (+1CD0) is nonzero */
    ewn_native.open(w);
    return ((unsigned char*)w)[EQUIPMENT_WHEEL_PHASE]==0;   /* the native OPEN publishes phase 0 */
}
static void ewn_op_update(void* w,float seconds,unsigned input,unsigned axis){ewn_native.update(w,seconds,input,axis);}
static void ewn_op_end(void* w,unsigned cancel){ewn_native.end(w,cancel);}
static const EquipmentWheelOps ewn_ops={ewn_op_construct,ewn_op_attach,ewn_op_traverse,ewn_op_release,ewn_op_open,ewn_op_update,ewn_op_end};

#ifdef EIF_R776_HOST
#include "r829_observer.inc"
#include "equipment_wheel_worker.inc"

/* "Equip #ITEM" from EIF's own table; without it, stock "#ITEM" (604b0d25 reads "DROP #ITEM"). */
static uint32_t ewn_selected_template(void)
{
    return InterlockedCompareExchange(&eif_text_ready,0,0)?EIF_TEXT_EQUIP:0x3f1181b1u;
}
static const uint32_t ewn_unselected_template=0x16934a62;

static uint32_t ewn_drop_name_field(uint32_t entity,unsigned offset)
{
    const uintptr_t* descriptor=ewn_label_entity(entity);
    if(!descriptor)return 0;
    const unsigned char* names=ewn_label_component(*descriptor);
    uint32_t key=0;
    if(names)memcpy(&key,names+offset,sizeof key);
    return key;
}

static uint32_t ewn_drop_name(uint32_t entity)
{
    uint32_t key=ewn_drop_name_field(entity,0x10);
    if(!key){
        key=ewn_drop_name_field(entity,8);
        ewn_label_fallback(entity,&key);
    }
    return key?key:0xb452766a;
}

/* Stock puts the title above the label: y = label height x label scale x 0.5 + 10
 * (game.dll+182AC8D), then 14476A0 moves the title. Stock does this before EIF
 * swaps the label text, so it is repeated after each EIF refresh. */
static void ewn_label_settle(unsigned char* child)
{
    float height=0,scale=0,half=0,gap=0;
    uint32_t kind=0;
    ewn_label_refresh(child+0xc98);
    if(!ewn_read(&kind,(uintptr_t)(child+0xf50),sizeof kind)||((kind>>18)&15u)!=7||
       !ewn_read(&height,(uintptr_t)(child+0xcb8),sizeof height)||
       !ewn_read(&scale,(uintptr_t)(child+0xca8),sizeof scale)||
       !ewn_read(&half,(uintptr_t)ewn_title_half,sizeof half)||
       !ewn_read(&gap,(uintptr_t)ewn_title_gap,sizeof gap))return;
    const float position[2]={0.0f,height*scale*half+gap};
    uint64_t packed;
    if(!(position[1]>-10000.0f&&position[1]<10000.0f))return;   /* also refuses NaN */
    memcpy(&packed,position,sizeof packed);
    ewn_title_place(child+0xf50,packed);
}

#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
static void ewn_direct_apply_title(unsigned char* widget,uint32_t title)
{
    uint32_t kind=0,applied=0;
    if(!ewn_read(&kind,(uintptr_t)widget,sizeof kind)||((kind>>18)&15u)!=7)return;
    __try{
        ewn_title_original(widget,title);
        if(!ewn_read(&applied,(uintptr_t)(widget+0x110),sizeof applied)||applied!=title)
            cand_log("EQUIPWHEEL title token readback failed");
    }__except(EXCEPTION_EXECUTE_HANDLER){
        InterlockedIncrement(&ewn_faults);
    }
}

static void ewn_direct_hover_label(EquipmentWheelSibling* sibling,uint32_t count,uint32_t sector)
{
    static uint64_t last_activation;
    static uint32_t last_sector,last_name;
    static unsigned quota;
    CurrentPresenterRead read={0};
    const uint32_t selector=sector<count?ewn_hover_selector(sibling,sector):0;
    const uint64_t serial=selector?(sibling->definition.presentation.count==1?
        sibling->definition.direct_name_serial:sibling->definition.member_serial[sector]):0;
    const uint64_t activation=sibling->activation;
    const uint64_t resource=selector?sibling->definition.entries[sector].resource:0;
    uint32_t entity=0,name=0;
    CurrentPresenterReaders* readers=serial?ewn_hover_enter(selector,&read):NULL;
    if(readers){
        __try{
            if(read.lifecycle->handle.serial==serial){
                entity=read.lifecycle->registered_entity;
                name=ewn_drop_name_field(entity,0x10);
                if(!name){
                    name=ewn_drop_name_field(entity,8);
                    ewn_label_fallback(entity,&name);
                }
                if(!cpr_current(readers,&read))name=0;
                if(name&&(activation!=last_activation||sector!=last_sector||name!=last_name)){
                    ewn_label_template(sibling->child+0xc98,ewn_selected_template());
                    if(cpr_current(readers,&read))
                        ewn_label_parameter(sibling->child+0xc98,0x5da0beff,name);
                    if(cpr_current(readers,&read))ewn_label_settle(sibling->child);
                    if(!cpr_current(readers,&read)){
                        ewn_label_template(sibling->child+0xc98,ewn_unselected_template);
                        ewn_label_settle(sibling->child);
                        name=0;
                    }
                }
            }
        }__finally{cpr_leave(readers,&read);}
    }
    const uint32_t temporary=selector?ewn_temporary_hover_label(sibling,sector):0;
    if(temporary){
        name=temporary;
        if(activation!=last_activation||sector!=last_sector||name!=last_name){
            ewn_label_template(sibling->child+0xc98,ewn_selected_template());
            ewn_label_parameter(sibling->child+0xc98,0x5da0beff,name);
            ewn_label_settle(sibling->child);
        }
    }
    if(!name&&(activation!=last_activation||last_name)){
        ewn_label_template(sibling->child+0xc98,ewn_unselected_template);
        ewn_label_settle(sibling->child);
    }
    if((activation!=last_activation||sector!=last_sector||name!=last_name)&&quota<12){
        ++quota;
        cand_log("RADIAL057 NAME owner=%llx gen=%llu child=%llx act=%llu count=%u hover=%u selector=%u resource=%016llx serial=%llu entity=%u name=%08x",
                 (unsigned long long)(uintptr_t)sibling->owner,(unsigned long long)ewn_generation,
                 (unsigned long long)(uintptr_t)sibling->child,(unsigned long long)activation,count,sector,selector,
                 (unsigned long long)resource,(unsigned long long)serial,entity,name);
    }
    last_activation=activation;
    last_sector=sector;
    last_name=name;
}
#endif

static void ewn_unselect_hover(EquipmentWheelSibling* sibling)
{
    const uint32_t none=UINT32_MAX;
    memcpy(sibling->child+0x1cd8,&none,sizeof none);
    ewn_visibility_original(sibling->child+0x5e0,0);
    ewn_visibility_original(sibling->child+0x890,0);
    ewn_visibility_original(sibling->child+0x738,1);
}

static void ewn_clear_hover(EquipmentWheelSibling* sibling)
{
    ewn_label_template(sibling->child+0xc98,ewn_unselected_template);
    ewn_unselect_hover(sibling);
    ewn_label_settle(sibling->child);
}

/* The mode-2 call runs only on a fresh hover. Its continuation reads +4
 * and calls the same template setter, which skips an already applied key. */
void* ewn_selected_label(void* result,uint32_t stock_key,void* wheel)
{
    EquipmentWheelSibling* sibling=&ewn_storage;
    uint32_t sector;
    CurrentPresenterRead read;
    unsigned selected=0;
    if(wheel!=sibling->child)return ewn_label_original(result,stock_key);
    if(!ewn_active_owner.queue_names){
        uint32_t label=0;
        if(sibling->enrolled&&ewn_select_activation&&sibling->activation==ewn_select_activation&&
           equipment_wheel_is_open(sibling)){
            memcpy(&sector,sibling->child+0x1cd8,sizeof sector);
            if(sector<sibling->definition.presentation.count&&sector<EWN_DRAW_POSITIONS&&
               sibling->child[0x1cc8+sector]&&sibling->definition.entries[sector].selector)
                label=sibling->definition.entries[sector].label;
        }
        void* resolved=ewn_label_original(result,0);
        if(label)memcpy((unsigned char*)result+4,&label,sizeof label);
        return resolved;
    }
    if(sibling->enrolled&&ewn_select_activation&&sibling->activation==ewn_select_activation&&
       equipment_wheel_is_open(sibling)){
        memcpy(&sector,sibling->child+0x1cd8,sizeof sector);
        const uint32_t temporary_label=ewn_temporary_hover_label(sibling,sector);
        if(temporary_label){
            void* resolved=ewn_label_original(result,0);
            memcpy((unsigned char*)result+4,&temporary_label,sizeof temporary_label);
            return resolved;
        }
        CurrentPresenterReaders* readers=ewn_hover_enter(ewn_hover_selector(sibling,sector),&read);
        if(readers){
            __try{
                const uint32_t name=ewn_drop_name(read.lifecycle->registered_entity);
                if(cpr_current(readers,&read)){
                    ewn_label_template(sibling->child+0xc98,ewn_selected_template());
                    if(cpr_current(readers,&read)){
                        ewn_label_parameter(sibling->child+0xc98,0x5da0beff,name);
                        selected=cpr_current(readers,&read)!=0;
                    }
                }
            }__finally{
                cpr_leave(readers,&read);
            }
        }
        if(!selected)ewn_unselect_hover(sibling);
    }
    void* resolved=ewn_label_original(result,0);
    const uint32_t key=selected?ewn_selected_template():ewn_unselected_template;
    memcpy((unsigned char*)result+4,&key,sizeof key);
    return resolved;
}
#endif

/* The original option-1 helper has consumed Select and supplied W and DL
 * here. A stock or unscoped caller keeps those exact END operands. */
static void ewn_select_end(void* child,unsigned char cancel)
{
#ifdef EIF_R776_HOST
    EquipmentWheelSibling* sibling=&ewn_storage;
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
    EquipmentWheelSibling* custom=ewn_custom_active();
    if(custom&&child==custom->child)sibling=custom;
#endif
    if(!cancel&&child==sibling->child&&sibling->enrolled&&ewn_select_activation&&
       sibling->activation==ewn_select_activation&&!ewn_end_scope&&equipment_wheel_is_open(sibling)){
        r829_worker(R829_SELECT_END,sibling->activation,ewn_generation,(uintptr_t)sibling->owner,
                    (uintptr_t)child,0,0);
        ewn_worker_confirm(sibling);
        return;
    }
#endif
    ewn_native.end(child,cancel);
}

/* --- wrapper handlers --- */
#if defined(EIF_R776_HOST) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW) && defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
extern uintptr_t astra_dormant_child;

static void ewn_setup_dormant(void* owner,void* parent,uintptr_t context,uint64_t placement)
{
    EwnCustomSlot* slot=&ewn_custom_slots[0];
    EquipmentWheelSibling* child=&slot->sibling;
    uintptr_t root=0,table=0;
    int32_t top=-1;
    uint8_t selector=0;
    uint32_t capacity=0,count=0;
    uint64_t available=0;
    if(child->constructed||astra_dormant_child||
       !ewn_read(&root,ewn_game+0x347ce90,8)||!root||
       !ewn_read(&top,root+0x2c5bc,4)||top<0||top>=4||
       !ewn_read(&selector,root+0x2c5b8+(unsigned)top,1)||selector!=5||
       context!=root+5u*0x3698||
       !ewn_read(&capacity,context+0x2028,4)||!capacity||
       !ewn_read(&table,context+0x2020,8)||!table)return;
    astra_dormant_child=(uintptr_t)child->child;
    __try{
        equipment_wheel_construct_sibling(child,owner,parent,context,placement,&ewn_ops,3);
    }__finally{
        astra_dormant_child=0;
    }
    memcpy(&count,child->child+0x1cd4,sizeof count);
    memcpy(&available,child->child+0x1cc8,sizeof available);
    if(!child->enrolled||count||available){
        equipment_wheel_fixed_cleanup(child,owner);
        return;
    }
    slot->generation=ewn_generation;
}
#endif

static void ewn_setup_pre(const EwnState* st)
{
    const EwnCallee* r=EWN_CALLEE(st);
    uint64_t owner=r->r15,parent=st->rcx,placement=0,context=0;
    if(!owner||!parent||parent!=r->r12||!ewn_read(&placement,r->rbp-0x30,8)||!ewn_read(&context,owner+0x19318+0xf8,8)||!context){
        InterlockedIncrement(&ewn_setup_shape);return;}
#ifdef EIF_R776_HOST
    if(ewn_generation==UINT64_MAX)return;
#endif
    if(ewn_storage.constructed){InterlockedIncrement(&ewn_setup_stale);return;}   /* no release was seen for the earlier setup: leave it alone */
    equipment_wheel_setup(&ewn_storage,(void*)(uintptr_t)owner,(void*)(uintptr_t)parent,(uintptr_t)context,placement,&ewn_ops);
    if(ewn_storage.enrolled){
#ifdef EIF_R776_HOST
        ++ewn_generation;
#if defined(EIF_ASTRA_NATIVE_JOIN_REVIEW) && defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
        ewn_setup_dormant((void*)(uintptr_t)owner,(void*)(uintptr_t)parent,(uintptr_t)context,placement);
#endif
        InterlockedExchange64(&ewn_offer_generation,(LONG64)ewn_generation);
#endif
        InterlockedIncrement(&ewn_setup_done);
    }
    if(!ewn_ev_setup.ready){
        EwnEventSetup* e=&ewn_ev_setup;uint64_t two[2]={0,0};
        e->owner=owner;e->parent=parent;e->context=context;e->placement=placement;e->w=(uint64_t)(uintptr_t)ewn_storage.child;
        e->constructed=ewn_storage.constructed;e->enrolled=ewn_storage.enrolled;
        ewn_read(two,e->w+0x1208+0x148,16);e->link=two[0];e->value=two[1];
        ewn_read(&e->count,e->w+0x1cd4,4);ewn_read(&e->mode,e->w+0x1ce0,4);e->phase=ewn_storage.child[EQUIPMENT_WHEEL_PHASE];
        InterlockedExchange(&e->ready,1);
    }
}
static void ewn_release_post(const EwnState* st)
{
    uint64_t owner=EWN_CALLEE(st)->r14;
    if(!ewn_storage.constructed)return;
    if(ewn_storage.owner!=(void*)(uintptr_t)owner){InterlockedIncrement(&ewn_release_owner_mismatch);return;}
#ifdef EIF_R776_HOST
    ewn_revoke_confirm();
#endif
#if defined(EIF_R776_HOST) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW) && defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
    EwnCustomSlot* slot=&ewn_custom_slots[0];
    equipment_wheel_fixed_cleanup(&slot->sibling,(void*)(uintptr_t)owner);
    if(!slot->sibling.constructed){
        slot->generation=0;
        memset(&slot->registration,0,sizeof slot->registration);
    }
#endif
    equipment_wheel_fixed_cleanup(&ewn_storage,(void*)(uintptr_t)owner);
    InterlockedIncrement(&ewn_release_done);
}
#ifndef EIF_R776_HOST
static void ewn_wins_pre(const EwnState* st)
{
    uint64_t owner=EWN_CALLEE(st)->r14;
    if(!ewn_storage.enrolled||ewn_storage.owner!=(void*)(uintptr_t)owner)return;
    if(ewn_storage.activation)InterlockedIncrement(&ewn_wins_withdrawn);
    equipment_wheel_stock_wins(&ewn_storage,(void*)(uintptr_t)owner);
}
static void ewn_confirm_current(void)
{
    EquipmentWheelSibling* s=&ewn_storage;uint64_t activation=s->activation;
    if(!activation||!equipment_wheel_is_open(s))return;
    ewn_end_activation=activation;
    __try{s->ops->end(s->child,0);}__finally{ewn_end_activation=0;}
    InterlockedIncrement(&ewn_confirm_native);
}
static void ewn_update_pre(const EwnState* st)
{
    EquipmentWheelSibling* s=&ewn_storage;uint64_t owner=EWN_CALLEE(st)->r14;
    EquipmentWheelDefinition intent;const EquipmentWheelDefinition* offer;float seconds;LONG key;
    if(!s->enrolled||s->owner!=(void*)(uintptr_t)owner){InterlockedIncrement(&ewn_update_not_enrolled);return;}
    if(!pair_owner()){      /* every wheel/draw gate is an owner-lane gate; whether this update runs on that lane is the first live receipt */
        InterlockedIncrement(&ewn_update_other_lane);
        if(!ewn_ev_lane_ready){ewn_lane_update_thread=GetCurrentThreadId();ewn_lane_owner_thread=pair_selection.thread;InterlockedExchange(&ewn_ev_lane_ready,1);}
        return;
    }
    if(!ewn_ev_lane_ready){ewn_lane_update_thread=GetCurrentThreadId();ewn_lane_owner_thread=pair_selection.thread;InterlockedExchange(&ewn_ev_lane_ready,1);}
    memcpy(&seconds,st->xmm[1],sizeof seconds);
    key=InterlockedCompareExchange(&ewn_key_state,0,0);
    if(s->activation){
        if(key==EWN_KEY_UP)ewn_confirm_current();                                   /* released: confirm the native selection */
        else if(key==EWN_KEY_LOST){InterlockedIncrement(&ewn_cancel_key_lost);utility_wheel_release(s->activation);}   /* focus lost: cancel */
    }
    offer=s->activation?NULL:ewn_take_intent(&intent);
    {
        unsigned phase_pre=s->child[EQUIPMENT_WHEEL_PHASE];uint64_t before=s->activation;
        equipment_wheel_update(s,(void*)(uintptr_t)owner,offer,seconds,(unsigned)st->r8,(unsigned)st->r9);
        InterlockedIncrement(&ewn_update_ran);
        if(offer){
            if(s->activation&&!before){InterlockedIncrement(&ewn_open_ok);
                if(!ewn_ev_open.ready){EwnEventOpen* e=&ewn_ev_open;e->activation=s->activation;e->selector=offer->selector;e->phase_pre=phase_pre;
                    e->phase_post=s->child[EQUIPMENT_WHEEL_PHASE];e->thread=GetCurrentThreadId();e->owner_thread=pair_selection.thread;InterlockedExchange(&e->ready,1);}}
            else InterlockedIncrement(&ewn_open_refused);
        }
    }
}
static unsigned ewn_action_pre(const EwnState* st)
{
    EquipmentWheelSibling* s=&ewn_storage;unsigned sector=(unsigned)st->rdx;
    if(!s->constructed||(const void*)st->rcx!=(const void*)s->child){InterlockedIncrement(&ewn_action_stock);return 0;}
    InterlockedIncrement(&ewn_action_w);
    if(!ewn_ev_confirm.ready){EwnEventConfirm* e=&ewn_ev_confirm;e->activation=ewn_end_activation;e->selected=sector;e->phase=s->child[EQUIPMENT_WHEEL_PHASE];
        e->thread=GetCurrentThreadId();InterlockedExchange(&e->ready,1);}
    /* Returning 1 consumes the stock mode-2 action even for a stale, refused or unowned END of W. */
    (void)equipment_wheel_end_action(s,s->owner,s->child,ewn_end_activation,sector);
    return 1;
}
#endif
unsigned ewn_pre(unsigned kind,const EwnState* st,void* token,const uint64_t* stack)
{
    (void)token;(void)stack;
    if(kind>=EWN_KINDS)return 0;
    InterlockedIncrement(&ewn_calls[kind]);
    switch(kind){
    case EWN_SETUP:ewn_setup_pre(st);break;
#ifdef EIF_R776_HOST
    case EWN_UPDATE:{
        unsigned chosen=0;
        AcquireSRWLockExclusive(&ewn_wheel_lane);
        __try{
            ewn_worker_enter(kind,st,token);
            chosen=ewn_parent_dispatch(token);
        }__finally{ReleaseSRWLockExclusive(&ewn_wheel_lane);}
        return chosen;
    }
    case EWN_WINS:
    case EWN_RELEASE:
        AcquireSRWLockExclusive(&ewn_wheel_lane);
        __try{ewn_worker_enter(kind,st,token);}__finally{ReleaseSRWLockExclusive(&ewn_wheel_lane);}
        break;
    case EWN_ACTION:return ewn_worker_action(st);
    case EWN_PUBLISH:r829_publisher_enter(st->rcx,token);break;
#else
    case EWN_WINS:ewn_wins_pre(st);break;
    case EWN_UPDATE:ewn_update_pre(st);break;
    case EWN_ACTION:return ewn_action_pre(st);
#endif
    default:break;}
    return 0;
}
void ewn_post(unsigned kind,const EwnState* st,void* token,const uint64_t* stack)
{
    (void)token;(void)stack;
#ifdef EIF_R776_HOST
    if(kind==EWN_PUBLISH){r829_publisher_leave(token,1);return;}
    if(kind==EWN_ACTOR_PASS){
        uintptr_t actor=EWN_CALLEE(st)->rsi;
        r829_actor(actor);
        ewn_mode_actor(actor);
#if defined(EIF_ASTRA_DIRECT_MODE3_REVIEW) && defined(EIF_ASTRA_NATIVE_JOIN_REVIEW)
        ewn_actor_dismiss(actor);
#endif
        return;
    }
    AcquireSRWLockExclusive(&ewn_wheel_lane);
    __try{
        if(kind==EWN_RELEASE){
            if(((const EwnWorkerFrame*)token)->generation==ewn_generation&&ewn_generation)ewn_release_post(st);
        }else if(kind==EWN_WINS)ewn_worker_stock_wins(token);
    }__finally{ReleaseSRWLockExclusive(&ewn_wheel_lane);}
#else
    if(kind==EWN_RELEASE)ewn_release_post(st);
#endif
}
EXCEPTION_DISPOSITION ewn_unwind_handler(EXCEPTION_RECORD* record,void* establisher,CONTEXT* context,void* dispatcher)
{
    (void)establisher;(void)context;(void)dispatcher;
    if(record->ExceptionFlags&(EXCEPTION_UNWINDING|EXCEPTION_EXIT_UNWIND))InterlockedIncrement(&ewn_unwound);
    return ExceptionContinueSearch;
}

/* --- startup and bounded receipts --- */
/* Compile/link boundary only. No distinct registration is published by this provider profile. */
#ifdef EIF_ASTRA_LINKED_WINDOWS
uintptr_t astra_child,astra_dormant_child,astra_dst[21];
uint64_t astra_payload,astra_pictures[4];
unsigned astra_mode,astra_count,astra_available;
extern void astra_setup_default(void);
extern void astra_setup_count(void);
extern void astra_setup_tail(void);
extern void astra_population_default(void);
extern void astra_open_setup(void);
extern void astra_open_operation(void);
extern void astra_update_input(void);
extern void astra_update_selected(void);
extern void astra_end_operation(void);
extern EXCEPTION_DISPOSITION eif_tmpsite_gs_for_image(PEXCEPTION_RECORD,PVOID,PCONTEXT,PDISPATCHER_CONTEXT,uint64_t);
EXCEPTION_DISPOSITION ewn_astra_gs_delegate(PEXCEPTION_RECORD record,PVOID frame,PCONTEXT context,PDISPATCHER_CONTEXT dispatch)
{
    return eif_tmpsite_gs_for_image(record,frame,context,dispatch,ewn_game);
}
static void ewn_astra_link_image(uintptr_t image)
{
    static const uint32_t rvas[]={0x182cc1c,0x182cf26,0x182cc2d,0x182cf1d,0x182cd19,
        0x182bbe1,0x182bc27,0x182be74,0x182cf84,0x182cf74,0x182cf91,0x182d041,
        0x182d044,0x182d049,0x182a80e,0x182a813,0x182a92d,0x182a932,0x182d1f4,0x182d205,0x182be34};
    _Static_assert(sizeof rvas/sizeof *rvas==sizeof astra_dst/sizeof *astra_dst,"Astra continuation ABI");
    for(unsigned i=0;i<sizeof rvas/sizeof *rvas;++i)astra_dst[i]=image+rvas[i];
}
#endif

#include "equipment_drop_rows.inc"

int ewn_startup(uintptr_t image,size_t size,void* (*alloc)(uintptr_t,size_t),void (*log)(void*,const char*),void* user)
{
    void* const targets[]={(void*)ewn_setup_thunk,(void*)ewn_release_thunk,(void*)ewn_wins_thunk,(void*)ewn_wins_thunk,
        (void*)ewn_wins_thunk,(void*)ewn_wins_thunk,(void*)ewn_update_thunk,(void*)ewn_action_thunk,(void*)ewn_donor_layout_thunk,
        (void*)ewn_bind_resource,(void*)ewn_bind_resource,(void*)ewn_bind_resource,(void*)ewn_bind_angle,(void*)ewn_select_end,(void*)ewn_label_thunk,
        (void*)ewn_active_nav_thunk,(void*)ewn_active_pointer_thunk,(void*)ewn_backdrop_thunk,
        (void*)r829_publish_thunk,(void*)r829_publish_thunk,(void*)r829_actor_thunk
#ifdef EIF_ASTRA_LINKED_WINDOWS
        ,(void*)ewd_layout_tail_thunk,(void*)ewd_picture_thunk,(void*)ewd_name_thunk
#ifdef EIF_ART_PROBE
        ,(void*)ewa_bind,(void*)ewa_bind,(void*)ewa_bind
#endif
        ,(void*)astra_setup_default,(void*)astra_setup_count,(void*)astra_setup_tail,(void*)astra_population_default,(void*)astra_open_setup,(void*)astra_open_operation,(void*)astra_update_input,(void*)astra_update_selected,(void*)astra_end_operation
#endif
    };
    _Static_assert(sizeof targets/sizeof *targets==EWI_SITE_COUNT,
                   "Equipment transaction requires a target thunk for every site");
    static const uint32_t original[EWN_KINDS]={0x144c2c0,0x144dd70,0x182d0b0,0x1825f40,0x182bfb0,0x12f9ea0,0xa53770};
    unsigned status;char line[240];
    for(unsigned i=0;i<EWN_KINDS;++i)ewn_original[i]=image+original[i];   /* published before any CALL changes */
    ewn_game=image;ewn_game_size=size;ewn_log=log;ewn_log_user=user;
    ewn_private_donor=(uintptr_t)ewn_storage.child;
    ewn_layout_original=image+0x182baf0;
    ewn_select_input_cell=image+0x347cf18;
    ewn_select_tail=image+0x182b0b0;
    ewn_resolve_binding=(const uint32_t*(*)(void*,uint64_t,unsigned char))(image+0x12f9540);
    ewn_consume_binding=(void(*)(void*,uint64_t,float))(image+0x12fde90);
    ewn_fade_original=image+0x1450dd0;
    ewn_alpha_original=(void(*)(void*,float))(image+0x1448ad0);
    ewn_title_place=(void(*)(void*,uint64_t))(image+0x14476a0);
    ewn_title_half=(const float*)(image+0x23c6ad0);
    ewn_title_gap=(const float*)(image+0x23c7554);
    ewn_setup_original=(void(*)(void*,unsigned))(image+0x182cbd0);
    ewn_angle_original=(void(*)(void*,float))(image+0x1448ef0);
    ewn_title_original=(void(*)(void*,uint32_t))(image+0x143bf90);
    ewn_visibility_original=(void(*)(void*,unsigned))(image+0x14508e0);
    ewn_bind_original=(uint64_t(*)(void*,uint64_t,unsigned))(image+0x144f800);
    ewn_widget_material=(uintptr_t(*)(void*))(image+0x144f6e0);
    ewn_equipment_type=(const unsigned char*(*)(uint64_t))(image+0x508e90);
    ewn_label_original=(void*(*)(void*,uint32_t))(image+0x1788f60);
    ewn_label_entity=(const uintptr_t*(*)(uint32_t))(image+0xfd9d40);
    ewn_label_component=(const unsigned char*(*)(uintptr_t))(image+0x4f8a50);
    ewn_label_fallback=(void(*)(uint32_t,uint32_t*))(image+0xb5c310);
    ewn_label_template=(void(*)(void*,uint32_t))(image+0x1441720);
    ewn_label_parameter=(void(*)(void*,uint32_t,uint32_t))(image+0x1441c20);
    ewn_label_refresh=(void(*)(void*))(image+0x14410f0);
    ewn_bind_item_row=(void(*)(void*,uint64_t,uint64_t,unsigned))(image+0x1450230);
    ewn_native.construct=(void(*)(void*,uint64_t,uint32_t,uint32_t,uint64_t))(image+0x18298f0);
    ewn_native.attach=(void(*)(void*,void*))(image+0x144c5c0);
    ewn_native.release=(void(*)(void*))(image+0x144dd70);
    ewn_native.open=(void(*)(void*))(image+0x182cf40);
    ewn_native.update=(void(*)(void*,float,uint32_t,uint32_t))(image+0x182a550);
    ewn_native.end=(void(*)(void*,uint32_t))(image+0x182d0b0);
#ifdef EIF_ASTRA_LINKED_WINDOWS
    ewn_astra_link_image(image);
#endif
    ewd_link_image(image);
    status=ewi_install(&ewn_sites,image,size,targets,alloc);
    if(log){_snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL SITES status=%u why=%u site=%u written=%u of=%u",status,ewn_sites.why,ewn_sites.site,ewn_sites.written,EWI_SITE_COUNT);log(user,line);}
    return !(ewn_sites.pause.count||ewn_sites.pause.release_failure||status==EWI_UNCERTAIN);
}
static void ewn_emit(const char* line){if(ewn_log&&InterlockedIncrement(&ewn_lines)<=EWN_LINES)ewn_log(ewn_log_user,line);}
static void ewn_event(const char* line){if(ewn_log)ewn_log(ewn_log_user,line);}   /* each caller emits at most once per process */
static void ewn_final_counts(void)
{
    char line[800];
    _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL counts setup=%ld release=%ld wins=%ld update=%ld action=%ld setup_done=%ld setup_shape=%ld setup_stale=%ld release_done=%ld release_owner_mismatch=%ld wins_withdrawn=%ld update_not_enrolled=%ld update_other_lane=%ld update_ran=%ld offered=%ld taken=%ld stale=%ld open_ok=%ld open_refused=%ld confirm_native=%ld key_lost=%ld action_w=%ld action_stock=%ld unwound=%ld faults=%ld cap_stock_lookups=%ld cap_stock_found=%ld cap_stock_nonzero=%ld cap_stock_setters=%ld cap_cfg_repeat=%ld cap_cfg_overflow=%ld backdrop_zero=%ld",
        ewn_calls[0],ewn_calls[1],ewn_calls[2],ewn_calls[3],ewn_calls[4],ewn_setup_done,ewn_setup_shape,ewn_setup_stale,ewn_release_done,ewn_release_owner_mismatch,ewn_wins_withdrawn,
        ewn_update_not_enrolled,ewn_update_other_lane,ewn_update_ran,ewn_intents_offered,ewn_intents_taken,ewn_intents_stale,ewn_open_ok,ewn_open_refused,ewn_confirm_native,
        ewn_cancel_key_lost,ewn_action_w,ewn_action_stock,ewn_unwound,ewn_faults,
        ewn_stock_lookups,ewn_stock_found,ewn_stock_nonzero,ewn_stock_setters,ewn_row_capture_repeat,ewn_row_capture_overflow,ewn_backdrop_zeroed);
    ewn_emit(line);
}
/* Owner tick. At most EWN_LINES lines in a process. */
void ewn_flush(void)
{
    char line[420];
    if(!ewn_log)return;
    r829_flush();
    if(ewn_ev_setup.ready&&!InterlockedExchange(&ewn_flushed_setup,1)){const EwnEventSetup* e=&ewn_ev_setup;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL SETUP owner=%llx parent=%llx context=%llx placement=%llx w=%llx constructed=%u enrolled=%u row0_link148=%llx row0_value150=%llx rows=%u mode=%u phase=%u",
            (unsigned long long)e->owner,(unsigned long long)e->parent,(unsigned long long)e->context,(unsigned long long)e->placement,(unsigned long long)e->w,e->constructed,e->enrolled,
            (unsigned long long)e->link,(unsigned long long)e->value,e->count,e->mode,e->phase);ewn_event(line);}
    if(ewn_ev_lane_ready&&!InterlockedExchange(&ewn_flushed_lane,1)){
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL LANE update_thread=%u owner_thread=%u same=%u",ewn_lane_update_thread,ewn_lane_owner_thread,ewn_lane_update_thread==ewn_lane_owner_thread);ewn_event(line);}
    if(ewn_ev_open.ready&&!InterlockedExchange(&ewn_flushed_open,1)){const EwnEventOpen* e=&ewn_ev_open;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL OPEN activation=%llu selector=%u phase_pre=%u phase_post=%u thread=%u owner_thread=%u",
            (unsigned long long)e->activation,e->selector,e->phase_pre,e->phase_post,e->thread,e->owner_thread);ewn_event(line);}
    if(ewn_ev_confirm.ready&&!InterlockedExchange(&ewn_flushed_confirm,1)){const EwnEventConfirm* e=&ewn_ev_confirm;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL ACTION activation=%llu selected_index=%u phase=%u thread=%u",(unsigned long long)e->activation,e->selected,e->phase,e->thread);ewn_event(line);ewn_final_counts();}
    if(ewn_ev_diag.ready&&!InterlockedExchange(&ewn_flushed_diag,1)){const EwnEventDiag* e=&ewn_ev_diag;
        _snprintf_s(line,sizeof line,_TRUNCATE,"EQUIPWHEEL OPENDIAG key=%u offer=%x owner_ok=%u next_ok=%u admitted=%u opened=%u phase_open=%u read=%u mode=%u count=%u mat=%x/%x row0=%02x row1=%02x enabled=%u prepared=%u act_after=%u open_after=%u phase_after=%u",
            e->key,e->offer_bits,e->owner_ok,e->next_ok,e->admitted,e->opened,e->phase_open,e->mode_count_read,e->mode,e->count,e->mat_bits,e->mat_evaluated,e->row[0],e->row[1],e->enabled,e->prepared,
            e->activation_after,e->open_after,e->phase_after);ewn_event(line);}
    ewn_capture_flush();
    {static unsigned ticks;if(++ticks%1800==0)ewn_final_counts();}
}

#if defined(EIF_SPLIT_PROVIDER)
_Static_assert((unsigned)EWN_DRAW_POSITIONS<=EIF_SPLIT_WHEEL_ROWS,"split wheel row capacity");

static int split_provider_wheel_ready(void)
{
    uintptr_t ui=0;
    uint64_t chat=0;
    uint32_t stack[6]={0};
    /* Build 25480438 UI state: chat object at +10, screen stack at +429c with
     * its depth in the sixth word. The open menu makes the binding read zero,
     * which would otherwise confirm the wheel as a release, so a refusal here
     * becomes LOST. Chat and first screen 1 (Esc menu) are the shipped USS
     * player_sdk_ui rule; screen 26 on top is the key-binding page. */
    if(!pair_owner()||!pair_identity())return 0;
    const int read=ewn_read(&ui,ewn_game+0x347ce28,sizeof ui)&&ui&&
        ewn_read(&chat,ui+0x10,sizeof chat)&&
        ewn_read(stack,ui+0x429c,sizeof stack)&&stack[5]<=5;
    const int ready=read&&!chat&&(!stack[5]||(stack[0]!=1&&stack[stack[5]-1]!=26));
    /* One bounded line per ready-to-blocked change, so a live Esc failure can
     * be told apart from a menu state this rule does not cover. */
    static int was_ready;
    static unsigned quota;
    if(was_ready&&!ready&&quota<24){
        ++quota;
        cand_log("EQUIPWHEEL INPUT blocked read=%d chat=%d depth=%u first=%u top=%u",read,chat!=0,
                 read?stack[5]:0,read&&stack[5]?stack[0]:0,read&&stack[5]?stack[stack[5]-1]:0);
    }
    was_ready=ready;
    return ready;
}

static void split_provider_wheel_key(uint32_t phase)
{
    ewn_key(phase==EIF_SPLIT_WHEEL_RELEASED?EWN_KEY_UP:EWN_KEY_LOST);
}

#ifdef EIF_SAMPLES_EQUIPMENT_HOLD
static int ewn_samples_offer(EquipmentWheelEntry* out,uint64_t* registration);
#endif

static EifSplitStatus split_provider_wheel_offer(EifSplitTicket ticket,const EifSplitWheelRows* rows)
{
    if(!rows)return EIF_SPLIT_REFUSED;
    if(!InterlockedCompareExchange64(&ewn_offer_generation,0,0))return EIF_SPLIT_NOT_READY;
    EquipmentWheelDefinition d={.consumer=ticket.consumer,.definition=1,.typed_name=1};
    unsigned any=0;
    d.presentation=ewn_control_presentation();
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    uint32_t selectors[EWN_DRAW_POSITIONS]={0};
#endif
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    d.direct_mode3=1;
    d.presentation.title=EIF_TEXT_TITLE;
    d.presentation.angle=-45.0f;
#endif
    for(unsigned i=0;i<EIF_SPLIT_WHEEL_ROWS;++i){
        const EifSplitWheelRow* row=&rows->rows[i];
        if(!row->local_name&&!row->label)continue;
        if(i>=EWN_DRAW_POSITIONS||!row->local_name||!row->label)return EIF_SPLIT_REFUSED;
        const uint32_t selector=split_provider_uss_selector(ticket,row->local_name);
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        if(!selector)return EIF_SPLIT_REFUSED;
        for(unsigned prior=0;prior<i;++prior)
            if(selectors[prior]==selector)return EIF_SPLIT_REFUSED;
        selectors[i]=selector;
#else
        if(!ewn_position_offer_ok(i,selector,0))return EIF_SPLIT_REFUSED;
#endif
        PairSelectionMember* member=pair_selector(selector);
        if(!member||!member->pickup)continue;
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
        const MemberPresentation* presenter=pair_hud_presentation(member);
        if(!presenter->handle.serial)continue;
        d.member_serial[i]=presenter->handle.serial;
#endif
        d.entries[i]=(EquipmentWheelEntry){.selector=selector,.label=row->label,
            .resource=member->pickup->runtime.platform.resource};
        any=1;
    }
#ifdef EIF_SAMPLES_EQUIPMENT_HOLD
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    if(!d.entries[0].selector&&ewn_samples_offer(&d.entries[0],&d.registration[0]))any=1;
#else
    if(ewn_samples_offer(&d.entries[0],&d.registration[0]))any=1;
#endif
#endif
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    /* The configured key is also the Equipment record that supplies the picture. */
    const uint64_t throwable=d.entries[1].selector?0:ewn_configured_throwable();
    if(throwable)
        d.entries[1]=(EquipmentWheelEntry){.selector=EWN_STOCK_THROWABLE_SELECTOR,
            .label=EWN_STOCK_THROWABLE_LABEL,.resource=throwable};
    /* A valid four-position layout can open with every action disabled. */
    if(!any&&(!d.direct_mode3||d.presentation.count!=EWN_DRAW_POSITIONS))return EIF_SPLIT_REFUSED;
#else
    if(!any)return EIF_SPLIT_REFUSED;
#endif
    static uint32_t revision;
    if(revision==UINT32_MAX)return EIF_SPLIT_REFUSED;
    d.revision=++revision;
    return ewn_offer_input(&d,1)?EIF_SPLIT_OK:EIF_SPLIT_BUSY;
}
#endif

#define EWN_KEY(state) ewn_key(state)
#else
#define EWN_KEY(state) ((void)0)
#endif
