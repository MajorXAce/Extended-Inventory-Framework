#ifndef EIF_SPLIT_PDA_MODE_V1_H
#define EIF_SPLIT_PDA_MODE_V1_H

#include "split_contract_v1.h"

#define EIF_SPLIT_PDA_MODE_EXPORT "eif_split_pda_mode_v1"

typedef enum EifSplitPdaMode {
    EIF_SPLIT_PDA_WHEN_OCCUPIED=0,
    EIF_SPLIT_PDA_ALWAYS=1,
    EIF_SPLIT_PDA_LEAVE_ALONE=2
} EifSplitPdaMode;

/* Private optional operation on the existing game thread and current owner ticket.
 * Supply the caller's original boot request export address. OK records the mode
 * for the existing visibility tick. Discovery or calling this does not install. */
typedef int (*EifSplitPdaBootRequest)(uint32_t* mode);
typedef EifSplitStatus (*EifSplitPdaSetMode)(
    EifSplitTicket ticket,EifSplitPdaBootRequest requester,uint32_t mode);

#endif
