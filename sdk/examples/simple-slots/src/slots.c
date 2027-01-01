/* Your extra weapon slots. This is the only code file you need to edit.
 *
 * Each block from { to }, is one slot:
 *   - To add a slot, copy a whole block and change its name, label and weapons.
 *   - To remove a slot, delete its whole block.
 *   - Keep the comma after every line and every block.
 *
 * .name     the slot's permanent ID. Players never see it. Do not change it after you release your mod.
 * .label    the readable name. Change it whenever you like.
 * .accepts  which weapons are allowed in this slot, separated by commas. The slot holds one of them at a time.
 *
 * Find weapon names in HellForge's folder: app\sdk\hellforge_content.h. Search for the weapon, for example RAILGUN.
 * Two weapons have their own EIF names: EIF_WEAPON_C4 (the C4 detonator) and EIF_WEAPON_SOLO_SILO (its remote).
 *
 * This version of EIF does not add a key for your slots. See the guide before you release a mod made from this example.
 * If the mod does not build, fix the first error shown. Later errors are often caused by the first one. */
#include "eif.h"
#include "hellforge_content.h"

static const EifSlot slots[] = {
    /* One slot. It holds either an EAT-17 or a Leveller, one at a time. */
    {
        .name = "anti_tank",
        .label = "Anti-Tank",
        .accepts = {HF_ENTITY_EAT17_EXPENDABLE_ANTITANK, HF_ENTITY_EAT411_LEVELLER},
    },
    {
        .name = "railgun",
        .label = "Railgun",
        .accepts = {HF_ENTITY_RS422_RAILGUN},
    },
    {
        .name = "recoilless",
        .label = "Recoilless",
        .accepts = {HF_ENTITY_GR8_RECOILLESS_RIFLE},
    },
};

/* Gives the list above to EIF. Leave this line as it is. */
EIF_MOD(slots)
