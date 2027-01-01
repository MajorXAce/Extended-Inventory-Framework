/* Part of eif.h: finds the running copy of EIF. You do not need to edit or include this file yourself. */
#pragma once
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include "public-query.h"

/* The consumer uses SDK 20 fields and needs the loader's advertised table to include them. */
#define EIF_MINIMUM_SDK_VERSION 20u
#define EIF_HF_API_HAS(api, member) \
    ((api)->size >= offsetof(HfApi, member) + sizeof((api)->member))

static EifQueryFn eif_official_query(const HfApi* api, HfMod* client)
{
    static const char* const ids[] = {
        "majorxace.extended-inventory-framework", "majorxace.utility-support-slot"
    };
    static const wchar_t* const leaves[] = {L"eif-standalone.dll", L"utility_belt.dll"};
    HfModInfo admitted[2] = {0};
    unsigned seen[2] = {0};
    if (!api || api->version < EIF_MINIMUM_SDK_VERSION || !client ||
        !EIF_HF_API_HAS(api, mods) || !api->mods ||
        !EIF_HF_API_HAS(api, load_phase) || !api->load_phase ||
        api->load_phase(client) != HF_LOAD_BOOT)
        return NULL;

    for (uint32_t index = 0;; ++index) {
        HfModInfo row = {.size = sizeof row};
        if (!api->mods(client, index, &row)) break;
        for (unsigned role = 0; role < 2; ++role) {
            if (strcmp(row.id, ids[role])) continue;
            if (seen[role]++) return NULL;
            if (row.loaded && row.kind == HF_MOD_CODE) admitted[role] = row;
        }
    }

    const unsigned role = admitted[0].loaded ? 0 : 1;
    wchar_t folder[MAX_PATH], path[MAX_PATH];
    HMODULE image = NULL, origin = NULL;
    if (!admitted[role].loaded || !admitted[role].folder ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, admitted[role].folder, -1, folder, MAX_PATH) ||
        wcslen(folder) < 3 || folder[1] != L':' || folder[2] != L'\\' ||
        swprintf_s(path, MAX_PATH, L"%ls\\%ls", folder, leaves[role]) <= 0 ||
        !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, path, &image))
        return NULL;

    const FARPROC query = GetProcAddress(image, EIF_QUERY_EXPORT);
    if (!query || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)(const void*)query, &origin) || origin != image)
        return NULL;
    return (EifQueryFn)(void*)query;
}
