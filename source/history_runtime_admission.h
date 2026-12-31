/* Install-to-owner lifecycle bridge. Platform supplies fresh module/owner capture.
 * No activation API; no per-HUD graph traversal. Guard is terminal and any-thread. */
#ifndef EIF_HISTORY_RUNTIME_ADMISSION_H
#define EIF_HISTORY_RUNTIME_ADMISSION_H
#include "history_install_readiness.h"
#include "history_publication.h"
typedef struct HistoryRuntimeAdmission {
 uintptr_t game;size_t size;unsigned sealed,bound,thread;uint32_t owner;uint64_t session,incarnation;
 const InventoryMembershipRegistry* registry;HistoryPublication* publication;
 _Atomic unsigned ready,blocked,owner_unavailable;
} HistoryRuntimeAdmission;
static int hra_seal(HistoryRuntimeAdmission* a,HistoryGameProvider* writer,PresentationStartupBinding* hud,int(*hud_dormant)(void*),void* user)
{
 if(!a||a->sealed||a->bound||!hir_dormant_ready(writer,hud,hud_dormant,user))return 0;
 a->game=writer->reader.game;a->size=writer->reader.size;a->sealed=1;
 atomic_init(&a->ready,0);atomic_init(&a->blocked,0);atomic_init(&a->owner_unavailable,0);return 1;
}
/* Bind before exposing this object to callbacks; storage lives with its module. */
static int hra_bind_lifetime(HistoryRuntimeAdmission* a,const InventoryMembershipRegistry* registry,HistoryPublication* publication,int successor)
{
 if(!a||!a->sealed||a->bound!=(unsigned)successor||atomic_load(&a->blocked)||!registry||!publication||registry->retired||registry->thread!=GetCurrentThreadId()||!registry->session||!registry->incarnation||!registry->owner.instance.entity||registry->owner.instance.entity!=registry->owner.binding.owner||registry->owner.instance.session!=registry->session||!registry->owner.binding.manager||!registry->owner.binding.row||
 publication->thread!=registry->thread||publication->owner!=registry->owner.instance.entity||publication->session!=registry->session||atomic_load(&publication->poisoned))return 0;
 if(successor&&(!atomic_load(&a->owner_unavailable)||atomic_load(&a->ready)||
    (a->registry&&(a->registry==registry||!a->registry->retired||a->registry->incarnation!=a->incarnation))||
#ifndef EIF_SPLIT_RESIDENT_OWNER
    !a->registry||
#endif
    registry->session!=a->session||registry->incarnation<=a->incarnation||publication!=a->publication))return 0;
 a->thread=registry->thread;a->owner=registry->owner.instance.entity;a->session=registry->session;a->incarnation=registry->incarnation;a->registry=registry;a->publication=publication;a->bound=1;return 1;
}
static int hra_bind(HistoryRuntimeAdmission* a,const InventoryMembershipRegistry* registry,HistoryPublication* publication)
{return hra_bind_lifetime(a,registry,publication,0);}
static int hra_temporarily_unavailable(void* user)
{
 const HistoryRuntimeAdmission* a=user;
 return a&&atomic_load(&a->owner_unavailable)&&!atomic_load(&a->blocked)&&
    a->bound&&a->publication&&!atomic_load(&a->publication->poisoned);
}
static void hra_pause_owner(HistoryRuntimeAdmission* a)
{
 atomic_store(&a->owner_unavailable,1);
 atomic_store(&a->ready,0);
}
/* Invalidate BEFORE changing owner/session/registry/module lifetimes. No rearm. */
static void hra_guard(HistoryRuntimeAdmission* a)
{
 if(!a||!a->sealed)return;
 atomic_store(&a->blocked,1);atomic_store(&a->ready,0);
 if(a->bound)ihp_poison(a->publication);
}
static int hra_refresh(HistoryRuntimeAdmission* a,uintptr_t game,size_t size,uint64_t epoch,const ExtraSlotEvidence* current)
{
 if(!a||!a->sealed||!a->bound||GetCurrentThreadId()!=a->thread||hra_temporarily_unavailable(a))return 0;
 atomic_store(&a->ready,0);
 if(atomic_load(&a->blocked)||game!=a->game||size!=a->size||epoch!=a->session||!current||!a->registry||a->registry->retired||a->registry->thread!=a->thread||a->registry->session!=a->session||a->registry->incarnation!=a->incarnation||
 !imr_same_owner(a->registry,current)||atomic_load(&a->publication->poisoned)){hra_guard(a);return 0;}
 atomic_store(&a->ready,1);return 1;
}
/* Owner request callback: cheap cached admission plus same-thread registry state.
 * Member capture still validates each actual remembered identity separately. */
static int hra_owner_ready(void* user)
{
 HistoryRuntimeAdmission* a=user;
 if(!a||!a->sealed||!a->bound||GetCurrentThreadId()!=a->thread||!atomic_load(&a->ready)||atomic_load(&a->blocked)||atomic_load(&a->owner_unavailable))return 0;
 if(a->registry->retired||a->registry->session!=a->session||a->registry->incarnation!=a->incarnation||atomic_load(&a->publication->poisoned)){hra_guard(a);return 0;}
 return 1;
}
#endif
