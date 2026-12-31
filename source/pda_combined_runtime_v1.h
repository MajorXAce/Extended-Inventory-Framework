#ifndef EIF_COMBINED_PDA_RUNTIME_V1_H
#define EIF_COMBINED_PDA_RUNTIME_V1_H

#include "pda_fixed_request.h"
#include "split_contract_v1.h"

#define EIF_COMBINED_PDA_SET_MODE_EXPORT "eif_private_combined_set_pda_mode_v1"

typedef EifSplitStatus (*EifCombinedPdaSetMode)(
    EifSplitTicket ticket, UssReadFixedPdaMode requester, uint32_t mode);

#endif
