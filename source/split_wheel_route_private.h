#ifndef EIF_SPLIT_WHEEL_ROUTE_PRIVATE_H
#define EIF_SPLIT_WHEEL_ROUTE_PRIVATE_H
#include "split_contract_v1.h"

/* Optional, versioned private Utility Belt capability. No v1 port layout changes. */
#define EIF_SPLIT_WHEEL_ROUTE_EXPORT "eif_split_equipment_route_v1"
typedef enum EifSplitWheelRoute {
    EIF_SPLIT_ROUTE_DEFAULT=0,
    EIF_SPLIT_ROUTE_DEDICATED=1
} EifSplitWheelRoute;

/* Owner update only. OK commits the route; wheel input can remain blocked
 * while an earlier activation dismisses. Use the existing resolved ticket.
 * Report provider loss as DEFAULT. Report context loss through wheel input. */
typedef EifSplitStatus (*EifSplitSetWheelRoute)(EifSplitTicket ticket,uint32_t route);

#endif
