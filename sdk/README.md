# Add inventory slots with EIF V1

Start with [the three-slot example](example/slots.c). It registers Anti-Tank, Railgun and Recoilless slots. The Anti-Tank slot accepts two weapons but uses only one slot. The example provides no input binding or equipment wheel.

## Register your slots

1. Give your HellForge mod its own stable ID. Build the example with the public EIF V1 headers and the HellForge SDK 20 headers. Keep the V1 headers together so the helper can find the provider.
2. Edit the static array in the example. Give each slot a permanent `.name` unique within your mod and a readable `.label`. Each field holds 1 to 31 bytes before the terminating zero.
3. Set `.accepts` to 1–16 distinct weapon IDs from `hellforge_content.h`. For the C4 detonator use `EIF_WEAPON_C4`. The C4 backpack is a different item. Use `EIF_WEAPON_SOLO_SILO` for the designator.
4. Keep `EIF_MOD(slots)` if the example supplies your entry point. If you already have `hellforge_mod_init`, call `EIF_ADD_SLOTS(hf, mod, slots)` inside it instead. Pass the array itself and keep it alive through startup.
5. Enable your mod with standalone EIF or a compatible Extended Utility Belt installation. Check your mod’s log for `EIF accepted 3 slot(s)` when using the unchanged example. A zero return from the initialization helper means registration was scheduled. The log confirms whether EIF accepted the list.

## Budget for other mods

All mods share **16 carried slots**. Each mod submits one list. If only two slots remain, a three-slot request fails as a whole. EIF reserves a separate temporary entry for Samples. The 16 weapon IDs allowed in each slot describe what fits in that slot.

The shared limit and overflow behavior were checked offline. The three-slot example was tested in game. Test the combinations you plan to support, especially in multiplayer.

## Draw a weapon

From your own game-thread action, call `eif_draw(hf, mod, "railgun")` for the example’s Railgun slot. Use the same mod and API handles you registered with. Handle `EIF_SLOT_NOT_READY` and `EIF_SLOT_REFUSED` without assuming a weapon was equipped. Your mod chooses the input.

## Compatibility

V1 identifies the EIF interface. SDK 20 is the minimum HellForge API version for this consumer helper. The helper also checks the API table and required functions. A newer API must still provide those functions and have a compatible EIF provider. The release was tested on HellForge 0.5 with SDK 20. The newer API check used a simulated SDK 21 table.

List the minimum EIF version you support and let players use either compatible provider. Distribute your own mod separately so players can update EIF independently.
