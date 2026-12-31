/* The registration-ready window is distinct from the SDK's boot load phase. */
#include "public-query.h"

#define EIF_BOOT_IS_OPEN "eif_private_boot_v1_is_open"

int split_provider_v1_is_open(const HfApi*, HfMod*);

HF_MOD_EXPORT int eif_private_boot_v1_is_open(const HfApi* api, HfMod* mod)
{
    return self.origin.mod == mod && complete_marker(self.origin.image, ROLE, api) &&
        split_provider_v1_is_open(api, mod);
}

HF_MOD_EXPORT int eif_query_v1(const HfApi* api, HfMod* caller,
                               const EifQueryV1* request, EifBindingV1* output)
{
    if (!api || !caller || !request || request->size < sizeof *request ||
        request->interface_id != EIF_CARRIED_SLOTS_INTERFACE || request->major != 1 ||
        !output || output->size < sizeof *output || !api->load_phase ||
        api->load_phase(caller) != HF_LOAD_BOOT ||
        !complete_marker(self.origin.image, ROLE, api))
        return 0;

    EifBootBinding binding = {0};
    if (!eif_private_boot_v1_resolve(api, caller, &binding)) return 0;
    HMODULE image = binding.owner.image;
    FARPROC is_open = GetProcAddress(image, EIF_BOOT_IS_OPEN);
    if (!in_image(image, is_open) ||
        !in_image(image, (FARPROC)binding.register_slots) ||
        !in_image(image, (FARPROC)binding.draw) ||
        !((EifBootOpen)(void*)is_open)(api, binding.owner.mod))
        return 0;

    output->register_slots = binding.register_slots;
    output->draw = binding.draw;
    return 1;
}
