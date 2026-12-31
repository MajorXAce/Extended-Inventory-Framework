#ifndef EIF_LINKED_ITEM084_H
#define EIF_LINKED_ITEM084_H
#include <string.h>

/* Item 084 gives Samples its own Equipment record. The model record alone
 * cannot show whether its Entities Ready update actually applied. */
static int eif_linked_item084_ready(const HfApi* api,HfMod* mod,uint64_t resource)
{
    typedef void* (*EquipmentRecord)(uint64_t resource);
    typedef struct {uint32_t node;float rotation[3],position[3];} Wield;
    static const uint64_t smoke=UINT64_C(0x5DE8FD02A05B4B0A);
    static const Wield stock={0x4fdd3337u,{0,0,0},{0,0,0}};
    static const Wield adjusted={0x4fdd3337u,{0,0,45},{0,-0.03f,0.10f}};
    Wield current, reference;
    if (!api->function || !api->read || resource!=UINT64_C(0xC142182EEBA6FC08))
        return 0;
    EquipmentRecord record=(EquipmentRecord)api->function(mod,"EquipmentTypeRecord");
    if (!record) return 0;
    uintptr_t item=(uintptr_t)record(resource), original=(uintptr_t)record(smoke);
    if (!item || !original || (item>original?item-original:original-item)<232u)
        return 0;
    return !api->read(item,&current,sizeof current) &&
        !api->read(original,&reference,sizeof reference) &&
        !memcmp(&current,&adjusted,sizeof current) && !memcmp(&reference,&stock,sizeof reference);
}
#endif
