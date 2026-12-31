#ifndef EIF_REMOVAL_HOST_H
#define EIF_REMOVAL_HOST_H
#include "hellforge_mod.h"
enum {EIF_REMOVAL_DORMANT=0,EIF_REMOVAL_REFUSED=1,EIF_REMOVAL_UNRESOLVED=2};
int eif_removal_init(const HfApi*,HfMod*);
int eif_removal_loaded(HfEvent,uintptr_t,size_t);
void eif_removal_owner_tick(unsigned mission);
unsigned eif_removal_startup_detail(void);   /* 170: bounded startup attribution word, see removal_host.c */
struct ErnRuntime;
enum {EIF_RETURN_UNBOUND=0,EIF_RETURN_RETURNED,EIF_RETURN_INSIDE,EIF_RETURN_UNCERTAIN};
unsigned eif_removal_return_match(const struct ErnRuntime* expected,const HfApi* expected_api,HfMod* expected_mod,uintptr_t expected_game,size_t expected_size);
unsigned eif_removal_return_state(const struct ErnRuntime* expected,const HfApi* expected_api,HfMod* expected_mod,uintptr_t expected_game,size_t expected_size);
#endif
