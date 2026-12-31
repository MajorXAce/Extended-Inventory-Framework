/* EIF-SAMPLES-RAGDOLL-079: after a ragdoll the held sample container is made ready to throw again, under the grenade's
 * rule. The container stays equipped. Window and bridge: samples_restart_site.h. Built with EIF_SAMPLES_RAGDOLL_RESTART. */
#ifndef EIF_SAMPLES_RESTART_INC
#define EIF_SAMPLES_RESTART_INC
#include "samples_restart_site.h"

static void srg_sample(uint64_t* s0,uint64_t* s1); /* after input_press_log.inc: its last sample, or zeros */

static struct {
    unsigned installed,pending,restarts,declined,faults,decline_logged;
    uint32_t slot,item;uint64_t s0,s1,at;
} srg;

/* Called by the bridge on the game's update thread for any current slot except 4 and 5, so the first test must be cheap:
 * most calls are for a weapon. 0 = leave, as the game would. */
uint32_t srg_item(uint32_t slot,uint32_t character)
{
    uint32_t item=0;
    __try{
        const EifTmpAdapter* a=pair_tmp_adapter;
        const InventoryMembershipRegistry* registry;
        if(!a||!a->cfg.valid||slot!=a->cfg.sample_selector||cand.stopped)return 0;
        registry=cand_registry();
        if(!registry||(uint32_t)registry->owner.binding.owner!=character)return 0; /* this PC's own character only */
        item=pair_tmp_held_member(slot,(uintptr_t)registry->owner.binding.row);
        if(!item){++srg.declined;return 0;}
        /* One line per restart. The game leaves "ready" on afterwards, so this is not reached again until the next
         * interruption; the time test covers a game check after this one that rejects the item. */
        if(item!=srg.item||GetTickCount64()-srg.at>1000u){
            srg.slot=slot;srg.item=item;srg.at=GetTickCount64();++srg.restarts;srg.pending=1;
            srg_sample(&srg.s0,&srg.s1);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){item=0;++srg.faults;}
    return item;
}
/* Owner tick, after the press log has sampled this frame: the state words before and after. */
static void srg_report(void)
{
    uint64_t s0=0,s1=0;
    if(srg.pending){
        srg.pending=0;srg_sample(&s0,&s1);
        cand_log("SAMPLES-RESTART slot=%u item=%u before s0=%016llx s1=%016llx after s0=%016llx s1=%016llx",srg.slot,srg.item,
                 (unsigned long long)srg.s0,(unsigned long long)srg.s1,(unsigned long long)s0,(unsigned long long)s1);
    }
    if(!srg.decline_logged&&(srg.declined||srg.faults)){
        srg.decline_logged=1;
        cand_log("SAMPLES-RESTART declined=%u faults=%u (the container was the current slot but not confirmed in hand)",
                 srg.declined,srg.faults);
    }
}
static void srg_install(uintptr_t game,size_t size)
{
    const unsigned status=srg_site_install(game,size,gp_alloc_near);
    srg.installed=status==FJI_APPLIED;
    cand_log("SAMPLES-RESTART install status=%u why=%u written=%u",status,srg_fji.why,srg_fji.written);
}
#endif
