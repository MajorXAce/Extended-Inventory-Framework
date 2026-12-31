#ifndef EIF_COMBINED_PDA_FIXED_REQUEST_H
#define EIF_COMBINED_PDA_FIXED_REQUEST_H

#include "declaration_private.h"

#define USS_FIXED_PDA_EXPORT "uss_private_combined_pda_mode_v1"
#define USS_FIXED_PDA_WHEN_OCCUPIED 0u

typedef int (*UssReadFixedPdaMode)(const UssInitOrigin* origin, uint32_t* out_mode);

#endif
