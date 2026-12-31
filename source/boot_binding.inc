/* The private rendezvous freezes the existing rank decision before the
 * earliest participant returns. Only the winner may open its real V1 table. */
typedef int (*EifBootOpen)(const HfApi*,HfMod*);
int split_provider_v1_open(const HfApi*,HfMod*);
#define EIF_BOOT_OPEN "eif_private_boot_v1_open"

static struct {
    unsigned decided;
    EifBootBinding binding;
} election;

HF_MOD_EXPORT int eif_private_boot_v1_open(const HfApi* api,HfMod* mod)
{
    if(!self.willing || self.origin.api!=api || self.origin.mod!=mod)return 0;
    if(!split_provider_v1_open(api,mod))return 0;
    api->log(mod,"BOOT open");
    return 1;
}

HF_MOD_EXPORT int eif_private_boot_v1_resolve(const HfApi* api,HfMod* caller,EifBootBinding* output)
{
    if(!output || !caller || self.origin.api!=api)return 0;
    if(!election.decided){
        Candidate candidates[2]={0};
        UssDeclaration copied={0};
        if(!collect(caller,api,candidates,&copied) ||
           !uss_origin_equal(&candidates[ROLE].origin,&self.origin) ||
           (ROLE==1 && candidates[0].origin.mod))
            return 0;
        if(!mapped_ranges(api))return 0;
        const Candidate* winner=&candidates[0];
        if(candidates[1].willing && (!winner->willing || candidates[1].version>winner->version))
            winner=&candidates[1];
        election.decided=1;
        api->log(caller,"BOOT decision");
        if(winner->willing){
            HMODULE image=winner->origin.image;
            FARPROC open=GetProcAddress(image,EIF_BOOT_OPEN);
            FARPROC register_slots=GetProcAddress(image,EIF_REGISTER_EXPORT);
            FARPROC draw=GetProcAddress(image,EIF_DRAW_EXPORT);
            if(in_image(image,open) && in_image(image,register_slots) && in_image(image,draw) &&
               ((EifBootOpen)(void*)open)(api,winner->origin.mod))
                election.binding=(EifBootBinding){winner->origin,(EifRegisterFn)(void*)register_slots,(EifDrawFn)(void*)draw};
        }
    }
    if(!election.binding.owner.mod)return 0;
    *output=election.binding;
    return 1;
}
