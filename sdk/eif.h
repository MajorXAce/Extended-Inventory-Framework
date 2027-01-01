/* Connects your mod to Extended Inventory Framework (EIF). You do not need to edit this file.
 *
 * Write your slots in your own file, as the example mod does. Each setting is explained at EifSlot below.
 * When EIF releases a newer version of this file, replace all three: eif.h, official-query.h and public-query.h.
 *
 * Include eif.h in ONE .c file only, and call eif_draw from that same file. Every .c file that includes it gets its own
 * separate connection, so eif_draw answers EIF_SLOT_NOT_READY in any file that did not add the slots. */
#ifndef EIF_H
#define EIF_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include "hellforge_mod.h"

#define EIF_HEADER_VERSION 1u

#define EIF_ACCEPTS 16          /* weapons one slot can list */
#define EIF_NAME_BYTES 32       /* longest slot name or label, including the ending zero */

/* Weapons whose HellForge constant is not the item you carry. Use these names in .accepts. */
#define EIF_WEAPON_C4        0x51F50D6321F52F3Dull   /* the C4 detonator (HF_ENTITY_BMD_C4_PACK is the backpack) */
#define EIF_WEAPON_SOLO_SILO 0xFC13460592CA79AAull   /* the Solo Silo targeting remote */

/* One extra slot. New settings are only ever added at the end, so your mod keeps working.
 *
 * .name     Required. The slot's permanent ID inside your mod, 1 to 31 bytes. Players never see it. Do not change it after
 *           you release your mod. Each slot in your mod needs a different one.   Example: .name = "railgun"
 * .label    Required. The readable name, 1 to 31 bytes. You can change it whenever you like.
 *           Plain English letters are one byte each; accented and other letters use more.   Example: .label = "Railgun"
 * .accepts  Required. Which weapons are allowed in this slot. The slot holds one weapon at a time and takes any weapon on
 *           its list. List up to 16 different weapons for each slot; this does not limit how many slots you can add.
 *           Find weapon names in HellForge's hellforge_content.h.   Example: .accepts = {HF_ENTITY_RS422_RAILGUN} */
typedef struct EifSlot {
    const char* name;               /* permanent ID inside your mod. Keep it the same after release. */
    const char* label;              /* readable name, change it whenever you like. EIF logs it and gives it to the
                                     * game when the game asks for the slot's name. */
    uint64_t accepts[EIF_ACCEPTS];  /* weapons this slot can hold (HF_ENTITY_...) */
} EifSlot;

/* ---- what passes between your mod and EIF. You do not need anything below to write slots.c. ---- */
typedef enum EifSlotResult {
    EIF_SLOT_OK = 0,
    EIF_SLOT_NOT_READY = 1,  /* try again later */
    EIF_SLOT_REFUSED = 2
} EifSlotResult;

typedef struct EifRegistration {
    uint32_t size;              /* sizeof(EifRegistration) */
    uint32_t header_version;
    const char* mod_id;
    const EifSlot* slots;
    uint32_t count, slot_size;
    char reason[192];           /* EIF writes why it refused */
} EifRegistration;

typedef EifSlotResult (*EifRegisterFn)(EifRegistration* registration);
typedef EifSlotResult (*EifDrawFn)(const char* mod_id, const char* slot_name);
#define EIF_REGISTER_EXPORT "eif_register_v1"
#define EIF_DRAW_EXPORT "eif_draw_v1"

#include "official-query.h"

#ifndef EIF_PROVIDER_BUILD /* EIF itself only needs the types above */
static EifBindingV1 eif_client_binding;
static EifQueryFn eif_client_query;
static HfMod* eif_client_mod;
static const HfApi* eif_client_hf;
static EifRegistration eif_client_slots;
typedef void (*EifClientLogFn)(HfMod* mod, const char* format, ...);
static EifClientLogFn eif_client_log;

/* Draw the weapon in one of your slots. slot_name is the slot's .name.
 * EIF_SLOT_OK: EIF accepted the request. EIF_SLOT_NOT_READY: try again later. EIF_SLOT_REFUSED: it cannot be drawn now,
 * for example because the slot is empty.
 * Call it from a function you gave to hf->on_game_thread. */
static inline EifSlotResult eif_draw(const HfApi* hf, HfMod* mod, const char* slot_name)
{
    return hf && hf->version >= EIF_MINIMUM_SDK_VERSION &&
        EIF_HF_API_HAS(hf, mod_id) && hf->mod_id &&
        eif_client_binding.draw && eif_client_mod == mod && hf == eif_client_hf
        ? eif_client_binding.draw(hf->mod_id(mod), slot_name) : EIF_SLOT_NOT_READY;
}

/* One mod DLL has one slot list, kept here until every mod has loaded. */
static void eif_client_register(HfMod* mod, HfEvent event, void* user)
{
    EifQueryFn query = eif_official_query(eif_client_hf, mod);
    EifQueryV1 request = {sizeof request, EIF_CARRIED_SLOTS_INTERFACE, 1};
    EifBindingV1 binding = {.size = sizeof binding};
    EifSlotResult status;
    (void)event;
    (void)user;
    if (!query || !query(eif_client_hf, mod, &request, &binding) ||
        !binding.register_slots || !binding.draw) {
        eif_client_log(mod, "No slots were added: EIF's slot interface is unavailable. Check Extended Inventory "
            "Framework or Extended Utility Belt, then restart the game.");
        return;
    }
    status = binding.register_slots(&eif_client_slots);
    if (status == EIF_SLOT_OK) {
        eif_client_query = query;
        eif_client_binding = binding;
        eif_client_mod = mod;
        eif_client_log(mod, "EIF accepted %u slot(s)", eif_client_slots.count);
    } else
        eif_client_log(mod, "EIF refused the slots: %s", eif_client_slots.reason);
}

/* Returns 0 when the hand-over is scheduled. The order of mods on the Mods page does not matter. */
static inline int eif_add_slots(const HfApi* hf, HfMod* mod, const EifSlot* slots, uint32_t count, uint32_t slot_size)
{
    if (!hf || hf->version < EIF_MINIMUM_SDK_VERSION ||
        !EIF_HF_API_HAS(hf, log) || !hf->log ||
        !EIF_HF_API_HAS(hf, on) || !hf->on ||
        !EIF_HF_API_HAS(hf, mod_id) || !hf->mod_id)
        return 1;
    eif_client_hf = hf;
    eif_client_log = hf->log;
    eif_client_slots.size = sizeof eif_client_slots;
    eif_client_slots.header_version = EIF_HEADER_VERSION;
    eif_client_slots.mod_id = hf->mod_id(mod);
    eif_client_slots.slots = slots;
    eif_client_slots.count = count;
    eif_client_slots.slot_size = slot_size;
    return hf->on(mod, HF_EVENT_GAME_LOADED, eif_client_register, NULL);
}

/* For mods with their own hellforge_mod_init: call this from it. 0 means EIF will be asked once every mod has loaded. */
#define EIF_ADD_SLOTS(hf, mod, list) \
    eif_add_slots(hf, mod, list, (uint32_t)(sizeof(list) / sizeof((list)[0])), (uint32_t)sizeof((list)[0]))

/* For mods that only add slots: supplies hellforge_mod_init. */
#define EIF_MOD(list) \
    HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod) { return EIF_ADD_SLOTS(hf, mod, list); }
#endif /* EIF_PROVIDER_BUILD */
#endif
