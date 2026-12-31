#include "provisional_profile.h"
#include <objbase.h>
#if EIF_PROVISIONAL_BUNDLE
#define ROLE 1
#define hellforge_mod_init declaration_init
#include "../requester/combined/combined_init.c"
#undef hellforge_mod_init
#else
#define ROLE 0
#endif
#include "provisional_marker.h"
HF_MOD_EXPORT BootMarker eif_private_boot_init_v1={sizeof(BootMarker),1,ROLE,0,NULL,NULL,NULL};
static Candidate self;
static int entered;
static const char anchor = 0;
int eif_a2_elected_init(const HfApi*,HfMod*);
unsigned eif_a2_entry_supported(const HfApi*);
int eif_a2_commit_utility_rows(const UssInitOrigin*, const UssDeclaration*);
static int match_mapped_file(HMODULE image, const wchar_t* expected)
{
    wchar_t mapped[MAX_PATH];
    DWORD length = GetModuleFileNameW(image, mapped, MAX_PATH);
    if (!length || length >= MAX_PATH || _wcsicmp(expected, mapped))
        return 0;

    /* The suite verifies frozen whole-DLL hashes before loading. Check mapped
     * headers and executable bytes against that same file before exports. */
    HANDLE file = CreateFileW(expected, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    HANDLE section = CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL);
    const unsigned char* raw = section ? MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0) : NULL;
    DWORD bytes = GetFileSize(file, NULL);
    int match = 0;
    if (raw && bytes >= sizeof(IMAGE_DOS_HEADER)) {
        const IMAGE_DOS_HEADER* dos = (const void*)raw;
        if (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew >= 0 &&
            (size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS64) <= bytes) {
            const IMAGE_NT_HEADERS64* pe = (const void*)(raw + dos->e_lfanew);
            const IMAGE_SECTION_HEADER* rows = IMAGE_FIRST_SECTION(pe);
            size_t row_at = (const unsigned char*)rows - raw;
            DWORD head = pe->OptionalHeader.SizeOfHeaders;
            size_t base_at = (const unsigned char*)&pe->OptionalHeader.ImageBase - raw;
            size_t after_base = base_at + sizeof pe->OptionalHeader.ImageBase;
            const unsigned char* mapped_bytes = (const void*)image;
            uint64_t mapped_base = 0;
            memcpy(&mapped_base, mapped_bytes + base_at, sizeof mapped_base);
            if (pe->Signature == IMAGE_NT_SIGNATURE && head <= bytes && row_at <= head &&
                pe->FileHeader.NumberOfSections <= (head - row_at) / sizeof *rows &&
                after_base <= head &&
                (mapped_base == pe->OptionalHeader.ImageBase || mapped_base == (uintptr_t)image) &&
                !memcmp(raw, mapped_bytes, base_at) &&
                !memcmp(raw + after_base, mapped_bytes + after_base, head - after_base)) {
                match = 1;
                for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i) {
                    const IMAGE_SECTION_HEADER* row = &rows[i];
                    if (!(row->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
                    DWORD count = min(row->SizeOfRawData, row->Misc.VirtualSize);
                    if (row->PointerToRawData > bytes || count > bytes - row->PointerToRawData ||
                        row->VirtualAddress >= pe->OptionalHeader.SizeOfImage ||
                        count > pe->OptionalHeader.SizeOfImage - row->VirtualAddress ||
                        memcmp(raw + row->PointerToRawData,
                               (const unsigned char*)image + row->VirtualAddress, count))
                        match = 0;
                }
            }
        }
    }
    if (raw) UnmapViewOfFile(raw);
    if (section) CloseHandle(section);
    CloseHandle(file);
    return match;
}

HF_MOD_EXPORT int eif_private_candidate_v1(HMODULE image, const HfApi* api, Candidate* out)
{
    if (!out || !self.origin.mod || self.origin.image != image || self.origin.api != api)
        return 0;
    *out = self;
    return 1;
}

static int collect(HfMod* caller, const HfApi* api, Candidate candidates[2],
                   UssDeclaration* snapshot)
{
    HfModInfo loaded[2] = {0};
    unsigned seen[2] = {0};
    for (unsigned i = 0;; ++i) {
        HfModInfo row = {.size = sizeof row};
        if (!api->mods(caller, i, &row)) break;
        for (unsigned role = 0; role < 2; ++role) {
            if (strcmp(row.id, ids[role])) continue;
            if (seen[role]++) return 0;
            if (row.loaded && row.kind == HF_MOD_CODE) loaded[role] = row;
        }
    }
    for (unsigned role = 0; role < 2; ++role) {
        const HfModInfo* row = &loaded[role];
        if (!row->loaded) continue;
        wchar_t path[MAX_PATH];
        HMODULE image = NULL;
        if (!derive_path(row->folder, role, path) ||
            !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, path, &image) ||
            !match_mapped_file(image, path))
            return 0;
        const BootMarker* marker=complete_marker(image,role,api);
        if(!marker)return 0;
        FARPROC init = GetProcAddress(image, "hellforge_mod_init");
        FARPROC entry = GetProcAddress(image, ORIGIN_EXPORT);
        FARPROC origin = GetProcAddress(image, USS_DECLARATION_ORIGIN_EXPORT);
        FARPROC copy = GetProcAddress(image, USS_DECLARATION_COPY_EXPORT);
        if (!in_image(image, init) || !in_image(image, entry) ||
            (role == 1 && (!in_image(image, origin) || !in_image(image, copy))))
            return 0;

        Candidate* candidate = &candidates[role];
        if (!((ReadCandidate)(void*)entry)(image, api, candidate) ||
            candidate->role != role || candidate->origin.image != image ||
            candidate->origin.api != api || candidate->origin.mod != marker->mod)
            return 0;
        if (role == 1) {
            UssInitOrigin current = {0};
            UssCollection rows = {0};
            if (!((UssReadOrigin)(void*)origin)(image, api, &current) ||
                !uss_origin_equal(&candidate->origin, &current) ||
                !((UssCopyDeclaration)(void*)copy)(&current, sizeof *snapshot, snapshot) ||
                !uss_collect_declaration(&rows, &current, snapshot) ||
                !uss_has_samples_declaration(&rows) || snapshot->samples_ready)
                return 0;
        }
    }
    return 1;
}

#include "startup_module_ranges.inc"
static int mapped_ranges(const HfApi* api)
{
    size_t game_size=0,exe_size=0;
    uintptr_t game=api->module_base("game.dll",&game_size);
    uintptr_t exe=api->module_base("helldivers2.exe",&exe_size);
    return startup_module_ranges(game,game_size,exe,exe_size);
}

#include "boot_binding.h"
#include "boot_binding.inc"
#include "query-provider.inc"
#include "pda_fixed_request.h"
#include "pda_elected_input.inc"
static void on_game_loaded(HfMod* mod, HfEvent event, void* cookie)
{
    if (event != HF_EVENT_GAME_LOADED || cookie != &self || mod != self.origin.mod || entered++)
        return;
    const HfApi* api = self.origin.api;
    Candidate candidates[2] = {0};
    UssDeclaration snapshot = {0};
    EifBootBinding binding = {0};
    if (!collect(mod, api, candidates, &snapshot) ||
        !uss_origin_equal(&candidates[ROLE].origin, &self.origin) ||
        !eif_boot_rendezvous(api, mod, &binding) ||
        !uss_origin_equal(&binding.owner, &self.origin))
        return;
    if (snapshot.version && !eif_a2_commit_utility_rows(&self.origin, &snapshot)) {
        api->log(mod, "EIF combined declaration registration refused");
        return;
    }
    const int pda_bound = pda_bind_elected_boot(&binding, &self.origin, &candidates[1].origin, &snapshot);
    api->log(mod, "EIF fixed PDA startup input=%d", pda_bound);
    if (eif_a2_elected_init(api, mod))
        api->log(mod, "EIF elected A2 startup refused");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    HMODULE image = NULL;
    wchar_t path[MAX_PATH];
    if (!api || api->version != 20 || !mod || self.origin.mod ||
        !api->load_phase || !api->mod_id || !api->mod_folder || !api->on ||
        api->load_phase(mod) != HF_LOAD_BOOT || strcmp(api->mod_id(mod), ids[ROLE]) ||
        !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(const void*)&anchor, &image) ||
        !derive_path(api->mod_folder(mod), ROLE, path) || !match_mapped_file(image, path))
        return 1;

    UssInitOrigin origin = {.image=image, .mod=mod, .api=api};
#if EIF_PROVISIONAL_BUNDLE
    if (declaration_init(api, mod) || !uss_private_combined_origin_v1(image, api, &origin))
        return 1;
#else
    if (FAILED(CoCreateGuid(&origin.boot))) return 1;
#endif
#ifdef EIF_PROVISIONAL_DECLINE_CONTROL
    const unsigned willing = 0;
#else
    const unsigned willing = eif_a2_entry_supported(api);
#endif
    self = (Candidate){origin, ROLE, EIF_PROVISIONAL_VERSION, willing};
    BootMarker* boot = &eif_private_boot_init_v1;
    boot->api = api;
    boot->mod = mod;
    boot->image = image;
    if (api->on(mod, HF_EVENT_GAME_LOADED, on_game_loaded, &self))
        return 1;
    InterlockedExchange((volatile LONG*)&boot->complete, 1);
    return 0;
}
