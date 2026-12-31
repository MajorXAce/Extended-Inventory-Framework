/* Session-long target/context binding. No code patch or native invocation. */
#ifndef USS_ACTIVE_MEMBER_CALL_BINDING_H
#define USS_ACTIVE_MEMBER_CALL_BINDING_H
#include "active_member_call_windows.h"
/* Prepare a session-long original target before any wrapper can be reached.
 * Caller must establish exact build/code identity; this validates address bounds only.
 * No slot/API/game-thread context is needed, and resolver remains disabled. */
int active_call_prepare_native(uintptr_t game,size_t game_size,uintptr_t native_target);
int active_call_native_ready(uintptr_t game,size_t game_size,uintptr_t native_target);
int active_call_bind_dormant(const ActiveMemberSdk* context,uintptr_t native_target);
/* Arm only from the bound game thread with the exact bound lifetime tokens.
 * Per-call native/context guards remain authoritative; arming is not a native call. */
int active_call_arm(uint64_t epoch,uint64_t registration);
/* Disable from any thread. Returns1 only when no resolver is reading context.
 * On0 keep borrowed storage unchanged and poll later; do not wait/spin in a hook. */
int active_call_disable(void);
#ifdef EIF_SPLIT_RESIDENT_OWNER
int active_call_detach_retired_owner(const InventoryMembershipRegistry*);
#endif
/* Permanently reject future arms before releasing borrowed context storage.
 * Same drain rule as disable: on0 keep storage intact and poll retirement later.
 * Drains HELPER reads only, not the native consumer's later use of a member id. */
int active_call_retire(void);
/* Fixed cumulative diagnostic counters; no logging, allocation or context reads. */
void active_call_stats(uint64_t* calls,uint64_t* overrides);
uint64_t active_call_helper(const ActiveCallCapture* capture);
extern void active_call_bridge(void);
#endif
