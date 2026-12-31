#ifndef RADIAL_COMPLETION_COMPONENT_H
#define RADIAL_COMPLETION_COMPONENT_H
#include "radial_lifecycle_core.h"
#include "hellforge_mod.h"
typedef void (*RlcOriginal)(void);
extern RlcOriginal rlc_originals[4];
extern uint64_t rlc_mask;
/* Caller/module/thread/tick metadata is an existing host service, not a new
 * scheduler or identity authority. Fixture mapping is explicitly authored. */
typedef int (*RlcMetadata)(void*,unsigned,unsigned,uintptr_t,RloFrame*);
typedef struct RlcHost {void* user;RlcMetadata metadata;RloServices fields;} RlcHost;
typedef struct RlcDiagnostics {LONG callbacks,unresolved,faults,metadata_calls;uint64_t last_token;} RlcDiagnostics;
enum {RLC_DISABLED=0,RLC_BAD_INIT=-1,RLC_HELD_NATIVE=-2,RLC_NOT_DRAINED=-3};
int radial_lifecycle_component_init(const HfApi*,HfMod*);
int radial_lifecycle_component_enable(const RloBinding*);
void radial_lifecycle_component_disable(void);
int radial_lifecycle_component_is_enabled(void);
const char* radial_lifecycle_component_name(void);
int radial_lifecycle_component_copy_capture(void*,size_t,size_t*,unsigned*,unsigned*);
void radial_lifecycle_component_tick(uint64_t,uint64_t,uint64_t);
void radial_lifecycle_component_diagnostics(RlcDiagnostics*);
#ifdef RLC_OWNED_FIXTURE
/* Not present in the production component. No fake flag can enable native SDK. */
int radial_lifecycle_fixture_bind(const RlcHost*,const RloBinding*);
const RloCore* radial_lifecycle_fixture_core(void);
void radial_lifecycle_fixture_fault(unsigned);
void radial_lifecycle_fixture_writer(int);
#endif
#endif
