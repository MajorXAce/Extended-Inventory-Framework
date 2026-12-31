/* TARGET-023 candidate (private, offline): proof that a call made INSIDE the native pickup (after the release, at the entry of 9AA290) runs nested in
 * the SAME still-active 97CB47 bridge frame that the pre-observer authenticated. It does not route, claim, release or write anything.
 * It reuses nua_nearest (the provider's own unwind witness) with the bridge's own after-native return address, the same way npp_ancestry does for the
 * outer wrapper. Every operand is compared; any doubt refuses and the caller continues native. */
#ifndef EIF_NESTED_FRAME_PROOF_H
#define EIF_NESTED_FRAME_PROOF_H
#include <windows.h>
#include "direct_pickup_call_bridge.h"
#include "native_pickup_unwind_ancestry.h"
/* Recorded by the pre-observer (dp_pickup_before) for the frame it authenticated, on the owner thread. */
typedef struct NfpPre {unsigned used,thread;uint64_t frame_address,actor,member,role;} NfpPre;
/* Register operands at the 9AA290 entry: EDX = actor, R8D = incoming member, R9D = role (pinned: 9AE20A..9AE215). */
typedef struct NfpRegs {uint32_t actor,member,role;} NfpRegs;
typedef enum NfpResult {NFP_REFUSED=0,NFP_OK,NFP_THREAD,NFP_TARGET,NFP_NOT_FOUND,NFP_NESTED_RETURN,NFP_FRAME_MISMATCH,NFP_ORDER} NfpResult;
static inline void nfp_record(NfpPre* pre,const DpPickupCallFrame* frame)
{if(!pre||!frame)return;*pre=(NfpPre){1,GetCurrentThreadId(),(uint64_t)(uintptr_t)frame,frame->actor,frame->member,frame->original_role};}
/* bridge_return_pc = dp_pickup_after_native (the address 9AE030 returns to); nested_return_pc = the exact return of the nested call (game+0x9AE21A). */
static __declspec(noinline) NfpResult nfp_check(const NfpPre* pre,const NfpRegs* regs,uint64_t bridge_return_pc,uint64_t nested_return_pc,NuaResult* detail)
{
 CONTEXT c;ULONG_PTR low,high;NuaWitness bridge={0},nested={0};NuaResult r;
 if(detail)*detail=NUA_INVALID;
 if(!pre||!regs||!pre->used||!bridge_return_pc||!nested_return_pc)return NFP_REFUSED;
 if(GetCurrentThreadId()!=pre->thread)return NFP_THREAD;
 if(regs->actor!=(uint32_t)pre->actor||regs->member!=(uint32_t)pre->member||regs->role!=(uint32_t)pre->role)return NFP_TARGET;
 RtlCaptureContext(&c);GetCurrentThreadStackLimits(&low,&high);
 r=nua_nearest(&c,nested_return_pc,0,1,low,high,16,&nested);if(detail)*detail=r;
 if(r!=NUA_MATCH)return r==NUA_METADATA_MISSING||r==NUA_FAULT||r==NUA_STACK?NFP_NOT_FOUND:NFP_NESTED_RETURN;
 r=nua_nearest(&c,bridge_return_pc,0x90,sizeof(DpPickupCallFrame),low,high,16,&bridge);if(detail)*detail=r;
 if(r!=NUA_MATCH)return NFP_NOT_FOUND;
 if(nested.steps>=bridge.steps||nested.wrapper_stack>=bridge.wrapper_stack)return NFP_ORDER;       /* the nested call is strictly inside the bridge call */
 if(bridge.frame_address!=pre->frame_address)return NFP_FRAME_MISMATCH;                              /* the NEAREST bridge frame is the authenticated one */
 return NFP_OK;
}
#endif
