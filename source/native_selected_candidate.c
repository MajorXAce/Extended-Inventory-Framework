#include "hellforge_mod.h"
#define EIF_SLOT_TABLE 1 /* the added-slot table is filled and answers the game's slot lookup (slot_get.inc) */
#undef HF_MOD_EXPORT
#define HF_MOD_EXPORT static
#define hellforge_mod_init ael_baseline_init
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
static void tmp_experiment_subscribe(HfMod* mod);
#endif
#include <intrin.h>
#include "correction_candidate.c"
#undef hellforge_mod_init
#ifdef EIF_163_PAIR_PICKUP
#if !defined(EIF_PRE_PICKUP_ACTOR_DOMAIN) || !defined(EIF_FRAME_CONTEXT_PREPARATION) || !defined(HIC_PICKUP_COMPLETION)
#error the configured pickup profile requires the owning completion providers
#endif
static int eif_pair_supply(void);
#ifdef EIF_SPLIT_PROVIDER
#include "split_provider_boot.inc"
#endif
static const uint32_t* eif_pair_configured_selectors(void);
static unsigned eif_pair_pickup_handles(InventorySlotHandle* handles,const HfSession*);
static unsigned ael_resume_pair_slot(unsigned index);
#if !UPR_HUD_DRAW
static void utility_wheel_withdraw(void);
static void utility_wheel_key_tick(unsigned foreground,unsigned down);
#ifdef EIF_R776_HOST
static void ewn_take_confirm(void);
static void ewn_worker_withdraw(void);
#endif
#define UTILITY_WHEEL_TEST_KEY VK_F6
#endif
#endif
#define hellforge_mod_init apc_lookup_init
#include "ads_exit_lookup_candidate.inc"
#undef hellforge_mod_init
#undef HF_MOD_EXPORT
#define HF_MOD_EXPORT __declspec(dllexport)
#include "native_selected_lifetime_candidate.inc"
#include "ads_correlated_candidate.inc"

#include "removal_preflight_candidate.inc"
#include "removal_local_consumers.inc"
#include "removal_owner_capture_candidate.inc"
#include "removal_departure_commit_candidate.inc"
#include "extra_membership_release.h"
#include "removal_release_observation_candidate.inc"
#include "release_only_owner_candidate.inc"

#include "removal_owner_dispatch.inc"
#include "owner_post_return_release_caller.inc"

#include "successor_consumer_handover.inc"

#include "successor_registration_binding.inc"
#include "current_operation.inc"

#include "successor_activation.inc"

#include "consumer_observation.inc"

#ifdef EIF_UTILITY_POPUPS
static void up_note_pickup(uint32_t,uint32_t); /* utility_popups.inc */
static void up_note_loss(uint32_t,uint32_t);
static void up_note_death(uint32_t,uint32_t);
#endif
#ifdef EIF_PRE_PICKUP_ACTOR_DOMAIN
#include "pre_pickup_actor_domain.inc"
#endif
#ifdef EIF_163_PAIR_PICKUP
#include "pair_selection_owner.inc"
#ifdef EIF_SAMPLES_OBSERVER_REAPPLY
#include "samples_observer_replica.inc"
#include "samples_observer_reapply.inc"
#endif
#if defined(EIF_HOST1_PUBLICATION_FIX) && defined(EIF_HOST1_ACQUISITION_CHANNEL)
#include "host1_carried.inc"
#endif
#if !UPR_HUD_DRAW
#include "utility_wheel_prototype.inc"
#if defined(EIF_R761_HOST)||defined(EIF_EQUIPMENT_WHEEL)
#include "equipment_wheel_sibling.inc"
#endif
#include "equipment_wheel_native.inc"
#ifdef EIF_DEFAULT_THROWABLE_WHEEL
#include "default_throwable_wheel.inc"
#endif
#include "temporary_equip_provider_sites.inc"
#include "utility_wheel_test_consumer.inc"
#include "manual_drop_native.inc"
#ifdef EIF_DEATH_DROP
#include "death_drop.inc"
#endif
#include "carried_shadow.inc"
#include "slot_get.inc"
#ifdef EIF_UTILITY_COPIES
#include "utility_copies.inc"
#endif
#ifdef EIF_HOLSTER_POSITIONS
#include "holster_position.inc"
#endif
#ifdef EIF_PDA_HIDE
#ifndef EIF_HOLSTER_POSITIONS
#error EIF_PDA_HIDE needs EIF_HOLSTER_POSITIONS
#endif
#include "pda_hide.inc"
#endif
#ifdef EIF_PING_CARRIED
#include "ping_carried.inc"
#endif
#ifdef EIF_UTILITY_POPUPS
#include "utility_popups.inc"
#endif
#ifdef EIF_EMPTY_SLOT_RETURN
#include "empty_slot_return.inc"
#endif
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
#include "slot_last_weapon.inc"
#endif
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
#include "recovery_departure_readback.inc"
#endif
#ifdef EIF_AMMO_REFILL
#include "ammo_refill.inc"
#endif
#ifdef EIF_EXPEND_LOG
#include "expend_log.inc"
#endif
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
#include "samples_restart.inc"
#endif
#endif
#endif
#ifdef EIF_INPUT_PRESS_LOG
#include "input_press_log.inc"
#endif
#ifdef EIF_SAMPLES_RAGDOLL_RESTART
static void srg_sample(uint64_t* s0,uint64_t* s1)
{
#ifdef EIF_INPUT_PRESS_LOG
    *s0=ipl.s0;*s1=ipl.s1;
#else
    *s0=*s1=0;
#endif
}
#endif
