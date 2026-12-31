/* EIF-SAMPLES-RAGDOLL-079: the one window, separate from the provider so an offline test can run it over the game's own bytes.
 *
 * The held-throwable update restarts "ready to throw" after an interruption for slot 4 (grenade) and slot 5 (stratagem ball)
 * only. At A98142 it asks "slot 4?" and leaves otherwise. The window is replaced by a CALL to srg_restart_bridge
 * (samples_restart.asm), which adds one more yes: the Samples slot with its container really in hand. The game's own
 * A97720 has already decided that a restart is allowed, and the game's own A98230 does the restart.
 *
 * A CALL, not a jump, so that Windows unwinds through our frame into the game's function with the game's own records
 * (that function has an exception handler, which a copied record could not carry). The bridge picks where to continue by
 * changing its return address; that needs hardware shadow stacks to be off, so the installer asks first. */
#ifndef EIF_SAMPLES_RESTART_SITE_H
#define EIF_SAMPLES_RESTART_SITE_H
#include "fixed_jmp_install.h"

enum {SRG_SITE=0xA98142,SRG_LEAVE=0xA980D3,SRG_READY=0xA981A3};
extern void srg_restart_bridge(void);
uintptr_t srg_leave_at,srg_ready_at; /* read by the bridge; set before the window is written */
static Fji srg_fji;

static const unsigned char srg_site[6]={0x41,0x83,0xfd,0x04,0x75,0x8b}; /* cmp r13d,4 / jne A980D3 */
static const unsigned char srg_before[57]={0x49,0x8b,0xce,0xe8,0x0f,0xf6,0xff,0xff,0x84,0xc0,0x74,0xbe,0x47,0x8b,0xac,0x3c,0xd4,0xdc,0x53,0x00,0x41,0x83,0xfd,0x05,0x75,0x1f,0x49,0x8d,0x8f,0x80,0xe1,0x53,0x00,0x49,0x03,0xcc,0xe8,0x4e,0x66,0xff,0xff,0x84,0xc0,0x75,0x9d,0x43,0x39,0x9c,0x3c,0x94,0xe1,0x53,0x00,0x74,0x93,0xeb,0x06};
static const unsigned char srg_grenade[16]={0x4c,0x8b,0x15,0xe9,0xe5,0x88,0x02,0x3b,0xfd,0x74,0x4a,0x45,0x8b,0x42,0x30,0x8b};
static const unsigned char srg_ready[31]={0x8b,0x1d,0xa9,0xba,0x9e,0x02,0x3b,0x1d,0xb3,0xba,0x9e,0x02,0x0f,0x84,0x24,0xff,0xff,0xff,0x49,0x8b,0xce,0xe8,0x79,0x00,0x00,0x00,0xe9,0x17,0xff,0xff,0xff};
static const unsigned char srg_leave[21]={0x4c,0x8b,0xac,0x24,0xb8,0x00,0x00,0x00,0x48,0x8b,0x4c,0x24,0x58,0x48,0x33,0xcc,0xe8,0x88,0x06,0x5f,0x01};

/* User-mode shadow stacks (policy 15, bit 0) would fault on the changed return address. An older Windows has no such
 * policy and answers with a failure, which means they are off. */
static int srg_shadow_stacks_on(void)
{
    DWORD policy=0;
    return GetProcessMitigationPolicy(GetCurrentProcess(),(PROCESS_MITIGATION_POLICY)15,&policy,sizeof policy)&&(policy&1u);
}
static unsigned srg_site_install(uintptr_t game,size_t size,FjiAlloc alloc)
{
    static const FjiSite site={SRG_SITE,sizeof srg_site,srg_site,(void*)srg_restart_bridge,0xe8};
    static const FjiPin context[]={{0xA98109,sizeof srg_before,srg_before,0},{0xA98148,sizeof srg_grenade,srg_grenade,0},
        {0xA9819D,sizeof srg_ready,srg_ready,0},{0xA980D3,sizeof srg_leave,srg_leave,0}};
    static FjiPlan plan;
    if(!game||size<SRG_READY+32||srg_shadow_stacks_on())return FJI_REFUSED;
    srg_leave_at=game+SRG_LEAVE;srg_ready_at=game+SRG_READY;
    plan=(FjiPlan){&site,1,context,(unsigned)(sizeof context/sizeof context[0]),NULL};
    return fji_install(&srg_fji,game,size,&plan,alloc);
}
#endif
