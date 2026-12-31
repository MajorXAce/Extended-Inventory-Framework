#ifndef EIF163_EXTRA_SELECTOR_H
#define EIF163_EXTRA_SELECTOR_H
#ifdef EIF_SPLIT_PROVIDER
/* Extra-slot numbers are handed out when slot registration closes (slot_table.h) and stay until the game closes.
 * The values here are what USS alone receives. eif_single_number stands in for the fixed EIF163_EXTRA_SELECTOR the
 * build used to set (10, USS's second slot): the code keyed on it follows the second carried slot, or the only one. */
#include <stdint.h>
static uint32_t eif_single_number=10u, eif_wheel_number[2]={9u,10u};
#undef EIF163_EXTRA_SELECTOR
#define EIF163_EXTRA_SELECTOR eif_single_number
#else
#ifndef EIF163_EXTRA_SELECTOR
#define EIF163_EXTRA_SELECTOR 9
#endif
#if EIF163_EXTRA_SELECTOR != 9 && EIF163_EXTRA_SELECTOR != 10
#error Only selectors 9 and 10 are admitted for this single-slot comparison
#endif
#endif
#endif
