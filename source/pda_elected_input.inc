/* Called at the elected boot-static entry, after the existing collector has
 * verified the requester image, successful init and declaration origin. */
#ifdef EIF_COMBINED_PDA_RUNTIME_MODE
int pda_accept_combined_startup_mode(uint32_t mode, UssReadFixedPdaMode requester);
#else
int pda_accept_combined_startup_mode(uint32_t mode);
#endif

static int pda_bind_elected_boot(const EifBootBinding* binding,
    const UssInitOrigin* local, const UssInitOrigin* requester, const UssDeclaration* snapshot)
{
    if(!uss_origin_equal(&binding->owner,local)||!requester->image||
       requester->api!=local->api||!uss_origin_equal(requester,&snapshot->origin)||
       snapshot->size!=sizeof *snapshot||snapshot->version!=USS_DECLARATION_VERSION||
       memcmp(snapshot->mod_id,USS_COMBINED_ID,sizeof snapshot->mod_id))
        return 0;
    FARPROC read=GetProcAddress(requester->image,USS_FIXED_PDA_EXPORT);
    if(!in_image(requester->image,read))return 0;
    uint32_t mode=UINT32_MAX;
    int accepted=0;
    __try {
        accepted=((UssReadFixedPdaMode)(void*)read)(requester,&mode);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    if(accepted!=1||mode!=USS_FIXED_PDA_WHEN_OCCUPIED)return 0;
#ifdef EIF_COMBINED_PDA_RUNTIME_MODE
    return pda_accept_combined_startup_mode(mode,(UssReadFixedPdaMode)(void*)read);
#else
    return pda_accept_combined_startup_mode(mode);
#endif
}
