/* Include only in the EIF provider. Mods hand their slots over through eif_register_v1 (eif.h) in any order; no mod is
 * read by name or file here. The table is locked until it closes and never changes afterwards. */
#define EIF_PROVIDER_BUILD
#include "eif.h"
#include "slot_table.h"
#include "split_contract_v1.h"

static EstTable eif_slots;
static SRWLOCK eif_slots_lock=SRWLOCK_INIT;
static const HfApi* eif_slots_api;
static HfMod* eif_slots_mod;

#if defined(EIF_EQUIPMENT_WHEEL) && defined(EIF_UTILITY_WHEEL_TEST_TEMPORARY)
#include "temporary_equip.h"
#ifndef EIF_TEST_TEMP_RESOURCE
#define EIF_TEST_TEMP_RESOURCE 0u
#endif
#ifndef EIF_TEST_TEMP_REGISTRATION
#define EIF_TEST_TEMP_REGISTRATION 1u
#endif

static EifEquipEntry eif_samples_entry;
static volatile LONG eif_samples_published;

/* Called under the slot lock, once, after numbering the boot registrations. */
static void eif_publish_samples_entry(void)
{
    if (!eif_slots.closed || !eif_slots.carried || !EIF_TEST_TEMP_RESOURCE ||
        !EIF_TEST_TEMP_REGISTRATION || InterlockedCompareExchange(&eif_samples_published,0,0))
        return;
    for (uint32_t i=0; i<eif_slots.count; ++i) {
        const EstSlot* slot=&eif_slots.slots[i];
        if (slot->carried || strcmp(slot->mod_id,EIF_SPLIT_PROVIDER_ID) || strcmp(slot->name,"samples"))
            continue;
        eif_samples_entry=(EifEquipEntry){slot->number,EIF_TEST_TEMP_RESOURCE,
                                          EIF_TEST_TEMP_REGISTRATION,EIF_CREATE_ON_EQUIP};
        InterlockedExchange(&eif_samples_published,1);
        return;
    }
}

static const EifEquipEntry* eif_closed_samples_entry(void)
{
    if (!InterlockedCompareExchange(&eif_samples_published,0,0) ||
        eif_samples_entry.kind!=EIF_CREATE_ON_EQUIP ||
        eif_samples_entry.selector<EIF_FIRST_EXTRA_SELECTOR ||
        eif_samples_entry.selector>EIF_LAST_EXTRA_SELECTOR ||
        !eif_samples_entry.resource || !eif_samples_entry.registration)
        return NULL;
    return &eif_samples_entry;
}
#endif

static inline int split_provider_boot(const HfApi* api,HfMod* mod)
{
    if(!api||!mod||api->size<offsetof(HfApi,load_phase)+sizeof api->load_phase||
       !api->load_phase||api->load_phase(mod)!=HF_LOAD_BOOT||!api->mod_id||!api->log||
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
       (strcmp(api->mod_id(mod),"majorxace.extended-inventory-framework") &&
        strcmp(api->mod_id(mod),"majorxace.utility-support-slot")))return 0;
#else
       strcmp(api->mod_id(mod),EIF_SPLIT_PROVIDER_ID))return 0;
#endif
    eif_slots_api=api;eif_slots_mod=mod;
    return 1;
}

__declspec(dllexport) EifSlotResult eif_register_v1(EifRegistration* request)
{
    if(!request||request->size<sizeof *request)return EIF_SLOT_REFUSED;
    if(!eif_slots_api){
        (void)strcpy_s(request->reason,sizeof request->reason,"EIF did not start; see its log");
        return EIF_SLOT_REFUSED;
    }
    request->reason[0]=0;
    AcquireSRWLockExclusive(&eif_slots_lock);
    const int added=est_register(&eif_slots,request,request->reason,sizeof request->reason);
    ReleaseSRWLockExclusive(&eif_slots_lock);
    if(added)eif_slots_api->log(eif_slots_mod,"SLOTS accepted mod=%s slots=%u",request->mod_id,request->count);
    else eif_slots_api->log(eif_slots_mod,"SLOTS refused %s",request->reason);
    return added?EIF_SLOT_OK:EIF_SLOT_REFUSED;
}

#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
#include "combined_registration.h"
#define EIF_UTILITY_LOOKUP_ID USS_COMBINED_ID
static EifCombinedRegistration eif_utility_registration;
#ifdef EIF_LINKED_MOTION_007
static int eif_utility_has_samples(void)
{
    UssCollection collected={0};
    return eif_utility_registration.committed &&
        uss_collect_declaration(&collected,&eif_utility_registration.declaration.origin,
                                &eif_utility_registration.declaration) &&
        uss_has_samples_declaration(&collected);
}
#endif

int split_provider_v1_open(const HfApi* api,HfMod* mod)
{
    AcquireSRWLockExclusive(&eif_slots_lock);
    int ok = !eif_slots.closed && !eif_slots_api && split_provider_boot(api, mod);
    ReleaseSRWLockExclusive(&eif_slots_lock);
    return ok;
}

int split_provider_v1_is_open(const HfApi* api, HfMod* mod)
{
    AcquireSRWLockShared(&eif_slots_lock);
    const int open = eif_slots_api == api && eif_slots_mod == mod && !eif_slots.closed;
    ReleaseSRWLockShared(&eif_slots_lock);
    return open;
}

int eif_a2_commit_utility_rows(const UssInitOrigin* owner,const UssDeclaration* snapshot)
{
    AcquireSRWLockExclusive(&eif_slots_lock);
    int ok = eif_slots_mod == owner->mod && eif_slots_api == owner->api &&
        eif_combined_commit(&eif_slots,&eif_utility_registration,owner,snapshot);
    ReleaseSRWLockExclusive(&eif_slots_lock);
    if(ok)owner->api->log(owner->mod,"EIF combined carried declaration committed");
    return ok;
}
#else
#define EIF_UTILITY_LOOKUP_ID EIF_SPLIT_USS_ID
#endif
