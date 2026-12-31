/* Saved interior register frame; matches extra_runtime_bridges.asm exactly. */
#ifndef USS_EXTRA_RUNTIME_BRIDGE_H
#define USS_EXTRA_RUNTIME_BRIDGE_H
#include <stddef.h>
#include "extra_selection_entry.h"
enum { XR_R15,XR_R14,XR_R13,XR_R12,XR_R11,XR_R10,XR_R9,XR_R8,XR_RDI,XR_RSI,XR_RBP,XR_RBX,XR_RDX,XR_RCX,XR_RAX };
enum { XR_OUT=0,XR_IN=1,XR_LABEL=2,XR_ACTION=3,XR_DESIRED=4,XR_CURRENT=5,XR_PENDING=6,XR_APPLY_CURRENT=7,XR_APPLY_REQUESTED=8,XR_BRIDGE_COUNT=9 };
/* XR_TEMPORARY (EIF-SAMPLES-022): only pair_bridge_prepare returns it, only for XR_LABEL, only for the exact admitted temporary. The label bridge
 * continues at extra_runtime_temporary[XR_LABEL] (9AAE35, the event-skip target). Every other bridge treats 3 like any unknown result: refuse. */
enum { XR_NATIVE=0,XR_EXTRA=1,XR_REFUSE=2,XR_TEMPORARY=3 };
enum { XR_ENABLED=1,XR_NATIVE_ROLES=2 };
/* Native frame operands identify the role. This supplies data, not permission
 * for an effect, and never creates an entry or changes the selected marker. */
static inline int extra_native_role(const ExtraSlotState* state,const ExtraSlotEvidence* current,
 uint64_t registration,uint64_t manager,uint32_t owner,uint64_t row,uint32_t* member)
{
 if(!member||!state||state->registration!=registration||!extra_slot_current(state,current)||
    manager!=current->owner.binding.manager||owner!=current->owner.binding.owner||
    row!=current->owner.binding.row)return 0;
 *member=current->member.entity;return 1;
}
/* R421 refusal-stage markers (observation only). Stage numbers name the producer predicate that was being evaluated; see R421 STAGE_MAP. */
enum { XRQ_S_NONE=0,XRQ_S_PREP_ARGUMENTS=1,XRQ_S_PAIR_IDENTITY=2,XRQ_S_QUERY_PAIR_ARGUMENTS=3,XRQ_S_DUPLICATE_SELECTION=4,XRQ_S_NO_REGISTERED_MEMBER=5,XRQ_S_QUERY_ARGUMENTS=6,XRQ_S_SELECTOR_MISMATCH=7,XRQ_S_MEMBER_DISABLED=8,XRQ_S_STATE_MISSING=9,XRQ_S_ENTRY_MISSING=10,XRQ_S_CAPTURE_FN_MISSING=11,XRQ_S_THREAD_FN_MISSING=12,XRQ_S_THREAD_MISMATCH=13,XRQ_S_CAPTURE_FAILED=14,XRQ_S_SLOT_NOT_CURRENT=15,XRQ_S_MANAGER_MISMATCH=16,XRQ_S_OWNER_MISMATCH=17,XRQ_S_ROW_SELECTOR_MISMATCH=18,XRQ_S_ROWS_BASE_MISMATCH=19,XRQ_S_DISPLACEMENT_OVERFLOW=20,XRQ_S_ROW_MISMATCH=21,XRQ_S_ENTRY_INACTIVE=22,XRQ_S_ENTRY_INTERRUPTED=23,XRQ_S_ENTRY_INCOMING=24,XRQ_S_ENTRY_REGISTRATION=25,XRQ_S_ENTRY_MANAGER=26,XRQ_S_ENTRY_OWNER=27,XRQ_S_ENTRY_ROW=28,XRQ_S_FINAL_IDENTITY=29,XRQ_S_COUNT=30 };
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
/* Thread-local scalars (no shared store, like the R403 reason slots). xrq_member is 1-based: 0 = no member was selected. */
static __declspec(thread) unsigned xrq_stage,xrq_member;static __declspec(thread) uint64_t xrq_registration;
/* R467 (default OFF): the pair_identity() evaluation of THIS prepare invocation. site: 0 = not observed, 2 = the PAIR_IDENTITY site, 29 = the FINAL_IDENTITY site. last = the 1-based top-level && operand of that SAME evaluation
 * that was being evaluated when it returned (0 = no operand reached). The marker is written BEFORE the operand is evaluated, so after a false result it names the first operand that was false (short-circuit order). */
#if defined(EIF_PAIR_IDENTITY_ORDER) && EIF_PAIR_IDENTITY_ORDER
static __declspec(thread) unsigned xrq_ident_site,xrq_ident_last;
#define XRQ_IDENT_SAVE unsigned xrq_saved_ident_site=xrq_ident_site,xrq_saved_ident_last=xrq_ident_last;
#define XRQ_IDENT_CLEAR ,xrq_ident_site=0u,xrq_ident_last=0u
#define XRQ_IDENT_RESTORE xrq_ident_site=xrq_saved_ident_site;xrq_ident_last=xrq_saved_ident_last;
#define PIO_AT(n,expr) ((pio_out?(*pio_out=(n)):0u),(expr))
#define PAIR_IDENTITY_AT(site) (xrq_ident_site=(site),xrq_ident_last=0u,pair_identity_at(&xrq_ident_last))
#else
#define XRQ_IDENT_SAVE
#define XRQ_IDENT_CLEAR
#define XRQ_IDENT_RESTORE
#define PIO_AT(n,expr) (expr)
#define PAIR_IDENTITY_AT(site) pair_identity()
#endif
/* R515 (default OFF): the selector value that the EXISTING pair-level read_selector returned for THIS prepare invocation (known=1 only after a successful read). It is a copy of an already-evaluated value, never a new read. */
#if defined(EIF_R515_ACTION_TAP) && EIF_R515_ACTION_TAP
static __declspec(thread) unsigned xrq_act_sel,xrq_act_known;
#define XRQ_ACT_SAVE unsigned xrq_saved_act_sel=xrq_act_sel,xrq_saved_act_known=xrq_act_known;
#define XRQ_ACT_CLEAR ,xrq_act_sel=0u,xrq_act_known=0u
#define XRQ_ACT_RESTORE xrq_act_sel=xrq_saved_act_sel;xrq_act_known=xrq_saved_act_known;
#define XRQ_ACT_NOTE(value) xrq_act_sel=(value);xrq_act_known=1u;
#else
#define XRQ_ACT_SAVE
#define XRQ_ACT_CLEAR
#define XRQ_ACT_RESTORE
#define XRQ_ACT_NOTE(value)
#endif
#define XRQ_BEGIN() (xrq_stage=0,xrq_member=0,xrq_registration=0 XRQ_IDENT_CLEAR XRQ_ACT_CLEAR)
/* R423: the binding belongs to ONE extra_runtime_prepare invocation. ENTER saves the enclosing invocation's three scalars (a nested prepare call made by a supplied provider while an outer predicate is suspended),
 * clears them for this invocation and opens the guarded scope; LEAVE restores them on normal return AND on exception unwind, so the outer invocation resumes with its own stage/member/registration.
 * Local save/restore of three thread-local scalars only: no store, no clock, no SDK or logger call, no extra predicate or target read. */
#define XRQ_ENTER() unsigned xrq_saved_stage=xrq_stage,xrq_saved_member=xrq_member;uint64_t xrq_saved_registration=xrq_registration;XRQ_IDENT_SAVE XRQ_ACT_SAVE XRQ_BEGIN();__try{
#define XRQ_LEAVE() }__finally{xrq_stage=xrq_saved_stage;xrq_member=xrq_saved_member;xrq_registration=xrq_saved_registration;XRQ_IDENT_RESTORE XRQ_ACT_RESTORE}
#define XRQ_AT(stage,expr) ((xrq_stage=(stage)),(expr))
#define XRQ_MEMBER(index,registration) do{xrq_member=(index)+1u;xrq_registration=(registration);}while(0)
#else
#define XRQ_ACT_NOTE(value)
#define PIO_AT(n,expr) (expr)
#define PAIR_IDENTITY_AT(site) pair_identity()
#define XRQ_BEGIN()
#define XRQ_ENTER()
#define XRQ_LEAVE()
#define XRQ_AT(stage,expr) (expr)
#define XRQ_MEMBER(index,registration)
#endif
typedef struct ExtraRegisterFrame {
    unsigned char shadow[32],xmm[16][16];uint64_t gpr[15],flags;
} ExtraRegisterFrame;
_Static_assert(offsetof(ExtraRegisterFrame,gpr)==0x120 && offsetof(ExtraRegisterFrame,flags)==0x198 && sizeof(ExtraRegisterFrame)==0x1a0,"Interior bridge frame mismatch");
typedef struct ExtraBridgeRuntime {
    ExtraSlotState* state;ExtraSelectionEntry* entry;void* user;
    int (*capture)(void*,ExtraSlotEvidence*);
    unsigned (*thread_id)(void*);
    int (*script_context)(void*,uint64_t*);
    int (*read_selector)(void*,uint64_t,uint32_t*);
    int (*continuation_context)(void*,uint64_t,unsigned,uint32_t);
    uint64_t extra_label;unsigned enabled;
} ExtraBridgeRuntime;
static inline unsigned extra_runtime_query(ExtraBridgeRuntime* runtime,unsigned kind,ExtraRegisterFrame* frame)
{
    ExtraSlotEvidence current={0};uint64_t row,manager,owner,script=0;uint32_t selector,member,extra;unsigned thread;uint64_t registration;unsigned native_roles;
    if(XRQ_AT(XRQ_S_QUERY_ARGUMENTS,!runtime || !frame || kind>=XR_BRIDGE_COUNT))return XR_REFUSE;
    extra=extra_slot_selector(runtime->state);registration=runtime->state?runtime->state->registration:0;native_roles=runtime->enabled&XR_NATIVE_ROLES;
    if(kind>=XR_APPLY_CURRENT){
        uint64_t rows,displacement;
        selector=(uint32_t)frame->gpr[kind==XR_APPLY_CURRENT?XR_R15:XR_RBP];
        if(XRQ_AT(XRQ_S_SELECTOR_MISMATCH,selector!=extra) || XRQ_AT(XRQ_S_MEMBER_DISABLED,!runtime->enabled))return XR_NATIVE;
        if(XRQ_AT(XRQ_S_STATE_MISSING,!runtime->state) || XRQ_AT(XRQ_S_ENTRY_MISSING,!runtime->entry) || XRQ_AT(XRQ_S_CAPTURE_FN_MISSING,!runtime->capture) || XRQ_AT(XRQ_S_THREAD_FN_MISSING,!runtime->thread_id) ||
           XRQ_AT(XRQ_S_THREAD_MISMATCH,runtime->thread_id(runtime->user)!=runtime->entry->thread) ||
           XRQ_AT(XRQ_S_CAPTURE_FAILED,!runtime->capture(runtime->user,&current)) || XRQ_AT(XRQ_S_SLOT_NOT_CURRENT,!extra_slot_current(runtime->state,&current)))return XR_REFUSE;
        manager=frame->gpr[XR_R13];owner=(uint32_t)frame->gpr[XR_RBX];
        if(XRQ_AT(XRQ_S_MANAGER_MISMATCH,manager!=current.owner.binding.manager) || XRQ_AT(XRQ_S_OWNER_MISMATCH,owner!=current.owner.binding.owner) || XRQ_AT(XRQ_S_ROW_SELECTOR_MISMATCH,binding_u32(current.owner.row+28)!=extra))return XR_REFUSE;
        rows=binding_u64(current.owner.binding.arrays+16);
        displacement=frame->gpr[kind==XR_APPLY_CURRENT?XR_R8:XR_RDX];
        if(kind==XR_APPLY_CURRENT && XRQ_AT(XRQ_S_ROWS_BASE_MISMATCH,frame->gpr[XR_R12]!=rows))return XR_REFUSE;
        if(XRQ_AT(XRQ_S_DISPLACEMENT_OVERFLOW,displacement>UINT64_MAX-rows) || XRQ_AT(XRQ_S_ROW_MISMATCH,rows+displacement!=current.owner.binding.row))return XR_REFUSE;
        if(!native_roles && !runtime->state->active && (XRQ_AT(XRQ_S_ENTRY_INACTIVE,!runtime->entry->active) || XRQ_AT(XRQ_S_ENTRY_INTERRUPTED,runtime->entry->interrupted) ||
           XRQ_AT(XRQ_S_ENTRY_INCOMING,runtime->entry->incoming!=extra) || XRQ_AT(XRQ_S_ENTRY_REGISTRATION,runtime->entry->registration!=runtime->state->registration) ||
           XRQ_AT(XRQ_S_ENTRY_MANAGER,runtime->entry->manager!=manager) || XRQ_AT(XRQ_S_ENTRY_OWNER,runtime->entry->owner!=owner) || XRQ_AT(XRQ_S_ENTRY_ROW,runtime->entry->row!=rows+displacement)))return XR_REFUSE;
        if(!extra_native_role(runtime->state,&current,registration,manager,(uint32_t)owner,rows+displacement,&member))return XR_REFUSE;
        if(kind==XR_APPLY_CURRENT){frame->gpr[XR_R8]=rows+displacement;frame->gpr[XR_RCX]=member;}
        else frame->gpr[XR_RDX]=member;
        return XR_EXTRA;
    }
    if(kind>=XR_DESIRED){
        uint64_t record;
        if(kind==XR_CURRENT){
            /* This hook precedes MOV EAX,[R8+1C]: saved RAX is a row index,
             * not a selector. Inspect only our row on its owner thread; other
             * native queries pass through without a read or member capture. */
            if(!runtime->enabled)return XR_NATIVE;
            if(!runtime->state || !runtime->entry || !runtime->thread_id)return XR_REFUSE;
            if(runtime->thread_id(runtime->user)!=runtime->entry->thread)return XR_NATIVE;
            row=frame->gpr[XR_R8];
            if(row!=runtime->state->evidence.owner.binding.row)return XR_NATIVE;
            if(!runtime->read_selector || !runtime->read_selector(runtime->user,row,&selector))return XR_REFUSE;
        }else selector=(uint32_t)frame->gpr[kind==XR_DESIRED?XR_RBP:XR_RCX];
        if(selector!=extra || !runtime->enabled)return XR_NATIVE;
        if(!runtime->state || !runtime->entry || !runtime->capture || !runtime->thread_id ||
           runtime->thread_id(runtime->user)!=runtime->entry->thread ||
           !runtime->capture(runtime->user,&current) || !extra_slot_current(runtime->state,&current))return XR_REFUSE;
        record=frame->gpr[kind==XR_PENDING?XR_RSI:XR_R15];
        if(!runtime->continuation_context || !runtime->continuation_context(runtime->user,record,kind,selector))return XR_REFUSE;
        row=frame->gpr[kind==XR_DESIRED?XR_R10:XR_R8];
        if(kind==XR_PENDING){
            uint64_t rows=binding_u64(current.owner.binding.arrays+16);
            if(frame->gpr[XR_RDI]!=current.owner.binding.manager || frame->gpr[XR_RDX]>UINT64_MAX-rows)return XR_REFUSE;
            row=rows+frame->gpr[XR_RDX];
        }
        if(row!=current.owner.binding.row)return XR_REFUSE;
        if(kind==XR_CURRENT && binding_u32(current.owner.row+28)!=extra)return XR_REFUSE;
        if(!native_roles && !runtime->state->active){
            uint32_t authorized=kind==XR_CURRENT && runtime->entry->outgoing==extra?extra:runtime->entry->incoming;
            if(!runtime->entry->active || runtime->entry->interrupted || authorized!=extra ||
               runtime->entry->registration!=runtime->state->registration ||
               runtime->entry->manager!=current.owner.binding.manager || runtime->entry->owner!=current.owner.binding.owner ||
               runtime->entry->row!=row)return XR_REFUSE;
        }
        if(!extra_native_role(runtime->state,&current,registration,current.owner.binding.manager,current.owner.binding.owner,row,&member))return XR_REFUSE;
        if(kind==XR_DESIRED)frame->gpr[XR_RSI]=member;
        else {frame->gpr[XR_RBX]=member;if(kind==XR_CURRENT)frame->gpr[XR_R13]=0;else frame->gpr[XR_RDX]=row;}
        return XR_EXTRA;
    }
    /* Immutable thread binding is checked before mutable registration state.
     * Foreign-thread action queries retain native behavior; an extra-label index
     * must not be forwarded into the unextended table. */
    if(runtime->thread_id && runtime->entry && runtime->thread_id(runtime->user)!=runtime->entry->thread){
        if(kind==XR_ACTION)return XR_NATIVE;
        selector=kind==XR_OUT?(uint32_t)frame->gpr[XR_RDX]:(uint32_t)frame->gpr[XR_RBP];
        return selector==extra?XR_REFUSE:XR_NATIVE;
    }
    if(!runtime->enabled)return XR_NATIVE;
    selector=kind==XR_OUT?(uint32_t)frame->gpr[XR_RDX]:(uint32_t)frame->gpr[XR_RBP];
    if(kind!=XR_ACTION && selector!=extra)return XR_NATIVE;
    if(!runtime->state || !runtime->entry || !runtime->capture || !runtime->thread_id)return XR_REFUSE;
    if(kind==XR_ACTION){
        if(frame->gpr[XR_RDX]>UINT64_MAX/8 || frame->gpr[XR_R8]>UINT64_MAX-frame->gpr[XR_RDX]*8)return XR_REFUSE;
        row=frame->gpr[XR_R8]+frame->gpr[XR_RDX]*8;
        if(row!=runtime->state->evidence.owner.binding.row)return XR_NATIVE;
        if(runtime->read_selector){
            if(!runtime->read_selector(runtime->user,row,&selector) || selector!=extra)return XR_NATIVE;
        }
        manager=runtime->state->evidence.owner.binding.manager;owner=runtime->state->evidence.owner.binding.owner;
    }else{
        manager=frame->gpr[XR_R13];owner=(uint32_t)frame->gpr[XR_RBX];row=frame->gpr[XR_R15];
        if(kind==XR_IN){
            if(frame->gpr[XR_RDX]>UINT64_MAX-frame->gpr[XR_RCX])return XR_REFUSE;
            row=frame->gpr[XR_RDX]+frame->gpr[XR_RCX];
        }
    }
    thread=runtime->thread_id(runtime->user);
    if(thread!=runtime->entry->thread || !runtime->capture(runtime->user,&current))return XR_REFUSE;
    if(kind==XR_ACTION){
        if(binding_u32(current.owner.row+28)!=extra)return XR_NATIVE;
        if(native_roles){
            if(!extra_native_role(runtime->state,&current,registration,manager,(uint32_t)owner,row,&member))return XR_REFUSE;
        }else if(!extra_action_member(runtime->entry,runtime->state,&current,thread,manager,(uint32_t)owner,row,&member))return XR_REFUSE;
        frame->gpr[XR_RBX]=member;return XR_EXTRA;
    }
    if(native_roles){
        if(!extra_native_role(runtime->state,&current,registration,manager,(uint32_t)owner,row,&member))return XR_REFUSE;
    }else if(!extra_entry_resolve(runtime->entry,runtime->state,&current,thread,runtime->entry->token,
        manager,(uint32_t)owner,row,kind==XR_OUT?EXTRA_OUTGOING:kind==XR_IN?EXTRA_INCOMING:EXTRA_LABEL,&member))return XR_REFUSE;
    if(kind==XR_LABEL){
        if(!runtime->script_context || !runtime->extra_label || !runtime->script_context(runtime->user,&script) || !binding_address(script,0x31274))return XR_REFUSE;
        /* The native script context is the existing process-owned object;
         * label is module storage. Neither output borrows a capture buffer. */
        if(!extra_native_role(runtime->state,&current,registration,manager,(uint32_t)owner,row,&member))return XR_REFUSE;
        frame->gpr[XR_RCX]=extra;frame->gpr[XR_RBP]=script;frame->gpr[XR_RAX]=runtime->extra_label;
    }else{frame->gpr[XR_RDI]=member;if(kind==XR_IN)frame->gpr[XR_RDX]=row;}
    return XR_EXTRA;
}
/* Only listed members participate. Native passthrough below the custom range
 * preserves stock behavior. Unknown extra selectors cannot reach stock tables. */
static inline unsigned extra_runtime_query_pair(ExtraBridgeRuntime* first,ExtraBridgeRuntime* second,
    unsigned kind,ExtraRegisterFrame* frame)
{
    ExtraBridgeRuntime* selected=NULL;
    unsigned i;
    uint32_t selector;
    uint64_t row,offset;
    ExtraBridgeRuntime* const members[]={first,second};
    if(XRQ_AT(XRQ_S_QUERY_PAIR_ARGUMENTS,!frame||kind>=XR_BRIDGE_COUNT))return XR_REFUSE;
    switch(kind){
    case XR_OUT: selector=(uint32_t)frame->gpr[XR_RDX];break;
    case XR_PENDING: selector=(uint32_t)frame->gpr[XR_RCX];break;
    case XR_APPLY_CURRENT: selector=(uint32_t)frame->gpr[XR_R15];break;
    case XR_CURRENT:
    case XR_ACTION:
        row=frame->gpr[XR_R8];
        if(kind==XR_ACTION){
            offset=frame->gpr[XR_RDX];
            if(offset>UINT64_MAX/8||row>UINT64_MAX-offset*8)return XR_REFUSE;
            row+=offset*8;
        }
        selector=0;
        for(i=0;i<2;++i){
            ExtraBridgeRuntime* item=members[i];
            if(!item||!item->enabled||!item->state||!item->entry||!item->thread_id||
               item->thread_id(item->user)!=item->entry->thread||
               item->state->phase!=EXTRA_BOUND||item->state->evidence.owner.binding.row!=row)continue;
            if(!item->read_selector||!item->read_selector(item->user,row,&selector))return XR_REFUSE;XRQ_ACT_NOTE(selector)
            break;
        }
        if(i==2)return XR_NATIVE;
        break;
    default: selector=(uint32_t)frame->gpr[XR_RBP];break;
    }
    if(selector<9)return XR_NATIVE;
    for(i=0;i<2;++i){
        ExtraBridgeRuntime* item=members[i];
        if(!item||!item->enabled||!item->state||extra_slot_selector(item->state)!=selector)continue;
        if(XRQ_AT(XRQ_S_DUPLICATE_SELECTION,selected))return XR_REFUSE;
        selected=item;
    }
    if(XRQ_AT(XRQ_S_NO_REGISTERED_MEMBER,!selected))return XR_REFUSE;
    XRQ_MEMBER(selected==first?0u:1u,selected->state->registration);   /* R421: the unique selection is now established; the member index is its position in the caller list */
    i=extra_runtime_query(selected,kind,frame);
    return i==XR_NATIVE?XR_REFUSE:i; /* selector changed or authority disappeared */
}
/* Install uses stable caller-owned original storage, matching SDK hook chaining.
 * Partial success is retained forwarding-only; no effects arm and no retry. */
typedef struct ExtraHookSite {uint64_t address;const unsigned char* pin;unsigned size;void* detour;void** original;} ExtraHookSite;
typedef struct ExtraHookInstall {unsigned attempted,installed_mask,ready;} ExtraHookInstall;
static inline int extra_install_hooks(ExtraHookInstall* plan,void* user,const ExtraHookSite* sites,unsigned count,
    int (*check)(void*,uint64_t,const unsigned char*,unsigned),int (*hook)(void*,uint64_t,void*,void**))
{
    unsigned i;if(!plan || plan->attempted || !sites || !count || count>31 || !check || !hook)return 0;plan->attempted=1;
    for(i=0;i<count;++i)if(!sites[i].address || !sites[i].pin || !sites[i].size || !sites[i].detour || !sites[i].original ||
        !check(user,sites[i].address,sites[i].pin,sites[i].size))return 0;
    for(i=0;i<count;++i){if(hook(user,sites[i].address,sites[i].detour,sites[i].original))return 0;plan->installed_mask|=1u<<i;}
    plan->ready=1;return 1;
}
#endif
