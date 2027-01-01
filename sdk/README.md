# Add your own weapon slots

Use Extended Inventory Framework (EIF) to add extra weapon slots to Helldivers 2. You start from a working example and change a short list. You don't need to know how to program, and you don't need Visual Studio. HellForge builds the mod for you.

Start with the [simple-slots](examples/simple-slots) example. It's a complete mod that adds three slots.

**Before you start:** EIF 0.1.0 doesn't add a key for your slots. Weapons can go into the example's slots, but the example has no key to draw them. To let players draw them, your mod needs its own key and some code. See [For programmers](#for-programmers). A simpler way to add keys is planned.

## What you need

- HellForge 0.5
- Extended Inventory Framework 0.1.0 or newer, **or** Extended Utility Belt 0.9.0 or newer. You only need one.
- A text editor, such as Notepad

## Make your mod

1. In HellForge, open the **MODS** page and choose **Open mods folder**.
2. Copy the example's whole folder into the mods folder. Rename the folder to suit your mod.
3. Open `hellforge-mod.json` and change `id`, `name` and `description`. The ID looks like `yourname.my-mod`, in lowercase. Don't change it after you release your mod.
4. Open `src/slots.c` and change the slots.
5. Turn on your mod and EIF (or Extended Utility Belt), then press **PLAY**.

HellForge builds your mod when the game starts. The first time, it also downloads the tools it needs, so that start can take longer. After you change the code, save it and start the game again.

Leave `eif.h`, `official-query.h` and `public-query.h` as they are. They connect your mod to EIF.

## Change a slot

```c
{
    .name = "railgun",
    .label = "Railgun",
    .accepts = {HF_ENTITY_RS422_RAILGUN},
},
```

| Setting | What to write |
|---|---|
| `.name` | A permanent ID that players never see. Use a different one for each slot, and don't change it after release. |
| `.label` | The readable name. You can change it at any time. |
| `.accepts` | Which weapons are allowed in this slot, separated by commas. |

Each slot holds **one weapon at a time**. If you list several weapons in `.accepts`, the slot takes any one of them. To carry two weapons at once, add two slots.

To add a slot, copy a whole block. To remove one, delete the whole block.

**Finding a weapon's name:** in your HellForge folder, open `app\sdk\hellforge_content.h` and search for the weapon. Copy the name that starts with `HF_ENTITY_`. Two weapons use EIF's own names:

| Weapon | Name |
|---|---|
| C4 detonator | `EIF_WEAPON_C4` |
| Solo Silo remote | `EIF_WEAPON_SOLO_SILO` |

**C4 and the Solo Silo:** Extended Utility Belt already has slots for both. If your mod lists them too, neither mod gets them for players who use both.

**Limits:** all installed mods can add 16 slots between them. If a mod's complete list doesn't fit, EIF refuses that mod's list; earlier accepted lists remain. Separately, one slot's `.accepts` list can name up to 16 weapons. If two mods list the same weapon, neither gets it, and EIF writes that in its log.

## Check that it worked

After starting the game, open **CONSOLE**, choose **Open session logs**, and open the log named after your mod's ID.

| What you see | What to do |
|---|---|
| `EIF accepted 3 slot(s)` | Your slots were added. The number matches your list. |
| `No slots were added: EIF's slot interface is unavailable` | Check that EIF or Extended Utility Belt is enabled, restart, and consult the EIF log if it persists. |
| `EIF refused the slots:` | Read the reason after the colon and fix your list. |
| The mod says **DID NOT COMPILE** | Fix the **first** error only, save, and start the game again. To check for errors without starting the game, use **Build now** in the mod's **⋮** menu. |

Two common build errors:

| Error | Usual cause |
|---|---|
| `use of undeclared identifier 'HF_ENTITY_...'` | The weapon's name is misspelled. |
| `member reference base type` or `expected` | A comma is missing at the end of the line above. |

## Share your mod

1. Raise `version` in `hellforge-mod.json`.
2. In your mod's **⋮** menu, choose **Prepare for sharing**. HellForge makes a ZIP to upload.
3. Tell players your mod needs EIF 0.1.0 or newer, or Extended Utility Belt 0.9.0 or newer. Please link to those mods instead of including them, so players can update them separately.

Players don't need to build anything themselves. HellForge does it when they start the game.

## When HellForge can't build a mod

HellForge builds ordinary C and C++ files in the `src` folder. It can't build a mod that:

- includes assembly files (`.asm`)
- uses Visual Studio's `__try` and `__except`
- needs its own compiler settings or build script

Those mods must include a ready-made DLL and set `"prebuilt": true`. HellForge builds the example here. EIF and Extended Utility Belt are prebuilt because they use the first two items. You don't need to build either one to make your own mod.

## For programmers

- Already have `hellforge_mod_init`? Call `EIF_ADD_SLOTS(hf, mod, slots)` inside it instead of using `EIF_MOD(slots)`. It returns 0 when EIF will be asked. The log shows whether EIF accepted the slots.
- Call `eif_draw(hf, mod, "railgun")` from a function you gave to `on_game_thread`.
- The example has no key code. If you add a key, make sure it does nothing while the player is typing or in a menu.
- Include `eif.h` in one `.c` file only, and call `eif_draw` from that file. Other files get a separate connection that always answers `EIF_SLOT_NOT_READY`.
- EIF 0.1.0 can't tell your mod what a slot holds or when it changes.

The example and the three EIF files are free to copy and change. See [LICENSE](LICENSE).
