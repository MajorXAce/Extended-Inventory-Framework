#ifndef EIF_SAMPLES_VISIBILITY_BRIDGE_H
#define EIF_SAMPLES_VISIBILITY_BRIDGE_H

#include <stdint.h>

#define SAMPLES_VISIBILITY_RVA 0x205680u
#define SAMPLES_VISIBILITY_IMAGE_SIZE 0x39e8000u
#define SAMPLES_VISIBILITY_IMAGE_STAMP 0x6ab382e4u

static const unsigned char samples_visibility_entry[]={
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x41,
    0x0f,0xb6,0xf0,0x8b,0xfa,0x8b,0xd9,0xe8,0x24,0x82,0xe9,0xff,0x4c,0x8b,0x50,0x18
};

typedef enum {
    SAMPLES_SETTER_REFUSED, SAMPLES_SETTER_NAMED, SAMPLES_SETTER_BRIDGE
} SamplesSetterRoute;

static SamplesSetterRoute samples_setter_route(uintptr_t named,uintptr_t target,
                                                int image_ok,int executable,int bytes_ok)
{
    if(!target||!image_ok||!executable||!bytes_ok||(named&&named!=target))
        return SAMPLES_SETTER_REFUSED;
    return named?SAMPLES_SETTER_NAMED:SAMPLES_SETTER_BRIDGE;
}

#endif
