#ifndef USS_COMBINED_REQUESTER_PRIVATE_H
#define USS_COMBINED_REQUESTER_PRIVATE_H

#include "declaration_private.h"
#include "split_contract_v1.h"
#include "split_wheel_route_private.h"

#define USS_REQUESTER_HANDOFF_VERSION 1u
#define USS_REQUESTER_HANDOFF_EXPORT "uss_private_requester_bind_v1"

/* Private Core contract. Deliver on the game thread after committed table
 * registration and election. The elected functions remain pinned through
 * the process and enforce the registered owner on every runtime call. */
typedef int (*UssVerifyRegistration)(const UssInitOrigin* requester,
                                    HfMod* provider, HMODULE provider_image);

typedef struct UssRequesterHandoff {
    uint32_t size;
    uint32_t version;
    UssInitOrigin requester;
    HMODULE provider_image;
    HfMod* provider;
    UssVerifyRegistration verify_registration;
    EifSplitPort port;
    EifSplitWheelPort wheel;
    EifSplitSetWheelRoute set_route;
} UssRequesterHandoff;

typedef int (*UssBindRequester)(const UssRequesterHandoff* handoff);

int uss_combined_schedule_requester(const HfApi* api, HfMod* mod);

#endif
