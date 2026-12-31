#pragma once
#include "boot_binding.h"

#define BOOT_MARKER_EXPORT "eif_private_boot_init_v1"

typedef struct BootMarker {
    uint32_t size, version, role, complete;
    const HfApi* api;
    HMODULE image;
    HfMod* mod;
} BootMarker;

static const BootMarker* complete_marker(HMODULE image,unsigned role,const HfApi* api)
{
    const FARPROC symbol=GetProcAddress(image,BOOT_MARKER_EXPORT);
    if(!in_image(image,symbol))return NULL;
    const BootMarker* marker=(const BootMarker*)(const void*)symbol;
    if(!InterlockedCompareExchange((volatile LONG*)&marker->complete,0,0)||
       marker->size!=sizeof *marker||marker->version!=1||marker->role!=role||
       marker->image!=image||marker->api!=api||!marker->mod)return NULL;
    return marker;
}
