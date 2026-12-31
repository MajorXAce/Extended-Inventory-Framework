/* Each block defines one carried slot. Copy or remove a block to change the list.
 * All mods share 16 carried slots. Register one list per mod. The entire list must fit.
 * Keep each .name stable and unique within your mod. Use .label for display.
 * List 1 to 16 distinct weapon IDs in .accepts. Use EIF_WEAPON_C4 for the detonator
 * and EIF_WEAPON_SOLO_SILO for the designator. See the V1 guide for setup. */
#include "eif.h"
#include "hellforge_content.h"

static const EifSlot slots[] = {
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

EIF_MOD(slots)
