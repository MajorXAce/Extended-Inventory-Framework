/* Reusable history helper orchestration; explicit platform services only.
 * Not an installer. Services run on admitted owner thread and may raise; finally
 * poisons framework state after an owned failure. Native effects never roll back. */
#ifndef EIF_HISTORY_WRITER_HELPER_H
#define EIF_HISTORY_WRITER_HELPER_H
#include "history_request_lifetime.h"
#include "history_publication.h"
typedef struct HistoryWriterServices {
 void* user;int(*read_words)(void*,HistoryNativeWords*);
 int(*capture_member)(void*,uint32_t,InventorySlotHandle*,ExtraSlotEvidence*);
 int(*write_history)(void*,uint32_t,uint32_t);
 HistoryScalarRead read_scalars;uint64_t now_ms,max_age;
 unsigned extra_class,recent_permissions,weapon_permissions;
} HistoryWriterServices;
typedef struct HistoryWriterHelper {
 HistoryRequestLifetime* lifetime;InventoryHistory* memory;HistoryPublication* publication;
 const InventoryMembershipRegistry* registry;HistoryWriterServices services;
} HistoryWriterHelper;
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
extern volatile LONG lw_native_ready;
#endif
enum {HWH_FOREIGN=0,HWH_APPLIED=1,HWH_FAILED=2,HWH_REENTRY=3};
/* Only this entered write's readback may publish. A real nested original can
 * expire observation while the supplied reader runs: check both sides without
 * another target read or lending a parent identity to the child. */
static int hwh_scalars(void* user,uint32_t* recent,uint32_t* weapon)
{
 HistoryWriterHelper* h=user;HistoryRequestLifetime* l=h?h->lifetime:NULL;
 if(!l||!l->active||l->failed||!l->scope.open||!l->scope.busy||!h->services.read_scalars)return 0;
 if(!h->services.read_scalars(h->services.user,recent,weapon))return 0;
 return l->active&&!l->failed&&l->scope.open&&l->scope.busy;
}
static inline void hwh_fail(HistoryWriterHelper* h)
{ihp_poison(h->publication);(void)ih_retire(h->memory,GetCurrentThreadId());h->lifetime->failed=1;}
static int hwh_run(HistoryWriterHelper* h,uintptr_t record,uint32_t requested,uint32_t reset,unsigned kind,uintptr_t observed_return)
{
 HistoryRequestLifetime* l;HistoryCallbackIdentity actual;HistoryNativeWords at={0},expected,projected;
 InventoryHistory view={0};InventoryHistoryPlan plan={0};InventoryHistoryRef outgoing={0};InventorySlotHandle handle={0};
 ExtraSlotEvidence outgoing_evidence={0},recent={0},weapon={0};HistoryPrepared prepared={0};uint64_t token=0;
 unsigned admitted=0,complete=0,result=HWH_FAILED;
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
 const unsigned native=InterlockedCompareExchange(&lw_native_ready,0,0)!=0;
#endif
 if(!h||!h->lifetime||!h->memory||!h->publication||!h->registry)return HWH_FOREIGN;
 l=h->lifetime;
 if(GetCurrentThreadId()!=l->thread||record!=l->record||kind<1||kind>3||observed_return!=l->returns[kind-1])return HWH_FOREIGN;
 if(l->scope.busy)return HWH_REENTRY;
 /* Closed observation belongs to neither a child nor a resumed parent
  * helper. Check it BEFORE comparing the parent's requested/reset tuple. */
 if(!l->active||l->failed||!l->scope.open)return HWH_FOREIGN;
 actual=l->before.identity;
 if(requested!=actual.requested||(
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
    (!native||kind==1)&&
#endif
    reset!=1)){hwh_fail(h);return HWH_FAILED;}
 __try{
  if(!l->ready||!l->ready(l->user)||!ih_context(h->memory,l->thread,l->owner,l->session)||!h->services.read_words||!h->services.capture_member||!h->services.write_history||!h->services.read_scalars||!h->services.read_words(h->services.user,&at))__leave;
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
  if(native){
   expected=l->before.words;
   if(kind==1){
    if(expected.mode>=1&&expected.mode<=4&&expected.mode!=requested){
     expected.recent=expected.mode;if(expected.mode<=3)expected.weapon=expected.mode;
    }
    if(expected.mode>=IMR_FIRST_EXTRA_SELECTOR&&expected.mode!=requested&&
       at.recent==expected.mode&&at.weapon==expected.mode){
     expected.recent=expected.weapon=expected.mode;
     if(h->services.capture_member(h->services.user,expected.mode,&handle,&outgoing_evidence))
      (void)ih_extra_reference(h->memory,l->thread,h->registry,&handle,&outgoing_evidence,expected.mode,&outgoing);
    }
   }else{
    expected=l->native_main;
    if((kind==2&&(requested!=3||reset!=3))||
       (kind==3&&(requested!=4||reset!=expected.weapon||
        (reset!=3&&(reset<IMR_FIRST_EXTRA_SELECTOR||reset>EIF_LAST_EXTRA_SELECTOR)))))__leave;
    expected.mode=expected.weapon=1;
   }
   if(at.owner!=expected.owner||at.mode!=expected.mode||at.recent!=expected.recent||at.weapon!=expected.weapon||
      !ih_native_view(h->memory,l->thread,l->owner,l->session,at.recent,at.weapon,&plan.next))__leave;
   if(outgoing.extra)plan.next.recent=plan.next.weapon=outgoing;
  }else
#endif
  if(kind==1){
   expected=l->before.words;
   if(expected.mode>=1&&expected.mode<=4&&expected.mode!=requested){expected.recent=expected.mode;if(expected.mode<=3)expected.weapon=expected.mode;}
   if(at.owner!=expected.owner||at.mode!=expected.mode||at.recent!=expected.recent||at.weapon!=expected.weapon)__leave;
   if(expected.mode>=IMR_FIRST_EXTRA_SELECTOR){
    if(!h->services.capture_member(h->services.user,expected.mode,&handle,&outgoing_evidence)||!ih_extra_reference(h->memory,l->thread,h->registry,&handle,&outgoing_evidence,expected.mode,&outgoing))__leave;
   }
   projected=at;projected.mode=requested;
   if(!ih_native_view(h->memory,l->thread,l->owner,l->session,l->before.words.recent,l->before.words.weapon,&view))__leave;
   if(!iho_plan(&view,l->thread,l->owner,l->session,l->before.words,requested,projected,IHO_MAIN,outgoing.extra?&outgoing:NULL,h->services.extra_class,&plan))__leave;
  }else{
   projected=at;projected.mode=projected.weapon=1;
   if(!ih_native_view(h->memory,l->thread,l->owner,l->session,at.recent,at.weapon,&view))__leave;
   if(!iho_reset_current(&view,l->thread,l->owner,l->session,at,projected,kind,requested,&plan))__leave;
  }
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
  /* Keep provenance for a temporarily unreadable member. Publication lends
   * only the fields whose current membership is independently qualified. */
  if(native)view=plan.next;
#endif
  if(plan.next.recent.extra&&(!h->services.capture_member(h->services.user,plan.next.recent.selector,&handle,&recent)||!imr_handle_equal(handle,plan.next.recent.handle))){
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
   if(native){plan.next.recent=(InventoryHistoryRef){0};plan.next.recent.selector=at.recent;}else
#endif
   __leave;
  }
  if(plan.next.weapon.extra&&(!h->services.capture_member(h->services.user,plan.next.weapon.selector,&handle,&weapon)||!imr_handle_equal(handle,plan.next.weapon.handle))){
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
   if(native){plan.next.weapon=(InventoryHistoryRef){0};plan.next.weapon.selector=at.weapon;}else
#endif
   __leave;
  }
  if(!ihp_prepare(&plan.next,h->registry,&recent,&weapon,h->services.recent_permissions,h->services.weapon_permissions,h->services.now_ms,h->services.max_age,&prepared)||!l->ready(l->user))__leave;
  if(!hcs_enter(&l->scope,&actual,kind,observed_return,1))__leave;admitted=1;
  if(!ihp_begin(h->publication,l->thread,&token))__leave;
  if(
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
     !native&&
#endif
     !h->services.write_history(h->services.user,plan.desired.recent,plan.desired.weapon))__leave;
  if(!l->scope.open||!l->ready(l->user)||!ihp_commit(h->publication,l->thread,token,&plan.next,&prepared,hwh_scalars,h)||
     !ih_save_extras(h->memory,
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
     native?&view:
#endif
     &plan.next))__leave;
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
  if(native&&kind==1)l->native_main=at;
#endif
  complete=1;result=HWH_APPLIED;
 }__finally{
  if(!complete){
   if(token)(void)ihp_abort(h->publication,l->thread,token);
   /* A nested original can invalidate an unentered observation while reads
    * are suspended. No EIF effect entered: withhold, do not call it corruption. */
   if(!admitted&&!token&&!l->scope.open&&!l->failed)result=HWH_FOREIGN;
   else hwh_fail(h);
  }
  if(admitted&&!hcs_leave(&l->scope,&actual,complete)){if(complete){hwh_fail(h);result=HWH_FAILED;}}
 }
 return (int)result;
}
#endif
