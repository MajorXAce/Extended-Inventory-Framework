#include "hellforge_mod.h"
#include "removal_host.h"
#ifdef EIF_DEV_DIAGNOSTICS
#include "composition_init.h"
#endif
int eif_framework_init(const HfApi*,HfMod*);
#ifdef EIF_SAMPLES_CONFIRMED_THROW
void eif_hip_throw_loaded(HfMod*,HfEvent,void*);
#endif
#ifdef EIF_SAMPLES_FILL_OBSERVE
void eif_fill_observer_init(const HfApi*,HfMod*);
#endif
#ifdef EIF_DEV_DIAGNOSTICS
int eif_drop_capture_init(const HfApi*,HfMod*);
#endif
#ifdef EIF_PROVISIONAL_ELECTED_ENTRY
int eif_a2_elected_init(const HfApi* api,HfMod* mod)
#else
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod)
#endif
{
#ifdef EIF_DEV_DIAGNOSTICS
 int capture_result,result;
 if(eif_removal_init(api,mod))return 1;
 result=eif_composition_start(api,mod,eif_framework_init,eif_drop_capture_init,&capture_result);
 if(!result&&api&&api->log)api->log(mod,capture_result?"EIF COMPOSITION gameplay_initialized capture_refused; resident callbacks retained":"EIF COMPOSITION gameplay_initialized capture_initialized; capture may be disabled or waiting");
 return result;
#else
#ifdef EIF_DEV_REMOVAL_DORMANT
 /* The removal host keeps the SDK table from this call. Without it every later
  * startup step refuses (R716 ship preflight: status=1 detail=0). */
 if(eif_removal_init(api,mod))return 1;
#endif
#if defined(EIF_SAMPLES_FILL_OBSERVE) || defined(EIF_SAMPLES_CONFIRMED_THROW)
 int result=eif_framework_init(api,mod);
#ifdef EIF_SAMPLES_FILL_OBSERVE
 if(!result)eif_fill_observer_init(api,mod);
#endif
#ifdef EIF_SAMPLES_CONFIRMED_THROW
 if(!result&&api->on(mod,HF_EVENT_GAME_LOADED,eif_hip_throw_loaded,NULL))
    api->log(mod,"TMP-HIP-THROW callback-refused");
#endif
 return result;
#else
 return eif_framework_init(api,mod);
#endif
#endif
}
