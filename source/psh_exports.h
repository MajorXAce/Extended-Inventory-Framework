/* The seam between the candidate unit (which owns the pair state) and the
 * resident host unit (which owns the game branches and the SDK hook). */
#ifndef PSH_EXPORTS_H
#define PSH_EXPORTS_H
#include <stdint.h>
#include <windows.h>
#include "extra_removal_application.h"
typedef void (*PshFunnel)(uint32_t,uint32_t,uint32_t);
extern volatile LONG psh_live;           /* set only after every site and both existing boundaries are present */
extern uintptr_t psh_start_return,psh_flag_original,psh_funnel_original;
void psh_tick5(uint32_t owner,uint32_t requested,uint32_t publish,uintptr_t caller,PshFunnel original);
void psh_final(uint32_t owner,uint32_t requested,uint32_t publish);
void psh_admit(const void* q,uint32_t mask);
int psh_application(void* manager,uintptr_t opaque,uint32_t owner,uint32_t selector,uintptr_t caller,
                    EraReleaseFn release,void* volatile* original_slot);
#endif
