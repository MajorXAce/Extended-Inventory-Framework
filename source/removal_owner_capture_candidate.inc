/* PRIVATE actual-owner capture/source-context provider, revision 2 (159). Included LAST in the owning translation unit. READ-ONLY: it releases, selects, closes, retires and enables NOTHING,
 * makes no native call, and never changes or resets owner/session state, including state that changed externally while it ran. It gathers, from the ACTUAL current owner objects and the
 * EXISTING bound-member capture, the facts the next native host composition needs to prepare the genuine current member scope BEFORE departure (see the 158 header comment for the field list).
 *
 * 159 corrections (both reproduced by the lead's review fixture against the 158 provider):
 *  1. WHOLE-OPERATION COHERENCE. The bound capture brackets only ITS OWN reads. This provider now opens an outer bracket (SDK session, module bases/sizes, mission state, platform context) BEFORE the
 *     bound capture and closes it AFTER the added member reads, then revalidates the exact current owner/registry/handle/registration/member/sidecar immediately before publishing. A session change
 *     or a registration invalidation at ANY point in that window (the lead's raw read 228) is refused. Session comparison is the existing SEMANTIC one (role, version, NUL-terminated host text;
 *     bytes after the terminator are padding, unterminated text is unknown); there is no raw struct memcmp and no loader-version gate. Existing minimum-SDK checks are unchanged.
 *  2. SHARED READ BUDGET. The added member Reader is SEEDED with the bound capture's actual calls/bytes BEFORE any added SDK read, so Reader::get refuses at the 2165-call / 20000-byte ceiling
 *     BEFORE issuing a read that would cross it. The aggregate reported is the actual total of capture reads plus added reads, counted once.
 * A change after the last check cannot be observed by any reader (the parent revalidates at its effect). */
#ifndef EIF_REMOVAL_OWNER_CAPTURE_CANDIDATE_INC
#define EIF_REMOVAL_OWNER_CAPTURE_CANDIDATE_INC
#include "actor_stock_record.h"
enum {EIF_OC_REFUSED=0,EIF_OC_CAPTURED=1,EIF_OC_UNAVAILABLE=2};
enum {
 EIF_OCR_NONE=0,EIF_OCR_ARGUMENT,EIF_OCR_THREAD,EIF_OCR_CAPTURE,EIF_OCR_IDENTITY,EIF_OCR_EPOCH,EIF_OCR_MEMBER_READ,EIF_OCR_MEMBER_COHERENCE,EIF_OCR_MEMBER_DRIFT,EIF_OCR_RECORD,EIF_OCR_SOURCE,EIF_OCR_BUDGET,
 EIF_OCR_SESSION,EIF_OCR_MODULE_CONTEXT,EIF_OCR_FINAL_IDENTITY
};
enum {EIF_OC_MAX_CALLS=2165,EIF_OC_MAX_BYTES=20000};   /* the destination reader's own accounting ceilings (asr_capture and Reader::get), not engine limits */
_Static_assert(sizeof(ro_original_state)==sizeof(void*),"SDK original slot contract: function pointer and void* representation");
typedef struct EifOwnerCaptureContext {
 AsrConfig source;BoundSnapshot owner;ExtraMemberObservation member;ExtraSlotEvidence evidence;   /* the fresh bound-member evidence the identity was verified against */
 InventorySlotHandle handle;uint64_t registration;uint32_t member_entity,actor,active_selector,held;unsigned settled,interaction_admissible;
 void* volatile* state_slot;void* volatile* apply_slot;   /* addresses of ro_original_state and extra_select_original; the VALUES are read by the dispatcher, never cached here */
 unsigned state_original_present,apply_original_present;   /* facts at capture time only */
 unsigned read_calls,read_bytes;                          /* ACTUAL aggregate SDK reads of the whole operation (bound capture + added member reads), counted once */
} EifOwnerCaptureContext;
static unsigned eif_oc_result(unsigned* reason,unsigned result,unsigned why){if(reason)*reason=why;return result;}
/* One sample of the context every read of the operation must share. Nothing here mutates anything. */
typedef struct EifOcContext {HfSession session;size_t game_size,exe_size;uintptr_t game,exe;unsigned mission;} EifOcContext;
static unsigned eif_oc_sample(const ExtraPlatformReader* platform,EifOcContext* out)
{
 EifOcContext c;memset(&c,0,sizeof c);
 if(!platform->api||!platform->mod||!uss_sdk_compatible(platform->api)||!platform->api->session||!platform->api->module_base||!platform->api->game_state)return 0;
 c.game=platform->api->module_base("game.dll",&c.game_size);c.exe=platform->api->module_base("helldivers2.exe",&c.exe_size);
 c.mission=platform->api->game_state(platform->mod)==HF_STATE_MISSION;platform->api->session(platform->mod,&c.session);
 *out=c;return 1;
}
/* The context is acceptable only if it is still the one the platform was pinned to, mission state holds, and the SEMANTIC session is unchanged. */
static unsigned eif_oc_context_reason(const ExtraPlatformReader* platform,const EifOcContext* start,const EifOcContext* now)
{
 if(now->game!=platform->game||now->game_size!=platform->game_size||now->exe!=platform->exe||now->exe_size!=platform->exe_size||!now->mission||
    now->game!=start->game||now->game_size!=start->game_size||now->exe!=start->exe||now->exe_size!=start->exe_size)return EIF_OCR_MODULE_CONTEXT;
 if(!asr_session_equal(&start->session,&now->session))return EIF_OCR_SESSION;
 return EIF_OCR_NONE;
}
/* Identity as of NOW: the real registry gate over the fresh evidence plus the sidecar still being current for that evidence. */
static unsigned eif_oc_identity_now(const EifPreflightIdentity* id,const ExtraSlotEvidence* evidence)
{
 EifPreflightReport pf;
 if(eif_removal_preflight(id,evidence,EIF_ENCLOSE_NONE,&pf)==EIF_PF_REFUSED_IDENTITY)return 0;
 return CAND_SLOT.phase==EXTRA_BOUND&&CAND_SLOT.registration==id->registration&&extra_slot_current(&CAND_SLOT,evidence);
}
/* Core. seed_calls/seed_bytes are AUTHORED accounting seeds used only by tests to place the shared budget near its ceiling; the public entry passes 0/0. Output is written ONLY on CAPTURED. */
static unsigned eif_oc_capture_core(const EifPreflightIdentity* id,EifOwnerCaptureContext* out,unsigned* reason,unsigned seed_calls,unsigned seed_bytes)
{
 ExtraPlatformCapture cap={0};EifOwnerCaptureContext ctx={0};Reader reader={0};ExtraMemberObservation again={0};EifOcContext start,end;unsigned why;
 const ExtraPlatformReader* platform=&cand_session.runtime.platform;uint64_t registry,resource;
 if(reason)*reason=EIF_OCR_NONE;
 if(!id||!out)return eif_oc_result(reason,EIF_OC_REFUSED,EIF_OCR_ARGUMENT);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId())return eif_oc_result(reason,EIF_OC_REFUSED,EIF_OCR_THREAD);
 /* 0. outer bracket OPENS before any read of the operation */
 if(!eif_oc_sample(platform,&start)||(why=eif_oc_context_reason(platform,&start,&start))!=EIF_OCR_NONE)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_MODULE_CONTEXT);
 /* 1. the EXISTING fresh bound-member capture (its own before/after coherence included) */
 if(!dis_capture_bound(&cand_session,&cap)||!cap.valid||!cap.evidence.complete)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_CAPTURE);
 /* 2. the REAL registry identity against that fresh evidence (owner thread, registry, handle, sidecar, registration, member, imr_lookup) */
 if(cap.evidence.member.entity!=id->member||!eif_oc_identity_now(id,&cap.evidence))return eif_oc_result(reason,EIF_OC_REFUSED,EIF_OCR_IDENTITY);
 /* 3. immutable session context must be the very one the capture used */
 if(!cand_session.epoch_cell||cand_session.epoch_cell!=platform->epoch||!platform->api||!cand_api||platform->api!=cand_api||!platform->mod||
    cap.evidence.owner.instance.session!=platform->epoch)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_EPOCH);
 /* 4. SHARED BUDGET: seed the added Reader with the capture's actual accounting BEFORE any added read, so Reader::get refuses before issuing a read that would cross the aggregate ceiling */
 reader.api=platform->api;reader.slot=-1;reader.calls=cap.read_calls+seed_calls;reader.bytes=cap.read_bytes+seed_bytes;
 if(reader.calls>=EIF_OC_MAX_CALLS||reader.bytes>=EIF_OC_MAX_BYTES)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_BUDGET);
 /* 5. complete ExtraMemberObservation via the SAME qualified member reader, twice (exact equality) */
 registry=cap.evidence.owner.instance.registry;resource=binding_u64(cap.evidence.descriptor);
 if(!extra_member_capture(extra_platform_read,&reader,platform->epoch,registry,cap.inventory.roots[4],id->member,resource,&ctx.member)||
    !extra_member_capture(extra_platform_read,&reader,platform->epoch,registry,cap.inventory.roots[4],id->member,resource,&again))
  return eif_oc_result(reason,EIF_OC_UNAVAILABLE,reader.failure&&!strcmp(reader.failure,"READ_BOUNDS")?EIF_OCR_BUDGET:EIF_OCR_MEMBER_READ);
 if(memcmp(&ctx.member,&again,sizeof ctx.member))return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_MEMBER_DRIFT);
 if(!entity_instance_equal(&ctx.member.instance,&cap.evidence.member)||memcmp(ctx.member.descriptor,cap.evidence.descriptor,24)||ctx.member.parent!=cap.evidence.parent||
    ctx.member.parent!=cap.inventory.avatar||ctx.member.instance.entity!=id->member)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_MEMBER_COHERENCE);
 if(!cap.action.action.record)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_RECORD);
 /* 6. AsrConfig from the ACTUAL current owner objects; requested target stays caller/native-chosen (0), never a fixed fallback */
 ctx.source=(AsrConfig){platform->api,platform->mod,platform->game,platform->exe,platform->game_size,platform->exe_size,&cand_session.epoch_cell,cand_session.epoch_cell,
  cap.inventory.avatar,0,(uintptr_t)cap.inventory.roots[2],(uintptr_t)cap.action.action.record,EIF_OC_MAX_CALLS,EIF_OC_MAX_BYTES};
 if(!ctx.source.api||!ctx.source.mod||!ctx.source.game||!ctx.source.exe||!ctx.source.game_size||!ctx.source.exe_size||!ctx.source.inventory_manager||!ctx.source.actor)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_SOURCE);
 /* actual aggregate, once: capture reads + added reads (authored seeds are not reads) */
 ctx.read_calls=reader.calls-seed_calls;ctx.read_bytes=reader.bytes-seed_bytes;
 if(reader.calls>EIF_OC_MAX_CALLS||reader.bytes>EIF_OC_MAX_BYTES)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_BUDGET);
 ctx.owner=cap.evidence.owner;ctx.evidence=cap.evidence;ctx.handle=id->handle;ctx.registration=id->registration;ctx.member_entity=id->member;ctx.actor=cap.inventory.avatar;
 ctx.active_selector=cap.inventory.active_selector;ctx.held=cap.inventory.held;ctx.settled=cap.evidence.settled;ctx.interaction_admissible=cap.interaction_admissible;   /* raw facts; attachment is NOT inferred */
 /* 7. addresses of the real SDK-managed original variables (the SDK writes each original through a void**); presence flags are capture-time facts only */
 ctx.state_slot=(void* volatile*)&ro_original_state;ctx.apply_slot=(void* volatile*)&extra_select_original;
 ctx.state_original_present=InterlockedCompareExchangePointer((PVOID volatile*)ctx.state_slot,NULL,NULL)!=NULL;
 ctx.apply_original_present=InterlockedCompareExchangePointer((PVOID volatile*)ctx.apply_slot,NULL,NULL)!=NULL;
 /* 8. outer bracket CLOSES: same semantic context as the start, epoch unchanged, and the exact current identity again. A failure leaves output untouched and changes NOTHING in the owner or session. */
 if(!eif_oc_sample(platform,&end))return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_MODULE_CONTEXT);
 if((why=eif_oc_context_reason(platform,&start,&end))!=EIF_OCR_NONE)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,why);
 if(cand_session.epoch_cell!=platform->epoch)return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_EPOCH);
 if(!ro_owner_thread()||id->thread!=GetCurrentThreadId()||!eif_oc_identity_now(id,&cap.evidence))return eif_oc_result(reason,EIF_OC_UNAVAILABLE,EIF_OCR_FINAL_IDENTITY);
 *out=ctx;return eif_oc_result(reason,EIF_OC_CAPTURED,EIF_OCR_NONE);
}
static unsigned eif_capture_removal_owner_context(const EifPreflightIdentity* id,EifOwnerCaptureContext* out,unsigned* reason)
{return eif_oc_capture_core(id,out,reason,0,0);}
#endif
