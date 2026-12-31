#include "removal_host.h"
/* PRIVATE DESKTOP-ONLY NATIVE-FIRST CANDIDATE (USS-RESEARCH-DEPUTY-075). Offline build, no install authority, not live accepted, NOT a fix.
 *
 * Same acquisition, startup patches, 13 SDK hook sites, getter extension and session authority as inventory-integration-2 (direct_inventory_candidate.c, left untouched).
 * What changes: F12 no longer makes its own weapon call. It arms ONE request through the corrected NativeOwnedSelection coordinator (native_owned_selection_coordinator.h,
 * unchanged), calls only the reviewed state entry A93E90, and lets the NATIVE selection code enter the weapon function (9AAA50). The detour offers every native weapon-entry
 * call to the coordinator, which answers with a DISPOSITION and reason; the extra becomes active only inside the real extra_entry_finish after a fresh readback.
 *
 * Two admission shapes, both authored here and both provisional:
 *   SYNCHRONOUS (entry inside the state entry): identity, caller game+B7D7E5 (live-observed for the native 9->3 return), pinned apply site, selector/held still the OUTGOING ones.
 *   DEFERRED (entry after the state entry returned): the same, plus mode == pending == requested, phase 1, bit 47 set, finite timer. Those values come from the old post-state
 *   snapshots and code reading; they have NEVER been observed at B7D7E5 before an apply. A mismatch is refused with the exact fields logged, never defaulted to approve.
 * On a refusal of a call that belongs to the outstanding request the call is NOT forwarded and the candidate stops (same disposition as integration-2); that interrupts the native
 * transition and its consequences are a live risk, not a rollback. There is no explicit-call fallback, no replay and no retry.
 * No refill/replacement/expenditure/recovery/multiplayer logic; BF0950 payload and conditional A93E90 role 3 are untouched; no saved-history 9. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>
#include <stdarg.h>
#include <stdio.h>
#ifndef USS_ACTIVE_CALLER_ASSIGNMENT
#define USS_ACTIVE_CALLER_ASSIGNMENT
#endif
#include "direct_inventory_session.h"
#include "native_owned_selection_coordinator.h"
#include "successor_helper.h"
#include "extra_sdk_hooks.h"
#include "extra_getter_bridge.h"
#include "native_calls.h"
#include "pickup_pin_table.h"
#include "extra_experiment_pins.h"
#include "dormant_startup_pins.h"
#if defined(USS_PRESENTATION_PRODUCER) && !defined(USS_PRESENTATION_LIFECYCLE)
#error Presentation producer requires lifecycle notifications
#endif
#ifdef USS_PRESENTATION_LIFECYCLE
#include "presentation_lifecycle.h"
#ifdef USS_PRESENTATION_PRODUCER
#include "presentation_native_admission.h"
#endif
#endif

#if defined(USS_PRESENTATION_BINDING) && !defined(USS_PRESENTATION_PRODUCER)
#error Presentation binding requires producer and lifecycle notifications
#endif
#ifdef USS_PRESENTATION_BINDING
#include "presentation_startup_binding.h"
#include "presentation_startup_pins.h"
#define CAND_BUILD_NAME "inventory-presentation-1"
extern void pcw_bridge(void),pcw_bridge_end(void);
#include "current_presenter_readers.h"
static CurrentPresenterReaders cand_presenter_readers;
static PresentationStartupBinding cand_presenter;
static volatile LONG64 cand_presenter_calls,cand_presenter_corrected,cand_presenter_refused,cand_presenter_nested;
static LONG64 cand_presenter_logged_corrected,cand_presenter_logged_refused;
static volatile LONG cand_presenter_seen;static LONG cand_presenter_logged_seen;
static volatile LONG64 cand_presenter_recent_context;
static __declspec(thread) unsigned cand_presenter_depth;
#ifdef USS_INVENTORY_CANDIDATE_TEST
static void (*cand_test_before_presenter)(PresentationStartupBinding*);
#endif
#endif

#ifndef CAND_BUILD_NAME
#define CAND_BUILD_NAME "inventory-integration-3"
#endif

/* Request deadline in milliseconds (GetTickCount64 units). 10 s is the PLACEHOLDER carried from integration-2's apply deadline; it is not a measured value. */
#define CAND_REQUEST_TIMEOUT_MS 10000u

/* ---- process-long storage: hooks, SDK callbacks and the retained native code borrow all of it; nothing is freed or reused ---- */
static const HfApi* cand_api;static HfMod* cand_mod;
static DirectInventorySession cand_session;
static NativeOwnedSelection cand_initial_nsc;
static NativeOwnedSelection* cand_current_nsc=&cand_initial_nsc;
static NativeOwnedSelection* cand_selection_current(void);
static unsigned eif_successor_activate(void);
static unsigned eif_successor_pending_ready(void);
static int eif_successor_input_busy(void);
static int ro_owner_thread(void);
#define cand_nsc (*cand_selection_current())
                    /* session-owned request storage: survives every function return */
static ExtraPlatformCapture cand_nsc_platform;static unsigned cand_nsc_platform_valid;   /* the platform capture behind the LAST coordinator capture (fields NscCapture omits) */
static PickupProvider cand_pickup;static StartupSetup cand_pickup_setup;static PickupSpec cand_pickup_spec;
static GameProvider cand_active;static StartupSetup cand_active_setup;
static ExtraHookInstall cand_install;static ExtraSdkHooks cand_hooks;
static volatile LONG cand_init_attempted,cand_loaded_entered,cand_startup_state;   /* startup_state: 0 none, 1 both noted clean, 2 not clean/refused, 3 unresolved (held handles) */
static volatile LONG cand_game_code_ready;
void* dp_pickup_native_target;
#if defined(EIF_TMP_PREPICKUP)&&defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_163_PAIR_PICKUP)&&!UPR_HUD_DRAW
static int pair_tmp_startup_plan(int managed_ok,unsigned installed_mask,unsigned install_ready,uintptr_t game,size_t game_size);   /* temporary_equip_provider_sites.inc, included later in this TU */
#endif
void* extra_runtime_original[XR_BRIDGE_COUNT];void* extra_runtime_continue[XR_BRIDGE_COUNT];void* extra_runtime_refuse[XR_BRIDGE_COUNT];void* extra_runtime_temporary[XR_BRIDGE_COUNT];
static void* extra_select_original;void* extra_snapshot_original;
extern void extra_apply_current_bridge(void),extra_apply_requested_bridge(void);
extern void extra_desired_bridge(void),extra_current_bridge(void),extra_pending_bridge(void);
extern void extra_out_bridge(void),extra_in_bridge(void),extra_label_bridge(void),extra_action_bridge(void),extra_snapshot_bridge(void);

static unsigned cand_foreground(void);static unsigned cand_key(int vk);
#ifdef USS_INVENTORY_CANDIDATE_TEST    /* own-process fixture seams only; never defined in the DLL build */
static unsigned (*cand_key_fn)(int);static unsigned (*cand_foreground_fn)(void);static void (*cand_test_before_setup)(PickupProvider*,GameProvider*);static uint64_t (*cand_now_fn)(void);
#define CAND_KEY(vk) cand_key_fn(vk)
#define CAND_FOREGROUND() cand_foreground_fn()
#define CAND_NOW() cand_now_fn()
#else
#define CAND_KEY(vk) cand_key(vk)
#define CAND_FOREGROUND() cand_foreground()
#define CAND_NOW() GetTickCount64()
#endif
/* Hook-visible state. Fixed storage; hooks only read/write these, never log, allocate or wait. */
static struct {
    unsigned stopped,attempted_activation,activation_ok,hooks_ok,arm_attempted,nsc_ready;
    uint64_t self_peer;
    LONG snapshot_pending,bridge_failed,guard_record;
    LONG registered_owner;LONG64 registered_manager;
    unsigned guard_source,guard_kind,guard_thread;uint64_t guard_time,guard_manager,guard_owner,guard_selection,guard_caller;ExtraRegisterFrame guard_frame;
    ExtraPlatformCapture query_capture;unsigned query_capture_valid;   /* provenance: the capture taken by the SAME query, consumed once */
    unsigned key_f10,key_f12;uint32_t startup_reason;
} cand;
/* DIAGNOSTICS (inventory-integration-3): fixed-size fields. Hook-side code only STORES here (owner thread); logging happens from the tick.
 * Shapes are labels of record words only, never a proved route. pre_* is the record at the LAST native weapon entry, read from the same capture the coordinator used. */
typedef struct CandDiag {
    unsigned post_seq,post_request,post_capture_ok,post_mode,post_phase,post_pending,post_selector,post_held,post_flag47,post_settled;uint32_t post_timer_bits;
    unsigned entry_seq,entry_count,entry_selection,entry_disposition,entry_reason,entry_boundary,entry_before_state,entry_forwarded,entry_snapshot_refused;uint64_t entry_ret;
    unsigned pre_valid,pre_mode,pre_phase,pre_pending,pre_selector,pre_held,pre_flag47,pre_settled,pre_block,pre_guard,pre_state_byte,pre_admissible,pre_first_fail_line;uint32_t pre_timer_bits;
    unsigned logged_post,logged_entry;
    unsigned nsc_logged_state,nsc_logged_reason,nsc_logged_sync,nsc_logged_deferred,nsc_logged_refused,nsc_logged_commits,nsc_logged_finish;
} CandDiag;
static CandDiag diag;
static void diag_inc(unsigned* counter){if(*counter!=UINT32_MAX)++*counter;}
#define CAND_ENTRY (cand_session.entry)
#define CAND_SLOT (cand_session.runtime.extra)
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
static void eif_actor_owner_tick(void);
static void eif_actor_close(void);
static int eif_actor_requested(void);
#endif
#ifdef EIF_SHIP_TERMINAL_NOTICE
#if !defined(EIF_SHIP_NOTICE) || !defined(EIF_SPLIT_PROVIDER) || !defined(EIF_PRE_PICKUP_ACTOR_DOMAIN)
#error Terminal notice requires the local split owner and ship presenter.
#endif
#include "terminal_notice.h"
static void cand_terminal_capture(EifTerminalNotice*);
static void cand_terminal_finish(const EifTerminalNotice*);
#endif
static uint32_t cand_member(void){return CAND_SLOT.evidence.member.entity;}
static uint32_t u32at(const unsigned char* p){uint32_t v;memcpy(&v,p,4);return v;}

/* Opt-in presentation state. Independent producer/binding flags select integration.
 * Publish the initialized object once, then never reset its storage.
 * Foreign callbacks may poison atomics; only the owner retires registry metadata. */
#ifdef USS_PRESENTATION_LIFECYCLE
#include "member_presentation.h"
#include "active_member_call_handover.h"
static InventoryRegistryDomain cand_inventory_domain;
static InventoryMembershipRegistry cand_inventory_registry;
static MemberPresentationSession cand_member_session;
#include "member_current_reference.h"
static MemberPresentation cand_initial_presentation;
static MemberPresentation* volatile cand_presentation_current=&cand_initial_presentation;
#define cand_presentation (*mcr_load(&cand_presentation_current))
#ifdef EIF_SPLIT_RESIDENT_OWNER
static InventoryMembershipRegistry cand_inventory_successor;
static InventoryMembershipRegistry* cand_inventory_current=&cand_inventory_registry;
static unsigned eif_resident_owner_unavailable;
static InventoryMembershipRegistry* cand_registry(void){return cand_inventory_current;}
/* Successor authority needs both return producers. The adapter owns this fact, so
 * it is asked each time and never copied into provider state. Unarmed: every
 * resident branch below takes the first-owner path. */
#ifdef EIF_SPLIT_NATIVE_RETURN_OWNER
#include "return_owner_adapter.h"
static int eif_successor_armed(void){return eif_return_adapter_armed();}
#else
static int eif_successor_armed(void){return 1;}
#endif
#else
static InventoryMembershipRegistry* cand_registry(void){return &cand_inventory_registry;}
#endif
static volatile LONG cand_presentation_initialized;
#ifdef USS_PRESENTATION_PRODUCER
/* Provisional diagnostic milliseconds; no claim these are measured engine limits. */
#define CAND_PRESENTATION_REFRESH_MS 100u
#define CAND_PRESENTATION_AGE_MS 250u
static struct {uint64_t attempted_at;unsigned attempted,reason,published,logged_reason,logged_published;PnaResult native;} cand_producer;
enum {CPP_IDLE=0,CPP_READY,CPP_TRANSITION,CPP_NATIVE_REFUSED,CPP_CAPTURE,CPP_DRIFT,CPP_BLOCKED,CPP_EXPIRED,CPP_POLICY,CPP_RETIRED};
#endif
static void cand_presentation_guard(void)
{
#ifdef EIF_163_PAIR_PICKUP
    pair_guard();
#endif
    hic_guard();
    if(InterlockedCompareExchange(&cand_presentation_initialized,0,0))mp_guard(&cand_presentation);
}
static void cand_presentation_before_effect(void)
{
    if(!InterlockedCompareExchange(&cand_presentation_initialized,0,0))return;
    if(GetCurrentThreadId()!=cand_presentation.thread)cand_presentation_guard();
    else (void)mp_withdraw(&cand_presentation,GetCurrentThreadId());
}
#else
#define cand_presentation_guard() ((void)0)
#define cand_presentation_before_effect() ((void)0)
#endif

#ifdef USS_PRESENTATION_BINDING
/* No capture, SDK, registry mutation, logging or allocation here. The existing
 * native entry is called once. Exceptions propagate; finally restores recursion depth. */
static void hic_current_lookup(PcwFrame* frame)
{
    void* (*target)(uint32_t)=(void*(*)(uint32_t))psb_forward(&cand_presenter);
    #ifdef EIF_TEST_CURRENT_TARGET
    target=EIF_TEST_CURRENT_TARGET(target);
#endif
    uint32_t selected=(uint32_t)frame->original,confirmed=0;
    unsigned admitted=0;CurrentPresenterRead reader={0};
    UPR_HUD_DECL
#ifdef EIF_163_PAIR_PICKUP
    uint64_t hud_lease=0;
    /* Freeze the existing lease before fetching a reader address. A delayed
     * native lookup must not admit using a successor owner's lease. */
    const uint64_t entry_lease=pair_hud_lease_snapshot();
    CurrentPresenterReaders* readers=pair_hud_readers((uint32_t)frame->mode);
#else
    CurrentPresenterReaders* readers=&cand_presenter_readers;
#endif
    frame->record=NULL;frame->chosen=frame->commit=0;
    InterlockedIncrement64(&cand_presenter_calls);
    /* Module-resident statistics and frame values do not borrow membership storage. */
    InterlockedOr(&cand_presenter_seen,((uint32_t)frame->mode==EIF163_EXTRA_SELECTOR)?3:1);
    InterlockedExchange64(&cand_presenter_recent_context,(LONG64)(((uint64_t)(uint32_t)frame->owner<<32)|(uint32_t)frame->mode));
    (void)cpr_enter(readers,&reader);
    __try {
        if(!target){
            /* Retain terminal error policy without touching an unadmitted/reclaimed lifecycle. */
            if(readers)cpr_terminal(readers);
            hic_guard();if(reader.held)mp_guard(reader.lifecycle);
            InterlockedIncrement64(&cand_presenter_refused);__leave;
        }
        ++cand_presenter_depth;
        __try {
            if(UPR_HG(1,cand_presenter_depth==1)&&UPR_HG(2,frame->return_address==cand_presenter.reader.game+PSB_RETURN)&&UPR_HG(4,reader.held)&&
#ifdef EIF_163_PAIR_PICKUP
               UPR_HG(8,pair_hud_admit(&hud_lease)&&(!hud_lease||hud_lease==entry_lease))&&UPR_HG(16,cpr_current(readers,&reader)))
#else
               InterlockedCompareExchange(&cand_presentation_initialized,0,0)&&cpr_current(readers,&reader))
#endif
                admitted=(unsigned)UPR_HC(mp_consume(reader.lifecycle,(uint32_t)frame->mode,(uint32_t)frame->owner,CAND_NOW(),&selected));
            else if(cand_presenter_depth>1)InterlockedIncrement64(&cand_presenter_nested);
            UPR_HPH(1)
            if(admitted)InterlockedOr(&cand_presenter_seen,4);
            UPR_HPH(2)
            frame->record=target(selected);
            UPR_HPH(3)
            if(admitted&&!frame->record)InterlockedOr(&cand_presenter_seen,8);
            if(admitted&&frame->record){
                UPR_HPH(4)
                if(
#ifndef CPR_MUT_NO_POST_CHECK
                   cpr_current(readers,&reader)&&
#ifdef EIF_163_PAIR_PICKUP
                   pair_hud_confirm(hud_lease)&&
#endif
#endif
                   UPR_HC2(mp_consume(reader.lifecycle,(uint32_t)frame->mode,(uint32_t)frame->owner,CAND_NOW(),&confirmed))&&confirmed==selected
#ifndef CPR_MUT_NO_POST_CHECK
                   &&cpr_current(readers,&reader)
#endif
                   ){
                    frame->chosen=selected;frame->commit=1;InterlockedIncrement64(&cand_presenter_corrected);
                }else{frame->record=NULL;InterlockedIncrement64(&cand_presenter_refused);}
                UPR_HPH(5)
            }
        } __finally {UPR_HUD_CONSUMER_ROW();--cand_presenter_depth;}
    } __finally {if(readers)cpr_leave(readers,&reader);}
}
/* Setup/owner-thread inspection only, never used by the presenter callback. */
static int cand_presenter_clean(void)
{
    DisFamily present={1,1,STARTUP_APPLIED_DORMANT,0,0,5};
    present.site=cand_presenter.reader.game+PSB_SITE;present.relay=cand_presenter.relay;
    return cand_presenter.setup.phase==STARTUP_APPLIED_DORMANT&&cand_presenter.setup.patch_may_exist&&
        cand_presenter.setup.resources_may_exist&&dis_pause_clean(&cand_presenter.pause)&&
        cand_presenter.commits==1&&cand_presenter.resumes==1&&cand_presenter.published_before_commit&&
        cand_presenter.original==cand_presenter.reader.game+PSB_TARGET&&psb_forward(&cand_presenter)==(void*)cand_presenter.original&&
        dis_families_disjoint(&cand_session.pickup,&present)&&dis_families_disjoint(&cand_session.active,&present);
}
#endif

/* ---------------- hook-time helpers (no logging) ---------------- */
static void record_guard(unsigned source,unsigned kind,const ExtraRegisterFrame* frame,uint64_t manager,uint64_t owner,uint64_t selection,uint64_t caller)
{
    cand_presentation_guard(); /* Withdraw even when another callback already recorded the first guard. */
    if(InterlockedCompareExchange(&cand.guard_record,1,0)!=0)return;
    cand.guard_source=source;cand.guard_kind=kind;cand.guard_thread=GetCurrentThreadId();cand.guard_time=GetTickCount64();
    cand.guard_manager=manager;cand.guard_owner=owner;cand.guard_selection=selection;cand.guard_caller=caller;
    if(frame)cand.guard_frame=*frame;
    InterlockedExchange(&cand.guard_record,2);
}
/* Fresh capture of the registered member for ONE query; the result is cached for the continuation callback of that same query only. */
static int cand_bridge_capture(void* user,ExtraSlotEvidence* evidence)
{
    ExtraPlatformCapture capture;(void)user;
    cand.query_capture_valid=0;
    if(InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0))return 0;
    if(!dis_capture_bound(&cand_session,&capture)||!capture.interaction_admissible||capture.evidence.parent!=capture.inventory.avatar){cand_presentation_guard();return 0;}
    cand.query_capture=capture;cand.query_capture_valid=1;*evidence=capture.evidence;return 1;
}
static int cand_read_selector(void* user,uint64_t row,uint32_t* out)
{(void)user;return binding_address(row,32)&&cand_api->read((uintptr_t)row+28,out,4)==0;}
static int cand_continuation_context(void* user,uint64_t record,unsigned kind,uint32_t selector)
{
    const ExtraPlatformCapture* c=&cand.query_capture;(void)user;
    if(!cand.query_capture_valid||record!=c->action.action.record){cand.query_capture_valid=0;return 0;}
    cand.query_capture_valid=0;                                                         /* one use per capture */
    if(kind==XR_CURRENT)return c->inventory.active_selector==selector;
    return u32at(c->action.row+(kind==XR_PENDING?20:4))==selector;
}
static int cand_script_context(void* user,uint64_t* out)
{
    uint32_t value;uint64_t pointer;(void)user;
    if(cand_api->read(cand_session.runtime.platform.game+0x347ce18,&pointer,8)||!binding_address(pointer,0x31274)||cand_api->read((uintptr_t)pointer+0x31270,&value,4))return 0;
    *out=pointer;return 1;
}
#if defined(EIF_163_PAIR_PICKUP) && defined(EIF_HOST1_ACQUISITION_CHANNEL)
static int ac_teammate_prepare(unsigned kind,ExtraRegisterFrame* frame,unsigned* result,unsigned* no_stop);
#endif
unsigned extra_runtime_prepare(unsigned kind,ExtraRegisterFrame* frame)
{
    unsigned result,missing_entry_only=0;XRQ_ENTER();   /* R421/R423: same line as the declaration so no later source line moves; opens the query-owned binding scope */
#ifdef EIF_163_PAIR_PICKUP
#ifdef EIF_HOST1_ACQUISITION_CHANNEL
    /* A teammate's row never reaches the local pair code or the global stop. */
    if(!ac_teammate_prepare(kind,frame,&result,&missing_entry_only))
#endif
    result=pair_bridge_prepare(kind,frame,&missing_entry_only);
#else
    ExtraBridgeRuntime runtime;
    dis_bridge_runtime(&cand_session,&runtime);                                         /* enabled only while the session is ACTIVE */
    runtime.capture=cand_bridge_capture;runtime.script_context=cand_script_context;runtime.read_selector=cand_read_selector;
    runtime.continuation_context=cand_continuation_context;runtime.extra_label=(uintptr_t)"ExtraTest";
    result=extra_runtime_query(&runtime,kind,frame);
#endif
    if(result==XR_TEMPORARY&&((kind!=XR_LABEL&&kind!=XR_DESIRED)||!extra_runtime_temporary[kind]))result=XR_REFUSE; /* EIF-SAMPLES-022/023: only the label and desired-member bridges own XR_TEMPORARY */ if(result==XR_REFUSE&&!missing_entry_only){record_guard(1,kind,frame,0,0,0,0);InterlockedExchange(&cand.bridge_failed,1);UPR_GUARD_NOTE(kind,frame);}
    XRQ_LEAVE();return result;
}
uint64_t extra_snapshot_enter(uint64_t manager,uint64_t owner,uint64_t caller)
{
    if(owner==(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0)&&manager==(uint64_t)InterlockedCompareExchange64(&cand.registered_manager,0,0)&&owner)
        {InterlockedIncrement(&cand.snapshot_pending);return 1;}
    (void)caller;
    return 0;
}
void extra_snapshot_leave(volatile LONG64* token)
{
    if(InterlockedExchange64(token,0))InterlockedDecrement(&cand.snapshot_pending);
}

EXCEPTION_DISPOSITION extra_snapshot_unwind(EXCEPTION_RECORD* exception,void* frame,
                                           CONTEXT* context,void* dispatcher)
{
    (void)context;
    (void)dispatcher;
    /* Matches the token slot in extra_snapshot_bridge.asm's allocated frame. */
    if(exception->ExceptionFlags&(EXCEPTION_UNWINDING|EXCEPTION_EXIT_UNWIND))
        extra_snapshot_leave((volatile LONG64*)((unsigned char*)frame+0xB0));
    return ExceptionContinueSearch;
}

/* ---------------- coordinator platform callbacks ---------------- */
static int cand_native_pin(uintptr_t address,const unsigned char* pin,unsigned size)
{unsigned char bytes[64];return size<=sizeof(bytes)&&!cand_api->read_code(address,bytes,size)&&!memcmp(pin,bytes,size);}
static int cand_snapshot(ExtraPlatformCapture* out){return dis_capture_bound(&cand_session,out);}
/* Fresh coherent capture for the coordinator. It deliberately does NOT require interaction_admissible: that predicate belongs to the request-time context check in cand_select, and
 * whether it holds in the middle of a native transition is unknown. It does refuse any capture taken while a hook already flagged a failure, and an owner/manager mismatch. */
static int cand_nsc_capture(void* user,NscCapture* out)
{
    ExtraPlatformCapture* c=&cand_nsc_platform;(void)user;
    cand_nsc_platform_valid=0;
    if(InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0))return 0;
    if(!dis_capture_bound(&cand_session,c)||c->evidence.parent!=c->inventory.avatar||c->evidence.owner.binding.owner!=c->inventory.avatar||c->evidence.owner.binding.manager!=c->inventory.roots[2]){cand_presentation_guard();return 0;}
    memset(out,0,sizeof(*out));out->evidence=c->evidence;out->selected=c->inventory.active_selector;out->held=c->inventory.held;
    out->record_known=1;out->mode=u32at(c->action.row+4);out->phase=u32at(c->action.row+16);out->pending=u32at(c->action.row+20);out->timer_bits=u32at(c->action.row+24);
    out->flag47=(u32at(c->action.flags+12)>>15)&1;cand_nsc_platform_valid=1;return 1;
}
static uint64_t cand_nsc_now(void* user){(void)user;return CAND_NOW();}
static unsigned cand_nsc_thread(void* user){(void)user;return GetCurrentThreadId();}
/* PROVISIONAL platform boundary for a native weapon-entry call while a request is outstanding (1 approve, 0 refuse). Every refusal stores the first failing line; nothing is relaxed.
 * The record it reads is the platform capture the coordinator JUST took for this same entry (cand_nsc_platform), so the two views cannot differ. */
static int cand_boundary(void* user,const NscCapture* nc,const NscEntryCall* call)
{
    const ExtraPlatformCapture* p=&cand_nsc_platform;const uintptr_t game=cand_session.runtime.platform.game;
    const NativeOwnedSelection* scoped=user?user:&cand_nsc;
    const unsigned deferred=scoped->state==NSC_WAITING_NATIVE;                        /* REQUESTING = entry made INSIDE the state entry (synchronous) */
    uint32_t outgoing_held;unsigned magnitude;(void)user;
    diag.pre_first_fail_line=0;diag.pre_valid=cand_nsc_platform_valid;
    if(cand_nsc_platform_valid){
        diag.pre_mode=nc->mode;diag.pre_phase=nc->phase;diag.pre_pending=nc->pending;diag.pre_timer_bits=nc->timer_bits;diag.pre_selector=nc->selected;diag.pre_held=nc->held;diag.pre_flag47=nc->flag47;
        diag.pre_settled=nc->evidence.settled?1u:0u;diag.pre_block=u32at(p->action.row+28);diag.pre_guard=p->action.global_guard?1u:0u;diag.pre_state_byte=p->action.state_byte?1u:0u;diag.pre_admissible=p->interaction_admissible?1u:0u;
    }
#define BOUNDARY_REQUIRE(test) do{if(!(test)){diag.pre_first_fail_line=(unsigned)__LINE__;return 0;}}while(0)
    BOUNDARY_REQUIRE(cand_nsc_platform_valid&&nc->held==p->inventory.held&&nc->selected==p->inventory.active_selector);
    BOUNDARY_REQUIRE(call->caller==game+0xb7d7e5);                                      /* the only caller seen for a native weapon entry (live: 9->3 return) */
    BOUNDARY_REQUIRE(cand_native_pin(game+0xb7d7d1,extra_apply_pin,sizeof(extra_apply_pin)));
    BOUNDARY_REQUIRE((uintptr_t)call->manager==p->inventory.roots[2]&&call->owner==p->inventory.avatar);
    BOUNDARY_REQUIRE(!p->action.global_guard&&!p->action.state_byte);
    outgoing_held=scoped->outgoing==extra_slot_selector(scoped->slot)?scoped->member:
        (scoped->outgoing>=1&&scoped->outgoing<=3?u32at(p->inventory.row+4*(scoped->outgoing-1)):0);
    BOUNDARY_REQUIRE(outgoing_held&&nc->selected==scoped->outgoing&&nc->held==outgoing_held);
    if(deferred){                                                                        /* HYPOTHESIS from old post-state snapshots; never observed at B7D7E5 before an apply */
        magnitude=nc->timer_bits&0x7fffffffu;
        BOUNDARY_REQUIRE(nc->mode==scoped->requested&&nc->pending==scoped->requested&&nc->phase==1&&nc->flag47==1&&magnitude<0x7f800000u);
    }
#undef BOUNDARY_REQUIRE
    return 1;
}

/* ---------------- native weapon entry: offered to the coordinator, never forwarded blindly ---------------- */
static void cand_selection_with_caller(void* manager,uint32_t owner,uint32_t selection,uint64_t native_caller)
{
    UssSelectWeaponFn original=(UssSelectWeaponFn)extra_select_original;NscEntryCall call;NscAdmission admission;unsigned before_state;NativeOwnedSelection* coordinator=NULL;
#ifdef EIF_163_PAIR_PICKUP
    unsigned paired=pair_apply(manager,owner,selection,native_caller);
    if(paired&&paired!=PAIR_APPLY_NATIVE_FORWARD)return;
    unsigned native_forward=paired==PAIR_APPLY_NATIVE_FORWARD;
#else
    unsigned native_forward=0;
#endif
    /* Matching native calls must withdraw before forwarding, including foreign-thread passthrough. */
    if(owner&&(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0)==owner&&
       (uint64_t)InterlockedCompareExchange64(&cand.registered_manager,0,0)==(uint64_t)(uintptr_t)manager)
        cand_presentation_before_effect();
    if(GetCurrentThreadId()!=cand_session.thread||!dis_selection_ready(&cand_session)){LAP_NOTE(LAP_D_CAND_FAST) PAIR_NATIVE_APPLY_CALL(native_forward,manager,owner,selection,native_caller,UPR_ORIG_CALL(UPR_P_APPLY_FAST,selection,LAP_ORIG(LAP_O_FAST,original(manager,owner,selection))));return;}
    if(!native_forward&&cand.nsc_ready){
        call.manager=(uint64_t)(uintptr_t)manager;call.owner=owner;call.selection=selection;call.caller=native_caller;
        coordinator=&cand_nsc;before_state=(unsigned)coordinator->state;
        admission=nsc_entry_begin(coordinator,&call);
        if(admission.disposition==NSC_DISP_ADMITTED_CONTEXT||admission.disposition==NSC_DISP_REFUSED){   /* the call belongs to the outstanding request: record it */
            diag_inc(&diag.entry_count);diag_inc(&diag.entry_seq);diag.entry_selection=selection;diag.entry_disposition=(unsigned)admission.disposition;diag.entry_reason=(unsigned)admission.reason;
            diag.entry_boundary=admission.boundary;diag.entry_before_state=before_state;diag.entry_ret=call.caller;diag.entry_forwarded=0;diag.entry_snapshot_refused=0;
        }
        if(admission.disposition==NSC_DISP_ADMITTED_CONTEXT){
            if(InterlockedCompareExchange(&cand.snapshot_pending,0,0)){      /* a hook saw the owner snapshot during the transition: fail closed BEFORE forwarding */
                diag.entry_snapshot_refused=1;nsc_entry_end(coordinator);
                LAP_NOTE(LAP_D_CAND_SNAPSHOT) record_guard(3,0,NULL,call.manager,owner,selection,call.caller);InterlockedExchange(&cand.bridge_failed,1);return;}
            diag.entry_forwarded=1;
            LAP_NOTE(LAP_D_CAND_ADMITTED) PAIR_NATIVE_APPLY_CALL(native_forward,manager,owner,selection,native_caller,UPR_ORIG_CALL(UPR_P_APPLY_ADMITTED,selection,LAP_ORIG(LAP_O_ADMITTED,original(manager,owner,selection))));                                      /* the game's own call, forwarded exactly once; completion is decided later from a FRESH capture */
            nsc_entry_end(coordinator);return;
        }
        if(admission.disposition==NSC_DISP_REFUSED){                                /* explicit refusal: NOT forwarded; the tick stops the candidate (risk: interrupted native transition) */
            LAP_NOTE(LAP_D_CAND_REFUSED) record_guard(3,(unsigned)admission.reason,NULL,call.manager,owner,selection,call.caller);InterlockedExchange(&cand.bridge_failed,1);return;}
    }
    /* Not part of an outstanding request. Rule kept from integration-2: once the slot is registered, a selection 9, or any selection while the extra is active, that no request admitted
     * is not forwarded blindly; it records a guard and stops the candidate. Everything else (ordinary selections, foreign owners) is forwarded natively. */
    if(!native_forward){   /* Native callback delegation uses no EIF selection permission. */
        /* 161: the rule is evaluated per REGISTRATION (departed_registration.h). With no committed departure it is exactly the historical rule. */
        unsigned disposition=eif_apply_disposition(cand_registry(),&CAND_SLOT,owner,selection);
        if(disposition==EIF_AD_GUARD){LAP_NOTE(LAP_D_CAND_GUARD) record_guard(4,0,NULL,(uint64_t)(uintptr_t)manager,owner,selection,native_caller);InterlockedExchange(&cand.bridge_failed,1);return;}
        if(disposition==EIF_AD_RETIRED_REFUSE){LAP_NOTE(LAP_D_CAND_RETIRED) record_guard(5,0,NULL,(uint64_t)(uintptr_t)manager,owner,selection,native_caller);++eif_retired_refusals;return;}   /* refused, NOT forwarded, candidate not poisoned */
    }
    LAP_NOTE(LAP_D_CAND_PASSTHROUGH) PAIR_NATIVE_APPLY_CALL(native_forward,manager,owner,selection,native_caller,UPR_ORIG_CALL(UPR_P_APPLY_PASSTHROUGH,selection,LAP_ORIG(LAP_O_PASSTHROUGH,original(manager,owner,selection))));
}

static void cand_selection_detour(void* manager,uint32_t owner,uint32_t selection)
{cand_selection_with_caller(manager,owner,selection,(uint64_t)(uintptr_t)_ReturnAddress());}
/* ---------------- tick-time (logging allowed here, never in hooks) ---------------- */
static void cand_log(const char* text,...)
{
    char line[640];va_list args;va_start(args,text);vsnprintf(line,sizeof(line),text,args);va_end(args);cand_api->log(cand_mod,"%s",line);
}
#include "eif_text_table.h"
#include "startup_stats_wait.h"
static const char* cand_ret_text(uint64_t address,char* out,size_t size)
{
    const uintptr_t game=cand_session.runtime.platform.game;const size_t span=cand_session.runtime.platform.game_size;
    if(game&&address>=game&&address-game<span)snprintf(out,size,"game+%llx",(unsigned long long)(address-game));else snprintf(out,size,"outside_game:%llx",(unsigned long long)(address&0xffff));
    return out;
}
static const char* cand_shape_text(void)   /* label of record words only; UNKNOWN when the extra read failed */
{
    if(!diag.post_capture_ok)return "UNKNOWN";
    if(diag.post_phase==1&&diag.post_pending==diag.post_request&&diag.post_selector!=diag.post_request)return "DEFERRED_SHAPE";
    if(diag.post_phase==0&&diag.post_selector==diag.post_request)return "IMMEDIATE_SHAPE";
    return "OTHER_SHAPE";
}
static const char* cand_nsc_state_name(NscState s)
{
    static const char* names[]={"IDLE","REQUESTING","WAITING_NATIVE","IN_NATIVE_ENTRY","COMMITTED","FAILED","RETIRED"};
    return (unsigned)s<sizeof(names)/sizeof(names[0])?names[s]:"UNKNOWN";
}
static const char* cand_nsc_reason_name(unsigned r)
{
    static const char* names[]={"OK","BAD_ARGUMENT","WRONG_THREAD","BUSY","NOT_BOUND","CAPTURE_FAILED","EPOCH","REGISTRATION","IDENTITY","BEGIN_REFUSED","CANCELLED","EXPIRED","UNEXPECTED_SHAPE","COMMIT_REFUSED",
        "RETIRED_BY_CALLER","ENTRY_NOT_OURS","ENTRY_NOT_OUTSTANDING","ENTRY_DUPLICATE","ENTRY_REENTRANT","ENTRY_SELECTION","BOUNDARY_UNKNOWN","BOUNDARY_REFUSED"};
    return r<sizeof(names)/sizeof(names[0])?names[r]:"UNKNOWN";
}
static const char* cand_disposition_name(unsigned d)
{
    static const char* names[]={"NOT_OURS","NOT_OUTSTANDING","ADMITTED_CONTEXT","REFUSED"};
    return d<sizeof(names)/sizeof(names[0])?names[d]:"UNKNOWN";
}
static void cand_diag_flush(void)
{
    char text[40];
    if(diag.post_seq!=diag.logged_post){
        diag.logged_post=diag.post_seq;
        cand_log("INVENTORY-CAND DIAG_POST_STATE request=%u extra_read_ok=%u shape=%s record_words_only=1 mode=%u phase=%u pending=%u timer_bits=%08x selector=%u held=%u flag47=%u settled=%u no_explicit_call=1",
            diag.post_request,diag.post_capture_ok,cand_shape_text(),diag.post_mode,diag.post_phase,diag.post_pending,diag.post_timer_bits,diag.post_selector,diag.post_held,diag.post_flag47,diag.post_settled);
    }
    if(diag.entry_seq!=diag.logged_entry){
        diag.logged_entry=diag.entry_seq;
        cand_log("INVENTORY-CAND DIAG_ENTRY n=%u selection=%u disposition=%s reason=%s boundary=%u before_state=%s forwarded=%u snapshot_refused=%u caller=%s",
            diag.entry_count,diag.entry_selection,cand_disposition_name(diag.entry_disposition),cand_nsc_reason_name(diag.entry_reason),diag.entry_boundary,
            cand_nsc_state_name((NscState)diag.entry_before_state),diag.entry_forwarded,diag.entry_snapshot_refused,cand_ret_text(diag.entry_ret,text,sizeof(text)));
        cand_log("INVENTORY-CAND DIAG_PRE_ENTRY valid=%u mode=%u phase=%u pending=%u timer_bits=%08x selector=%u held=%u flag47=%u settled=%u block=%u global_guard=%u state_byte=%u admissible=%u first_fail_line=%u hypothesis_only=1",
            diag.pre_valid,diag.pre_mode,diag.pre_phase,diag.pre_pending,diag.pre_timer_bits,diag.pre_selector,diag.pre_held,diag.pre_flag47,diag.pre_settled,diag.pre_block,diag.pre_guard,diag.pre_state_byte,diag.pre_admissible,diag.pre_first_fail_line);
    }
    if(cand.nsc_ready&&(diag.nsc_logged_state!=(unsigned)cand_nsc.state||diag.nsc_logged_reason!=(unsigned)cand_nsc.reason||diag.nsc_logged_sync!=cand_nsc.entries_sync||diag.nsc_logged_deferred!=cand_nsc.entries_deferred||
        diag.nsc_logged_refused!=cand_nsc.entries_refused||diag.nsc_logged_commits!=cand_nsc.commits||diag.nsc_logged_finish!=cand_nsc.finish_calls)){
        diag.nsc_logged_state=(unsigned)cand_nsc.state;diag.nsc_logged_reason=(unsigned)cand_nsc.reason;diag.nsc_logged_sync=cand_nsc.entries_sync;diag.nsc_logged_deferred=cand_nsc.entries_deferred;
        diag.nsc_logged_refused=cand_nsc.entries_refused;diag.nsc_logged_commits=cand_nsc.commits;diag.nsc_logged_finish=cand_nsc.finish_calls;
        cand_log("INVENTORY-CAND DIAG_NSC state=%s reason=%s requests=%u sync_entries=%u deferred_entries=%u refused_entries=%u commits=%u finish_calls=%u extra_active=%u",
            cand_nsc_state_name(cand_nsc.state),cand_nsc_reason_name((unsigned)cand_nsc.reason),cand_nsc.requests,cand_nsc.entries_sync,cand_nsc.entries_deferred,cand_nsc.entries_refused,cand_nsc.commits,cand_nsc.finish_calls,CAND_SLOT.active);
    }
}
static const char* cand_reason_name(DisReason r)
{
    static const char* names[]={"OK","BAD_ARGUMENT","STARTUP","WRONG_THREAD","RETIRED","NOT_MISSION","NOT_BOUND","EPOCH","REGISTRATION","CAPTURE_FAILED","IDENTITY","NATIVE_NOT_READY","BIND_FAILED","ARM_FAILED","ALREADY_ATTEMPTED"};
    return (unsigned)r<sizeof(names)/sizeof(names[0])?names[r]:"UNKNOWN";
}
static void cand_stop(const char* reason)
{
    int drained;
    if(cand.stopped)return;
    cand_presentation_guard();
#ifdef USS_PRESENTATION_LIFECYCLE
    if(InterlockedCompareExchange(&cand_presentation_initialized,0,0)&&GetCurrentThreadId()==cand_presentation.thread)
        {(void)mp_retire(&cand_presentation,GetCurrentThreadId());(void)mps_shutdown(&cand_member_session,GetCurrentThreadId());}
#endif
    cand_diag_flush();
    if(cand.nsc_ready&&nsc_outstanding(&cand_nsc))nsc_retire(&cand_nsc,NSC_RETIRED,NSC_RETIRED_BY_CALLER);   /* software stop only: no native effect is reversed */
    cand.stopped=1;drained=dis_retire(&cand_session);
    cand_log("INVENTORY-CAND STOP reason=%s drained=%d storage_reusable=%u no_retry=1 context_retained_process_long=1 native_effects_not_reversed=1",reason,drained,dis_storage_reusable(&cand_session));
}
#ifdef USS_PRESENTATION_PRODUCER
static int cand_presentation_read(void* user,uint64_t at,void* out,unsigned bytes)
{(void)user;return cand_api->read((uintptr_t)at,out,bytes)==0;}
/* Owner-side only. Independent captures bracket native presence and pins; the
 * consumer receives atomics, never this mutable capture/table diagnostic state. */
static int cand_presentation_refresh(unsigned force)
{
 NscCapture before,after;PresentationMemberQuery query={0};PrpSample sample;
 uint64_t started=CAND_NOW(),finished;int admitted;
 if(!InterlockedCompareExchange(&cand_presentation_initialized,0,0)||GetCurrentThreadId()!=cand_presentation.thread)return 0;
 if(cand.stopped||atomic_load(&cand_presentation.blocked)||atomic_load(&cand_presentation.retired)){
  cand_producer.reason=CPP_BLOCKED;return 0;
 }
 /* Retained storage is not active publication authority. A committed departure
  * closes this registration; do not recapture its former attached member. */
 if(eif_state_retired(cand_registry(),&CAND_SLOT)){
  cand_producer.reason=CPP_RETIRED;return 0;
 }
 if(!dis_selection_ready(&cand_session)||nsc_outstanding(&cand_nsc)||CAND_ENTRY.active||!CAND_SLOT.active){
  cand_presentation_before_effect();cand_producer.reason=CPP_TRANSITION;return 0;
 }
 if(!force&&cand_producer.attempted&&started>=cand_producer.attempted_at&&started-cand_producer.attempted_at<CAND_PRESENTATION_REFRESH_MS)return 0;
 cand_producer.attempted=1;cand_producer.attempted_at=started;
 sample=prp_sample(&cand_presentation.publication);
 if(!cand_nsc_capture(NULL,&before)){cand_presentation_guard();cand_producer.reason=CPP_CAPTURE;return 0;}
 if(before.selected!=EIF163_EXTRA_SELECTOR||before.held!=cand_member()||!extra_slot_current(&CAND_SLOT,&before.evidence)){
  cand_presentation_before_effect();cand_producer.reason=CPP_POLICY;return 0;
 }
 admitted=pna_check(cand_presentation_read,NULL,cand_session.runtime.platform.game,cand_session.runtime.platform.game_size,
  before.evidence.member.entity,binding_u64(before.evidence.descriptor),&cand_producer.native);
 if(!cand_nsc_capture(NULL,&after)){cand_presentation_guard();cand_producer.reason=CPP_CAPTURE;return 0;}
 if(before.selected!=after.selected||before.held!=after.held||memcmp(&before.evidence,&after.evidence,sizeof(before.evidence))||
    !extra_slot_current(&CAND_SLOT,&after.evidence)){
  cand_presentation_guard();cand_producer.reason=CPP_DRIFT;return 0;
 }
 if(!admitted){cand_presentation_before_effect();cand_producer.reason=CPP_NATIVE_REFUSED;return 0;}
 finished=CAND_NOW();
 if(finished<started||finished-started>CAND_PRESENTATION_AGE_MS){cand_presentation_before_effect();cand_producer.reason=CPP_EXPIRED;return 0;}
 query.mode=query.selected=after.selected;query.owner=after.evidence.owner.binding.owner;query.held=after.held;
 query.thread=GetCurrentThreadId();query.session_ready=(unsigned)dis_selection_ready(&cand_session);
 query.epoch=cand_session.epoch_cell;query.registration=CAND_SLOT.registration;
 query.captured_tick=started;query.now_tick=finished;query.max_age_ticks=CAND_PRESENTATION_AGE_MS;
 if(!mp_publish(&cand_presentation,sample,&after.evidence,&query,1)){cand_producer.reason=CPP_POLICY;return 0;}
 if(cand_producer.published!=UINT32_MAX)++cand_producer.published;cand_producer.reason=CPP_READY;return 1;
}
static void cand_presentation_log(void)
{
 if(cand_producer.reason==cand_producer.logged_reason&&!!cand_producer.published==!!cand_producer.logged_published)return;
 cand_log("INVENTORY-CAND PRESENTATION reason=%u native_reason=%u native_reads=%u native_bytes=%u publications=%u blocked=%u refresh_ms=%u age_ms=%u provisional=1",
  cand_producer.reason,cand_producer.native.reason,cand_producer.native.reads,cand_producer.native.bytes,cand_producer.published,
  atomic_load(&cand_presentation.blocked),CAND_PRESENTATION_REFRESH_MS,CAND_PRESENTATION_AGE_MS);
 cand_producer.logged_reason=cand_producer.reason;cand_producer.logged_published=cand_producer.published;
}
#endif
static unsigned cand_foreground(void){DWORD pid=0;HWND window=GetForegroundWindow();if(!window)return 0;GetWindowThreadProcessId(window,&pid);return pid==GetCurrentProcessId();}
static unsigned cand_key(int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;}
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
static int lw_install(uintptr_t,size_t);
#endif
static void stg_install(uintptr_t,size_t);static void stg_report(void); /* slot_get.inc */
static int cand_install_hooks(void)
{
    ExtraHookSite sites[11];ExtraBridgeRuntime scratch={0};unsigned i;
    void* detours[11]={(void*)extra_out_bridge,(void*)extra_in_bridge,(void*)extra_label_bridge,(void*)extra_action_bridge,(void*)extra_desired_bridge,(void*)extra_current_bridge,(void*)extra_pending_bridge,(void*)extra_apply_current_bridge,(void*)extra_apply_requested_bridge,(void*)cand_selection_detour,(void*)extra_snapshot_bridge};
    const ExtraPlatformReader* p=&cand_session.runtime.platform;uint32_t pe,stamp,size;unsigned short mz;
    if(GetModuleHandleW(L"utility_support_slot.dll")||GetModuleHandleW(L"uss_gameplay.dll")){cand_log("INVENTORY-CAND REFUSED USS is loaded; no hooks installed");return 0;}
    if(p->exe_size!=EXTRA_EXE_SIZE||cand_api->read(p->exe,&mz,2)||mz!=0x5a4d||cand_api->read(p->exe+0x3c,&pe,4)||pe>4096||
       cand_api->read(p->exe+pe+8,&stamp,4)||stamp!=EXTRA_EXE_STAMP||cand_api->read(p->exe+pe+24+56,&size,4)||size!=EXTRA_EXE_SIZE)return 0;
    cand_hooks.api=cand_api;cand_hooks.mod=cand_mod;cand_hooks.game=p->game;cand_hooks.game_size=p->game_size;
    for(i=0;i<11;++i){sites[i].address=p->game+extra_site_rvas[i];sites[i].pin=extra_site_pins[i];sites[i].size=extra_site_sizes[i];sites[i].detour=detours[i];
        sites[i].original=i<XR_BRIDGE_COUNT?&extra_runtime_original[i]:i==XR_BRIDGE_COUNT?&extra_select_original:&extra_snapshot_original;}
    for(i=0;i<XR_BRIDGE_COUNT;++i){extra_runtime_continue[i]=(void*)(p->game+extra_continue_rvas[i]);extra_runtime_refuse[i]=(void*)(p->game+extra_refuse_rvas[i]);extra_runtime_temporary[i]=extra_temporary_rvas[i]?(void*)(p->game+extra_temporary_rvas[i]):NULL;}
    /* The scratch runtime only carries the install gate; the hooks consult the SESSION, so they stay native-forwarding until it is ACTIVE. */
    {
        int ok=extra_sdk_install(&scratch,&cand_install,&cand_hooks,sites,11);
        if(ok)stg_install(p->game,p->game_size); /* refused: added slots read as empty to the game, as for any slot it does not know */
#if defined(EIF_TMP_PREPICKUP)&&defined(EIF_EQUIPMENT_WHEEL)&&defined(EIF_163_PAIR_PICKUP)&&!UPR_HUD_DRAW
        /* EIF-SAMPLES-022: ONE startup plan. The managed registrations above (including XR_IN/XR_LABEL/XR_PENDING, which now also route the admitted
         * temporary) and the remaining disjoint private windows are coordinated here, once, by the original provider startup. Readiness is published
         * only inside pair_tmp_startup_plan, only after both halves succeeded. A refusal leaves the managed hooks forwarding-only and nothing published. */
        (void)pair_tmp_startup_plan(ok,cand_install.installed_mask,cand_install.ready,p->game,p->game_size);
#endif
        return ok;
    }
}
/* HellForge moves the game's projectile list from the same loop that installs its own hooks, and the ship's first stats pass
 * crashes if a mod's projectile is not in the moved list yet. Our gameplay hooks take turns with that loop, so they wait
 * until the list is ready. The event never comes if HellForge refuses the list; the ship or a mission is late enough to
 * install them anyway. No gameplay needs them before a mission. */
static volatile LONG cand_projectiles_ready;
static int cand_projectiles_listening; /* the event is registered, so the flag above will be set */
static void cand_projectiles_event(HfMod* mod,HfEvent event,void* user)
{(void)mod;(void)user;if(event==HF_EVENT_PROJECTILES_READY)InterlockedExchange(&cand_projectiles_ready,1);}
static int cand_hooks_due(HfMod* mod)
{
    uint32_t state;
    if(InterlockedCompareExchange(&cand_projectiles_ready,0,0))return 1;
    state=cand_api->game_state(mod);
    return state==HF_STATE_SHIP||state==HF_STATE_MISSION||state==HF_STATE_PREPARE_MISSION;
}
static void cand_activate_if_bound(void)
{
    DisReason why;ExtraPlatformCapture capture;NscOps ops={0};
    if(cand.attempted_activation||cand.stopped||cand_session.runtime.adapter.transaction.phase!=DP_BOUND)return;
#ifdef USS_PRESENTATION_BINDING
    if(!cand_presenter_clean()){cand_stop("PRESENTATION_STARTUP_NOT_CLEAN");return;}
#endif
    cand.attempted_activation=1;                                                        /* ONE attempt: no retry */
    why=dis_activate(&cand_session);
    if(why!=DIS_OK){cand_log("INVENTORY-CAND ACTIVATION refused reason=%s no_retry=1",cand_reason_name(why));cand_stop("ACTIVATION_REFUSED");return;}
    if(!dis_capture_bound(&cand_session,&capture)||!capture.self_peer){cand_stop("SELF_PEER");return;}
    cand.self_peer=capture.self_peer;
    InterlockedExchange64(&cand.registered_manager,(LONG64)CAND_SLOT.evidence.owner.binding.manager);
    InterlockedExchange(&cand.registered_owner,(LONG)CAND_SLOT.evidence.owner.binding.owner);
    ops.capture=cand_nsc_capture;ops.now=cand_nsc_now;ops.thread=cand_nsc_thread;ops.pre_entry_boundary=cand_boundary;
    if(!nsc_init(&cand_nsc,&CAND_SLOT,&CAND_ENTRY,&ops,cand_session.thread,cand_session.epoch_cell,CAND_REQUEST_TIMEOUT_MS)){cand_stop("COORDINATOR_INIT");return;}
#ifdef USS_PRESENTATION_LIFECYCLE
    /* Frozen authority comes from this registration, never from a published payload. */
    if(!imr_domain_init(&cand_inventory_domain,cand_session.thread,cand_session.epoch_cell)||
       !imr_init(cand_registry(),&cand_inventory_domain,&capture.evidence.owner)||
       !mps_bind(&cand_member_session,cand_registry(),cand_session.thread,cand_session.epoch_cell)||
       !mp_init(&cand_presentation,&cand_member_session,cand_session.thread,EIF163_EXTRA_SELECTOR,1000)||
       !mp_bind(&cand_presentation,&CAND_SLOT,&CAND_ENTRY,&capture.evidence)){
        cand_stop("PRESENTATION_BIND");return;
    }
    if(active_call_note_registration(cand_registry(),&cand_presentation.handle)!=ACB_DONE){cand_stop("ACTIVE_REGISTRY_BIND");return;}
#ifdef HIC_PICKUP_COMPLETION
    /* Associate while the full registration is live; a release receipt alone
     * cannot recover the registry object's identity afterward. */
    if(!hpc_associate_bound(&capture.evidence)){cand_stop("PICKUP_REGISTRY_BIND");return;}
#endif
    InterlockedExchange(&cand_presentation_initialized,1);
    /* A guard concurrent with initialization must not be forgotten. No publication exists yet. */
    if(InterlockedCompareExchange(&cand.guard_record,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0)||
       InterlockedCompareExchange(&cand.snapshot_pending,0,0)){        cand_stop("PRESENTATION_BIND_GUARD");return;}
#ifdef USS_PRESENTATION_BINDING
    if(!cpr_init(&cand_presenter_readers,cand_session.thread)||
       !cpr_open(&cand_presenter_readers,&cand_presentation,cand_session.thread,cand_session.epoch_cell,CAND_SLOT.registration)){
        cand_stop("PRESENTATION_READER_BIND");return;
    }
#endif
#endif
    cand.nsc_ready=1;cand.activation_ok=1;
    cand_log("INVENTORY-CAND ACTIVE epoch=%llu registration=%llu owner=%u member=%u hooks=%u startup_clean=1 manual_selection=4 no_automatic_selection=1 native_first=1 request_timeout_ms=%u",
        (unsigned long long)cand_session.epoch_cell,(unsigned long long)CAND_SLOT.registration,CAND_SLOT.evidence.owner.binding.owner,CAND_SLOT.evidence.member.entity,cand.hooks_ok,CAND_REQUEST_TIMEOUT_MS);
}
/* Fill the post-state diagnostic from the capture the coordinator took in nsc_state_returned (no extra read). Failure is recorded as unknown and changes no flow. */
static void cand_diag_post_state(uint32_t requested)
{
    const ExtraPlatformCapture* c=&cand_nsc_platform;
    diag.post_request=requested;diag.post_capture_ok=0;
    if(cand_nsc_platform_valid){
        diag.post_capture_ok=1;diag.post_mode=u32at(c->action.row+4);diag.post_phase=u32at(c->action.row+16);diag.post_pending=u32at(c->action.row+20);
        diag.post_timer_bits=u32at(c->action.row+24);diag.post_selector=c->inventory.active_selector;diag.post_held=c->inventory.held;
        diag.post_flag47=(u32at(c->action.flags+12)>>15)&1;diag.post_settled=c->evidence.settled?1u:0u;
    }
    diag_inc(&diag.post_seq);
}
/* ONE controlled manual switch between selector 3 (ordinary) and 9 (extra). The request is armed, the NATIVE code enters the weapon function (inside the state entry or later),
 * and completion is recorded only by the coordinator from a fresh capture. This function never calls 9AAA50. */
static int cand_equip_prepare(uint32_t requested,void** state_record)
{
#ifdef EIF_163_PAIR_PICKUP
    return pair_equip_prepare(requested,state_record);
#else
    ExtraPlatformCapture before={0};uint32_t outgoing_expected_held;const uintptr_t game=cand_session.runtime.platform.game;NscReason why;
    if(!ro_owner_thread())return 0;
    if(!state_record)return 0;*state_record=NULL;
    if((!cand.activation_ok&&!cand.nsc_ready)||cand_current_nsc!=&cand_initial_nsc){if(eif_successor_activate()!=ESA_ENABLED){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=SESSION_NOT_ACTIVE");return 0;}}
    if(!dis_selection_ready(&cand_session)||!cand.activation_ok||!cand.nsc_ready){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=SESSION_NOT_ACTIVE");return 0;}
    if(cand.stopped||nsc_outstanding(&cand_nsc)||(cand_nsc.state!=NSC_IDLE&&cand_nsc.state!=NSC_COMMITTED)||CAND_ENTRY.active||InterlockedCompareExchange(&cand.snapshot_pending,0,0)||InterlockedCompareExchange(&cand.bridge_failed,0,0)){
        cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=BUSY nsc_state=%s entry_active=%u",cand_nsc_state_name(cand_nsc.state),CAND_ENTRY.active);return 0;}
    if(!hic_equip_snapshot(&before)||!before.evidence.settled||!before.interaction_admissible){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=NOT_SETTLED_OR_CAPTURE settled=%u",before.evidence.settled);return 0;}
    if(requested!=EIF163_EXTRA_SELECTOR)return 0;
    if(before.inventory.active_selector==EIF163_EXTRA_SELECTOR&&before.inventory.held==cand_member())return 0;
    outgoing_expected_held=before.inventory.active_selector>=1&&before.inventory.active_selector<=3?u32at(before.inventory.row+4*(before.inventory.active_selector-1)):0;   /* 3->9 needs the ordinary support held; 9->3 needs the extra held */
    if((before.inventory.active_selector<1||before.inventory.active_selector>3)||before.inventory.held!=outgoing_expected_held||!outgoing_expected_held){
        cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=CONTEXT selected=%u held=%u requested=%u",before.inventory.active_selector,before.inventory.held,requested);return 0;}
    if(!cand_native_pin(game+0xa93e90,extra_state_pin,sizeof(extra_state_pin))){cand_stop("STATE_PIN");return 0;}
    cand_presentation_before_effect(); /* Before request mutates selection metadata or calls native state entry. */
    why=nsc_request(&cand_nsc,requested);
    if(why!=NSC_OK){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=REQUEST_%s",cand_nsc_reason_name((unsigned)why));if(why!=NSC_BUSY&&why!=NSC_WRONG_THREAD)cand_stop("SELECTION_PREFLIGHT");return 0;}
    diag.entry_count=0;diag.entry_forwarded=0;diag.entry_snapshot_refused=0;diag.pre_valid=0;diag.pre_first_fail_line=0;   /* the entry record is per request */
    cand_log("INVENTORY-CAND STATE_ENTERED requested=%u member=%u outgoing=%u native_first=1 no_explicit_weapon_call=1",requested,cand_member(),CAND_ENTRY.outgoing);
    *state_record=(void*)before.action.action.record;return 1;
#endif
}
static void cand_equip(uint32_t requested)
{
#ifdef EIF_163_PAIR_PICKUP
 pair_equip(requested);
#else
 const uintptr_t game=cand_session.runtime.platform.game;NscReason why;void* state_record=NULL;NativeOwnedSelection* coordinator;
 if(!ro_owner_thread())return;
 if(eif_successor_input_busy())return; /* No SDK snapshot before CHECKING reentry refusal. */
 /* Already-admitted work belongs to its pending handler, not fresh activation. */
 if(cand.activation_ok&&cand.nsc_ready&&hic_equip_pending(requested))return;
 if((!cand.activation_ok&&!cand.nsc_ready)||cand_current_nsc!=&cand_initial_nsc){if(eif_successor_activate()!=ESA_ENABLED){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=SESSION_NOT_ACTIVE");return;}}
 if(!dis_selection_ready(&cand_session)||!cand.activation_ok||!cand.nsc_ready){cand_log("INVENTORY-CAND SELECT_NOT_ENTERED reason=SESSION_NOT_ACTIVE");return;}
 if(hic_equip_pending(requested))return;
 if(!cand_equip_prepare(requested,&state_record))return;
 coordinator=&cand_nsc;

#ifdef EIF_TEST_STATE_TARGET
 {UssSelectStateFn state_call=EIF_TEST_STATE_TARGET(game+0xa93e90);state_call(state_record,requested,0);}
#else
    ((UssSelectStateFn)(game+0xa93e90))(state_record,requested,0);
#endif

    why=nsc_state_returned(coordinator);
    cand_diag_post_state(requested);                                                    /* record words from the capture nsc_state_returned just took */
    if(why==NSC_OK&&cand_nsc.state==NSC_COMMITTED)
        cand_log("INVENTORY-CAND SELECT_RETURNED requested=%u extra_active=%u route=SYNCHRONOUS_NATIVE_ENTRY completion_recorded_from_fresh_capture=1; visual result unverified",requested,CAND_SLOT.active);
    else if(why==NSC_OK&&cand_nsc.state==NSC_WAITING_NATIVE)
        cand_log("INVENTORY-CAND SELECT_PENDING requested=%u extra_active=%u waiting_for_native_weapon_entry=1 deadline_ms=%u no_explicit_call=1",requested,CAND_SLOT.active,CAND_REQUEST_TIMEOUT_MS);
    else if(why==NSC_CANCELLED)
        cand_log("INVENTORY-CAND SELECT_CANCELLED requested=%u native_state_entry_did_not_start_the_transition=1 extra_active=%u",requested,CAND_SLOT.active);
    else{cand_log("INVENTORY-CAND SELECT_FAILED requested=%u reason=%s",requested,cand_nsc_reason_name((unsigned)why));cand_stop("SELECTION_STATE_RETURN");}
#endif
}
#ifdef EIF_LAB_REMOVAL_ONCE
static unsigned eif_owner_pickup_successor(unsigned mission);
static unsigned eif_owner_post_return_release(unsigned mission);   /* 180: defined with the owner removal sources included later in this unit */
#endif
#ifdef EIF_EQUIPMENT_WHEEL
void ewn_flush(void);
#ifdef EIF_ART_PROBE
void ewa_tick(HfMod* mod,const HfApi* api);
#endif
#ifdef EIF_MANUAL_DROP
void mdn_flush(void);
#endif
#endif
#ifdef EIF_FRAME_CONTEXT_PREPARATION
static void ngr_wield_tick(void);
#endif
#ifdef EIF_UTILITY_COPIES
static void utility_copies_scan(const HfApi*,HfMod*); /* utility_copies.inc */
#endif
#ifdef EIF_HOLSTER_TUNING
static void hsp_tuning_tick(void); /* holster_tuning.inc */
#endif
#ifdef EIF_INPUT_PRESS_LOG
static void ipl_tick(unsigned,uint64_t,unsigned); /* input_press_log.inc */
#endif
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
static void srg_report(void); /* samples_restart.inc */
#endif
#ifdef EIF_PDA_HIDE
static int pda_active(void);
static void pda_tick(int,int,uint64_t); /* pda_hide.inc */
#endif
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
static void dtw_tick(void);
static int dtw_install(uintptr_t,size_t);
#endif
#ifdef EIF_SHIP_NOTICE
#define notice_log cand_log
#include "notice_hellforge.inc"
#undef notice_log

static void cand_notice_fixture_tick(void)
{
#ifdef EIF_NOTICE_PRIVATE_FIXTURE
    static int seeded;
#endif
    nh_api = cand_api;
    nh_mod = cand_mod;
#ifdef EIF_NOTICE_PRIVATE_FIXTURE
    if (!seeded) {
        seeded = 1;
        nh_fake_reports();
    }
#endif
    HfSession session = {0};
    session.role = UINT32_MAX;
    cand_api->session(cand_mod, &session);
    DWORD window_process = 0;
    HWND foreground = GetForegroundWindow();
    if (foreground) GetWindowThreadProcessId(foreground, &window_process);
    notice_tick(GetTickCount64(), session.role != HF_SESSION_SOLO &&
                session.role != HF_SESSION_HOST, 0, window_process == GetCurrentProcessId());
}
#ifdef EIF_SHIP_STARTUP_NOTICE
static void cand_notice_startup_tick(void)
{
    static int submitted;
    nh_api = cand_api;
    nh_mod = cand_mod;
    if (!nh_ui_ready()) return;

    AcquireSRWLockExclusive(&nh_lock);
    if (!submitted && nl_add(&nh_list, NL_START_FAILED, NULL, NULL, NULL))
        submitted = 1;
    ReleaseSRWLockExclusive(&nh_lock);

    cand_notice_fixture_tick();
}
#endif
#endif
static void cand_tick(HfMod* mod,float dt,void* user)
{
    unsigned mission;LONG startup=InterlockedCompareExchange(&cand_startup_state,0,0);(void)user;
#ifndef EIF_163_PAIR_PICKUP
    unsigned f10,f12;
#endif
    if(startup==0||startup==3)return;       /* startup unfinished, or an unresolved held-handle result: no SDK use, no logging, no input */
#if defined(EIF_SHIP_NOTICE) && defined(EIF_SHIP_STARTUP_NOTICE)
    if(startup==2)cand_notice_startup_tick();
#ifdef EIF_SHIP_TERMINAL_NOTICE
    if(startup==1)cand_notice_fixture_tick();
#endif
#elif defined(EIF_SHIP_NOTICE)
    cand_notice_fixture_tick();
#endif
#ifdef EIF_SHIP_TERMINAL_NOTICE
    EifTerminalNotice terminal={0};
#endif
#ifdef EIF_UTILITY_COPIES
    utility_copies_scan(cand_api,mod);      /* once, in a mission, before the first pickup */
#endif
#ifdef EIF_HOLSTER_TUNING
    hsp_tuning_tick();                      /* private tuning build only */
#endif
    eif_text_report(cand_log);
#ifdef EIF_PDA_HIDE
    /* Before the owner check below: a joined player has teammates to draw and no items of their own. */
    if(pda_active())pda_tick(cand_api->game_state(mod)==HF_STATE_MISSION,cand.stopped!=0,GetTickCount64());
#endif
#ifdef EIF_INPUT_PRESS_LOG
    ipl_tick(cand_api->game_state(mod)==HF_STATE_MISSION,GetTickCount64(),CAND_FOREGROUND()!=0); /* reads and logs only */
#endif
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
    srg_report();
#endif
#ifdef EIF_EQUIPMENT_WHEEL
    ewn_flush();
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
    dtw_tick();
#endif
#ifdef EIF_ART_PROBE
    ewa_tick(mod,cand_api);
#endif
#ifdef EIF_MANUAL_DROP
    mdn_flush();
#endif
#endif
#ifdef USS_PRESENTATION_LIFECYCLE
    if(!cand.stopped&&InterlockedCompareExchange(&cand_presentation_initialized,0,0)&&
       (
#ifndef EIF_SPLIT_RESIDENT_OWNER
        cand_api->game_state(mod)!=HF_STATE_MISSION||
#else
        (!eif_successor_armed()&&cand_api->game_state(mod)!=HF_STATE_MISSION)||
#endif
        cand_session.runtime.retired||InterlockedCompareExchange(&cand_session.retired,0,0)))
        cand_stop("PRESENTATION_SESSION_ENDED"); /* Withdraw before session tick retires borrowed state. */
#endif
#ifdef EIF_SPLIT_RESIDENT_OWNER
    cand_session.runtime.resident_owner=eif_successor_armed()&&eif_actor_requested()!=0;
#endif
    if(InterlockedCompareExchange(&cand.snapshot_pending,0,0)&&
       !InterlockedCompareExchange(&cand.bridge_failed,0,0)&&
       InterlockedCompareExchange(&cand.guard_record,0,0)!=2)return;
    dis_tick(mod,dt,&cand_session);
    if(!dpr_owner(&cand_session.runtime))return;
    if(!cand.hooks_ok&&!cand_install.attempted&&InterlockedCompareExchange(&cand_startup_state,0,0)==1&&InterlockedCompareExchange(&cand_game_code_ready,0,0)&&cand_hooks_due(mod)){
        cand.hooks_ok=cand_install_hooks()?1:0;
        cand_log("INVENTORY-CAND HOOKS installed=%u sites=11 dormant_until_active=1 native_forwarding=1 projectiles_ready=%ld",cand.hooks_ok,InterlockedCompareExchange(&cand_projectiles_ready,0,0));
    }
    {   /* One stop decision for every hook-side failure: a recorded first guard, or a bare bridge/snapshot flag. */
        unsigned guard=InterlockedCompareExchange(&cand.guard_record,0,0)==2;
        unsigned flagged=InterlockedCompareExchange(&cand.bridge_failed,0,0)!=0;
        if(!cand.stopped&&(guard||flagged)){
            if(guard)cand_log("INVENTORY-CAND FIRST_GUARD source=%u kind=%u thread=%u manager=%llx owner=%llu selection=%llu caller=%llx snapshot=%ld bridge=%ld",
                cand.guard_source,cand.guard_kind,cand.guard_thread,(unsigned long long)cand.guard_manager,(unsigned long long)cand.guard_owner,(unsigned long long)cand.guard_selection,
                (unsigned long long)cand.guard_caller,InterlockedCompareExchange(&cand.snapshot_pending,0,0),InterlockedCompareExchange(&cand.bridge_failed,0,0));
#ifdef EIF_SHIP_TERMINAL_NOTICE
            if(startup==1&&guard&&cand.guard_source==1&&cand.guard_kind==XR_CURRENT)
                cand_terminal_capture(&terminal);
#endif
            cand_stop(guard?"SNAPSHOT_OR_BRIDGE_GUARD":"BRIDGE_OR_SNAPSHOT_FLAG");
        }
    }
    if(cand.nsc_ready&&!cand.stopped&&nsc_outstanding(&cand_nsc)){   /* waiting request: expire, or commit from a fresh capture; a failed tick capture fails closed */
        (void)nsc_tick(&cand_nsc);
        if(cand_nsc.state==NSC_FAILED||cand_nsc.state==NSC_RETIRED){cand_diag_flush();cand_log("INVENTORY-CAND NATIVE_REQUEST_ENDED state=%s reason=%s",cand_nsc_state_name(cand_nsc.state),cand_nsc_reason_name((unsigned)cand_nsc.reason));cand_stop("NATIVE_REQUEST_FAILED");}
    }
    cand_diag_flush();
    stg_report();
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
    if(eif_actor_requested())eif_actor_owner_tick();
    else
#endif
    cand_activate_if_bound();
#ifdef EIF_SHIP_TERMINAL_NOTICE
    cand_terminal_finish(&terminal);
#endif
#ifdef USS_PRESENTATION_PRODUCER
    (void)cand_presentation_refresh(0);cand_presentation_log();
#ifdef EIF_FRAME_CONTEXT_PREPARATION
    ngr_wield_tick(); /* after registration and presentation for this tick */
#endif
#ifdef USS_PRESENTATION_BINDING
    {
        LONG64 corrected=InterlockedCompareExchange64(&cand_presenter_corrected,0,0);
        LONG64 refused=InterlockedCompareExchange64(&cand_presenter_refused,0,0);
        LONG seen=InterlockedCompareExchange(&cand_presenter_seen,0,0);
        if(seen!=cand_presenter_logged_seen||(!cand_presenter_logged_corrected&&corrected)||refused!=cand_presenter_logged_refused){
            uint64_t recent=(uint64_t)InterlockedCompareExchange64(&cand_presenter_recent_context,0,0);
            cand_log("INVENTORY-CAND PRESENTER_CONTEXT seen=%ld recent_owner=%u recent_mode=%u diagnostic_only=1",seen,(uint32_t)(recent>>32),(uint32_t)recent);
            cand_log("INVENTORY-CAND PRESENTER calls=%llu corrected=%llu refused=%llu nested=%llu no_callback_capture=1",
                (unsigned long long)InterlockedCompareExchange64(&cand_presenter_calls,0,0),(unsigned long long)corrected,
                (unsigned long long)refused,(unsigned long long)InterlockedCompareExchange64(&cand_presenter_nested,0,0));
            cand_presenter_logged_corrected=corrected;cand_presenter_logged_refused=refused;cand_presenter_logged_seen=seen;
        }
    }
#endif
#endif
    mission=cand_api->game_state(mod)==HF_STATE_MISSION;
#ifdef EIF_LAB_REMOVAL_ONCE
    eif_removal_owner_tick(mission);
#endif
    if(mission)hic_auto_pickup();
#ifdef EIF_LAB_REMOVAL_ONCE
    /* 180: the release-only caller runs LAST among the removal steps of a tick, i.e. strictly after the native funnel of any earlier dispatch has returned to the game. */
    (void)eif_owner_post_return_release(mission);
    (void)eif_owner_pickup_successor(mission);
#endif
#ifdef EIF_163_PAIR_PICKUP
    psh_retire_tick();
    pair_tick();
#else
    if(!CAND_FOREGROUND()){cand.key_f10=1;cand.key_f12=1;return;}
    f10=CAND_KEY(VK_F10);f12=CAND_KEY(0x34);
    if(mission&&f10&&!cand.key_f10&&!cand.arm_attempted){
        if(!dis_startup_ok(&cand_session)||!cand.hooks_ok){cand_log("INVENTORY-CAND ARM refused reason=STARTUP_NOT_CLEAN_OR_NO_HOOKS");}
        else{unsigned armed=(unsigned)dpr_arm(&cand_session.runtime);if(armed)cand.arm_attempted=1;
            cand_log("INVENTORY-CAND ARM=%s one_experiment=1 ordinary_must_already_be_held=1 utility=ORIGINAL_SILO",armed?"ARMED":"REFUSED");}
    }
    if(mission&&f12&&!cand.key_f12)cand_equip(EIF163_EXTRA_SELECTOR);
    cand.key_f10=f10;cand.key_f12=f12;
#endif
}

/* ---------------- startup (GAME_LOADED): both accepted providers, forward targets published first, process-long ---------------- */
#ifdef EIF_HOLSTER_POSITIONS
static void hsp_pickup_begin(const DpPickupCallFrame*),hsp_pickup_end(const DpPickupCallFrame*);
#ifdef EIF_PDA_HIDE
static int pda_startup(uintptr_t,size_t); /* pda_hide.inc */
#endif
static int holster_install(uintptr_t,size_t); /* holster_position.inc */
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
static void srg_install(uintptr_t,size_t); /* samples_restart.inc */
#endif
#endif
#ifdef EIF_NATIVE_REPLACEMENT
static void r019_pickup_before(const DpPickupCallFrame*);static unsigned r019_install(uintptr_t,size_t); /* native_replacement_install.inc */
unsigned dp_pickup_before(const DpPickupCallFrame* f){r019_pickup_before(f);
#ifdef EIF_HOLSTER_POSITIONS
    hsp_pickup_begin(f);
#endif
    return hpc_inner_before(f);}
#else
unsigned dp_pickup_before(const DpPickupCallFrame* f){
#ifdef EIF_HOLSTER_POSITIONS
    hsp_pickup_begin(f);
#endif
    return hpc_inner_before(f);}
#endif
void dp_pickup_after(const DpPickupCallFrame* f,uint64_t result){hpc_inner_after(f,result);
#ifdef EIF_HOLSTER_POSITIONS
    hsp_pickup_end(f);
#endif
}
#ifdef EIF_DEATH_DROP
static void death_drop_install(uintptr_t,size_t); /* death_drop.inc */
#endif
static void ct_install(void); /* carried_shadow.inc */
#ifdef EIF_UTILITY_POPUPS
static void utility_popups_install(uintptr_t,size_t); /* utility_popups.inc */
#endif
#ifdef EIF_EMPTY_SLOT_RETURN
static void empty_slot_return_install(uintptr_t,size_t); /* empty_slot_return.inc */
#endif
#ifdef EIF_AMMO_REFILL
static void ammo_refill_install(uintptr_t,size_t); /* ammo_refill.inc */
#endif
#ifdef EIF_EXPEND_LOG
static void expend_log_install(uintptr_t,size_t); /* expend_log.inc */
#endif
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
#include "startup_module_ranges.inc"
#endif
static void cand_game_loaded(HfMod* mod,HfEvent event,void* user)
{
    uintptr_t game,exe;size_t size=0,exe_size=0;ExtraPlatformReader platform={0};DpPolicy policy={0};DWORD pickup_exception=0,active_exception=0;(void)mod;(void)user;
    if(event!=HF_EVENT_GAME_LOADED||InterlockedCompareExchange(&cand_loaded_entered,1,0))return;
    cand_log("INVENTORY-CAND GAME_LOADED begin; pickup 5-byte then active-member 7-byte startup patches, both dormant, process-long");
    game=cand_api->module_base("game.dll",&size);exe=cand_api->module_base("helldivers2.exe",&exe_size);
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
    if(!startup_module_ranges(game,size,exe,exe_size)){cand_log("INVENTORY-CAND startup REFUSED reason=MODULE_RANGE no_patch=1");InterlockedExchange(&cand_startup_state,2);return;}
#endif
#ifdef EIF_ASTRA_DIRECT_MODE3_REVIEW
    /* First, so the hook is in before the game loads its language where possible. */
    cand_log("EIF-TEXT install=%s",game&&size>EIF_TEXT_RECORDS&&eif_text_install(cand_api,cand_mod,game)?"HOOKED":"REFUSED");
#endif
    /* Next: the ship's stats pass can run while the rest of this start-up is still going on. */
    ssw_install(cand_api,cand_mod,game,size,cand_projectiles_listening?&cand_projectiles_ready:NULL,cand_log);
#ifndef EIF_PROVISIONAL_ELECTED_ENTRY
    if(!game||size<0x346d568||size>UINTPTR_MAX-game||!exe||exe_size<0x1b135c0||exe_size>UINTPTR_MAX-exe){cand_log("INVENTORY-CAND startup REFUSED reason=MODULE_RANGE no_patch=1");InterlockedExchange(&cand_startup_state,2);return;}
#endif
    platform.api=cand_api;platform.mod=cand_mod;platform.game=game;platform.game_size=size;platform.exe=exe;platform.exe_size=exe_size;platform.epoch=GetTickCount64()|1;
    platform.resource=UINT64_C(0xfc13460592ca79aa);                                      /* original Solo Silo, memory byte order */
    policy.held_policy=DP_HELD_WEAPON;policy.ordinary_selector=3;policy.accepted_type=3;policy.reserve_window=50;policy.entry_window=500;policy.commit_window=25;policy.settle_window=2000;policy.descriptor_bytes=24;
    if(!dis_init(&cand_session,&platform,&policy,game+PICKUP_RETURN_RVA,1)){cand_log("INVENTORY-CAND startup REFUSED reason=SESSION_INIT");InterlockedExchange(&cand_startup_state,2);return;}
    cand_pickup_spec=(PickupSpec){PICKUP_SITE_RVA,PICKUP_TARGET_RVA,PICKUP_RETURN_RVA,pickup_pins,PICKUP_PIN_COUNT};
    pickup_provider_init(&cand_pickup,cand_api,cand_mod,game,size,&cand_pickup_spec,(uintptr_t)dp_pickup_bridge);
#ifdef USS_INVENTORY_CANDIDATE_TEST
    if(cand_test_before_setup)cand_test_before_setup(&cand_pickup,NULL);
#endif
    __try{(void)pickup_setup(&cand_pickup,&cand_pickup_setup);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){pickup_exception=GetExceptionCode();}
    /* A retained thread hold means SDK logging is unsafe and the result is unresolved: keep everything, no second provider, no retry. */
    if(cand_pickup.pause.count){InterlockedExchange(&cand_startup_state,3);return;}
    game_provider_init(&cand_active,cand_api,cand_mod,game,size,diagnostic_pins,(unsigned)(sizeof(diagnostic_pins)/sizeof(diagnostic_pins[0])));
#ifdef USS_INVENTORY_CANDIDATE_TEST
    if(cand_test_before_setup)cand_test_before_setup(NULL,&cand_active);
#endif
    __try{(void)game_provider_run(&cand_active,&cand_active_setup);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){active_exception=GetExceptionCode();}
    if(cand_active.pause.count){InterlockedExchange(&cand_startup_state,3);return;}
    (void)dis_note_pickup(&cand_session,&cand_pickup,&cand_pickup_setup,pickup_exception);
    (void)dis_note_active(&cand_session,&cand_active,&cand_active_setup,active_exception);
#ifdef USS_PRESENTATION_BINDING
    /* Third role has its own forwarding slot. Share pickup's patch registry;
     * active keeps its existing registry, with concrete cross-family range checks. */
    if(dis_startup_ok(&cand_session)){
        DWORD presentation_exception=0;
        psb_init(&cand_presenter,cand_api,cand_mod,game,size,cand_presenter_pins,
            (unsigned)(sizeof(cand_presenter_pins)/sizeof(cand_presenter_pins[0])),
            (uintptr_t)pcw_bridge,(uintptr_t)pcw_bridge_end,cand_pickup.registry);
#ifdef USS_INVENTORY_CANDIDATE_TEST
        if(cand_test_before_presenter)cand_test_before_presenter(&cand_presenter);
#endif
        __try{(void)psb_setup(&cand_presenter);}
        __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){presentation_exception=GetExceptionCode();}
        if(cand_presenter.pause.count){InterlockedExchange(&cand_startup_state,3);return;}
        cand_log("INVENTORY-CAND PRESENTATION_STARTUP phase=%s clean=%u commits=%u resumes=%u exception=%08lx dormant=1 no_retry=1",
            startup_phase_name(cand_presenter.setup.phase),presentation_exception?0u:(unsigned)cand_presenter_clean(),
            cand_presenter.commits,cand_presenter.resumes,(unsigned long)presentation_exception);
        if(presentation_exception||!cand_presenter_clean()){InterlockedExchange(&cand_startup_state,2);return;}
    }else{InterlockedExchange(&cand_startup_state,2);return;}
#endif
    if(!hic_startup()||!hpc_startup()){InterlockedExchange(&cand_startup_state,hic_pending_holds()?3:2);return;}
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
    if(!lw_install(game,size)){InterlockedExchange(&cand_startup_state,3);return;}
#endif
#ifdef EIF_NATIVE_REPLACEMENT
    (void)r019_install(game,size); /* refused: the group keeps its existing behaviour and pickups stay stock */
#endif
#ifdef EIF_HOLSTER_POSITIONS
    /* refused: utilities keep their stock spots. Uncertain: stop, as for the other site installers. */
    if(!holster_install(game,size)){InterlockedExchange(&cand_startup_state,3);return;}
#endif
#ifdef EIF_PDA_HIDE
    /* refused: every PDA stays as the game shows it. */
    if(!pda_startup(game,size)){InterlockedExchange(&cand_startup_state,3);return;}
#endif
#ifdef EIF_DEATH_DROP
    death_drop_install(game,size); /* refused: utilities are lost with the body, as before */
#endif
    ct_install();
#ifdef EIF_UTILITY_POPUPS
    utility_popups_install(game,size); /* refused: no popups, as before */
#endif
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
    srg_install(game,size); /* refused: after a ragdoll the container waits for a weapon swap, as before */
#endif
#ifdef EIF_EMPTY_SLOT_RETURN
    empty_slot_return_install(game,size); /* refused: the game's own request stands */
#endif
#ifdef EIF_AMMO_REFILL
    ammo_refill_install(game,size); /* refused: extra weapons get no ammo, as before */
#endif
#ifdef EIF_EXPEND_LOG
    expend_log_install(game,size); /* log only */
#endif
#ifdef EIF_DEV_REMOVAL_DORMANT
    {
        int removal_status=eif_removal_loaded(event,game,size);
        /* No logging/SDK work if the provider cannot establish resumed threads. */
        if(removal_status==EIF_REMOVAL_UNRESOLVED){InterlockedExchange(&cand_startup_state,3);return;}
        cand_log("INVENTORY-CAND REMOVAL_STARTUP status=%d detail=%x dormant_only=1 weapon_release_enabled=0",removal_status,eif_removal_startup_detail());
        /* R708: without all five expenditure branches an extra's expenditure would
         * reach native slot 3. Refuse startup, so no pair is ever formed. */
        {extern volatile LONG psh_live;
         if(!InterlockedCompareExchange(&psh_live,0,0)){cand_log("INVENTORY-CAND startup REFUSED reason=EXPENDITURE_SITES pairing=0");
             InterlockedExchange(&cand_startup_state,2);return;}}
    }
#endif
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
    if(!dtw_install(game,size)){InterlockedExchange(&cand_startup_state,3);return;}
#endif
    InterlockedExchange(&cand_game_code_ready,1);
    InterlockedExchange(&cand_startup_state,dis_startup_ok(&cand_session)?1:2);
    cand_log("INVENTORY-CAND STARTUP pickup_phase=%s pickup_clean=%u active_phase=%s active_clean=%u cross_family_disjoint=%u startup_ok=%d pickup_commits=%u/%u active_commits=%u/%u exceptions=%08lx/%08lx",
        startup_phase_name(cand_pickup_setup.phase),cand_session.pickup.clean,startup_phase_name(cand_active_setup.phase),cand_session.active.clean,
        dis_families_disjoint(&cand_session.pickup,&cand_session.active),dis_startup_ok(&cand_session),cand_pickup.commits,cand_pickup.resumes,cand_active.commits,cand_active.resumes,
        (unsigned long)pickup_exception,(unsigned long)active_exception);
}
static int cand_register(const HfApi* api,HfMod* mod)
{
    const char* build;
    if(InterlockedCompareExchange(&cand_init_attempted,1,0))return 1;
    if(!mod||!uss_sdk_has_read_code(api)||!api->log||!api->hook||!api->on_game_thread||!api->module_base||!api->on||!api->read||!api->game_state||!api->session||!api->build_id)return 1;
    build=api->build_id();if(!build||strcmp(build,"25480438"))return 1;
    cand_api=api;cand_mod=mod;cand.key_f10=cand.key_f12=1;                                  /* a key already held at the first callback is not a press */
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
    cand_projectiles_listening=!api->on(mod,HF_EVENT_PROJECTILES_READY,cand_projectiles_event,NULL);
    if(api->on(mod,HF_EVENT_GAME_LOADED,cand_game_loaded,NULL)){api->log(mod,"INVENTORY-CAND registration refused; no startup action scheduled");return 1;}
#else
    if(api->on(mod,HF_EVENT_GAME_LOADED,cand_game_loaded,NULL)){api->log(mod,"INVENTORY-CAND registration refused; no startup action scheduled");return 1;}
    cand_projectiles_listening=!api->on(mod,HF_EVENT_PROJECTILES_READY,cand_projectiles_event,NULL);
#endif
    if(!cand_projectiles_listening)api->log(mod,"INVENTORY-CAND projectile event refused; gameplay hooks wait for the game state");
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
    tmp_experiment_subscribe(mod);
#endif
    if(!api->on_game_thread(mod,cand_tick,NULL))api->log(mod,"INVENTORY-CAND game-thread registration refused; retained inactive storage");
    api->log(mod,"INVENTORY-CAND registered build=" CAND_BUILD_NAME " (NATIVE-FIRST: 4 equips the extra slot and calls only the state entry; the native code enters the weapon function; no explicit fallback; admission boundary provisional); startup patches at GAME_LOADED; automatic guarded Silo pickup; no automatic selection");
    return 0;
}
#ifndef USS_INVENTORY_CANDIDATE_EMBEDDED
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod){return cand_register(api,mod);}
#endif

#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
unsigned eif_a2_entry_supported(const HfApi* api)
{
    if (!uss_sdk_has_read_code(api) || !api->log || !api->hook || !api->on_game_thread ||
        !api->module_base || !api->on || !api->read || !api->game_state || !api->session || !api->build_id)
        return 0;
    const char* build = api->build_id();
    return build && !strcmp(build,"25480438");
}
#endif
