#ifndef EIF_LINKED_MOTION_PRIVATE_H
#define EIF_LINKED_MOTION_PRIVATE_H
#include <stdint.h>

typedef void (*EifMotionRetire)(uintptr_t manager, uint32_t actor, uint8_t publish);
int eif_linked_motion_start(const HfApi* api,HfMod* mod);
int eif_linked_motion_ready(void);
int eif_linked_motion_entities_seen(void);
int eif_linked_motion_exact_hold(uint32_t actor,uint32_t item);
void eif_linked_motion_retire(EifMotionRetire original,uintptr_t manager,uint32_t actor,uint32_t item);
#endif
