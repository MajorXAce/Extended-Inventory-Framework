/* The game's "item in slot" function, 9B0720(manager, out, row, slot): the detour sits on its exit for a slot it does not
 * know (9B0782). Slots 1 to 6 never reach it. */
#ifndef USS_EXTRA_GETTER_BRIDGE_H
#define USS_EXTRA_GETTER_BRIDGE_H
#include "extra_runtime_bridge.h"
extern void* stg_original;
extern void stg_detour(void);
#endif
