/* The extra items on other players' characters, as the game's own pickup and drop messages name them. EIF sends no
 * message of its own. */
#ifndef EIF_ACQUISITION_CHANNEL_H
#define EIF_ACQUISITION_CHANNEL_H
#include <stdint.h>

enum { AC_MIN_SELECTOR = 9, AC_MAX_SELECTOR = 0xffff };
/* Places for other players' items, as many as the added-slot table holds. Not a player count: anything past it is
 * left to the game and logged. */
enum { AC_ITEMS = 64 };
typedef struct AcWire { uint64_t serial; uint32_t actor, member, selector; } AcWire;   /* network ids */

/* One extra item this PC's own character has registered. */
typedef struct AcCarried { uint32_t actor, member, selector; } AcCarried;
#endif
