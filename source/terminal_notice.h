#ifndef EIF_TERMINAL_NOTICE_H
#define EIF_TERMINAL_NOTICE_H

#include <stdint.h>

enum { EIF_TERMINAL_LOCAL_SHARED_CURRENT = 1 };

/* Private, process-local delivery. The scope is the provider's added-slot
 * service. The role is the affected local owner's role at withdrawal. */
typedef struct EifTerminalNotice {
    uint64_t session, incarnation;
    uint32_t role, reason;
} EifTerminalNotice;

#endif
