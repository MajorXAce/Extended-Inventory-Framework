#ifndef EIF_SLOT_CAPACITY_H
#define EIF_SLOT_CAPACITY_H

#define EIF_CARRIED_SLOT_LIMIT 16u
#define EIF_FIRST_EXTRA_SELECTOR 9u
/* One additional number is available for the temporary Samples slot. */
#define EIF_LAST_EXTRA_SELECTOR (EIF_FIRST_EXTRA_SELECTOR + EIF_CARRIED_SLOT_LIMIT)
#define EIF_CARRIED_SLOT_LIMIT_TEXT "16"

#endif
