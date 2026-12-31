# License scope

This file describes the EIF source distribution. `LICENSE` is MPL-2.0 for project-owned implementation. `LICENSES/MIT-0.txt` is MIT-0 for the public consumer API material and example listed below. The HellForge SDK license is preserved verbatim in `LICENSES/HellForge-LICENSE-SDK.txt`.

| Files | Scope |
| --- | --- |
| `source/hellforge_mod.h`, `source/hellforge_globals.h`, `source/hellforge_functions.h`, `source/hellforge_customization.h`, `source/hellforge_content.h`, `source/hellforge_components.h`, `source/hellforge_ui.h`, `source/hellforge_overlay.h`, `source/hellforge_net.h` | Exact HellForge SDK 20 headers from pinned commit `806685d8`; MIT-0 under the retained SDK license and provenance notice. |
| `motion/src/hellforge_*.h` | The five retained Motion headers under `motion/src/hellforge_*.h` match the SDK 16 headers at HellForge commit `9ca9e476806c52240560cba2721aaf9477b75cca` after normalizing line endings. The exact build-input bytes are retained. These upstream headers use the retained MIT-0 SDK terms. |
| `source/eif.h`, lines 1–50 | EIF public ABI declarations, constants and consumer-facing types; MIT-0. |
| `source/eif.h`, lines 51–106 | Inline client lookup, registration, draw and convenience implementation; MPL-2.0. This split keeps implementation embedded in the public header covered by the implementation license. This row applies to the provider-build copy. The separate public V1 SDK uses MIT-0. |
| Separately distributed public V1 SDK and example | Consumer example; MIT-0.  |
| `icon.png` | Excluded from the software license. See NOTICE.md. |
| `source/**` other than the nine SDK 20 headers and the identified generated text/data exception | Project-owned EIF implementation, including implementation-bearing headers; MPL-2.0. |
| `motion/src/call_retarget_research.h`, `external/research/call_retarget_research.h`, `motion/src/hand_origin.c`, and the remaining project-owned `motion/src/**` files | Recovered project-owned implementation; MPL-2.0, with adapter origin retained in the private provenance record. |
| `build.py`, `build-spec.json`, `tools/make_text_table.py`, and remaining project-owned build/tool inputs | Project-owned implementation and tooling; MPL-2.0. |
| `source/eif_text_table_ids.h`, `data/9ba626afa44a3aa3.patch_0`, and `data/9ba626afa44a3aa3.patch_0.gpu_resources` | Excluded from the blanket project license under the artwork and game-derived asset exclusion. |

Artwork and game-derived assets are excluded from the software license. All rights to existing game assets remain with their respective owners.
