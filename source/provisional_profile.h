#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
#include "declaration_private.h"

#define STANDALONE_ID "majorxace.extended-inventory-framework"
#define ORIGIN_EXPORT "eif_private_candidate_v1"

static const char* const ids[] = {STANDALONE_ID, USS_COMBINED_ID};
static const wchar_t* const dlls[] = {L"eif-standalone.dll", L"utility_belt.dll"};

typedef struct Candidate {
    UssInitOrigin origin;
    unsigned role, version, willing;
} Candidate;
typedef int (*ReadCandidate)(HMODULE, const HfApi*, Candidate*);

static int in_image(HMODULE image, FARPROC function)
{
    HMODULE owner = NULL;
    return function && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(const void*)function, &owner)
        && owner == image;
}

static int derive_path(const char* folder, unsigned role, wchar_t path[MAX_PATH])
{
    wchar_t wide[MAX_PATH];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, folder, -1, wide, MAX_PATH) ||
        wcslen(wide) < 3 || wide[1] != L':' || wide[2] != L'\\')
        return 0;
    return swprintf_s(path, MAX_PATH, L"%ls\\%ls", wide, dlls[role]) > 0;
}

