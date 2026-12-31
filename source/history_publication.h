/* OFFLINE remembered-history publication, not native memory access or effect admission.
 * ALL extra-aware consumers must bracket native scalar reads through this protocol.
 * Single writer, immutable owner/session/limits, no live reinitialization. */
#ifndef EIF_HISTORY_PUBLICATION_H
#define EIF_HISTORY_PUBLICATION_H
#include <stdatomic.h>
#include "inventory_history.h"
enum {IHP_STRIDE=8,IHP_FIELDS=3+2*IHP_STRIDE};
typedef struct HistoryPrepared {unsigned thread;uint32_t owner;uint64_t session;uint64_t words[IHP_FIELDS];} HistoryPrepared;
typedef struct HistoryPublication {
 unsigned thread;uint32_t owner;uint64_t session,max_age;
 _Atomic uint64_t sequence;_Atomic unsigned poisoned;_Atomic uint64_t words[IHP_FIELDS];
} HistoryPublication;
typedef struct HistoryPublishedRef {uint32_t selector,member;uint64_t registration,incarnation,serial,index;unsigned extra;} HistoryPublishedRef;
typedef int(*HistoryScalarRead)(void*,uint32_t*,uint32_t*);
static inline int ihp_init(HistoryPublication* p,unsigned thread,uint32_t owner,uint64_t session,uint64_t max_age)
{
 unsigned i;if(!p||!thread||!owner||!session||!max_age)return 0;
 p->thread=thread;p->owner=owner;p->session=session;p->max_age=max_age;
 atomic_init(&p->sequence,0);atomic_init(&p->poisoned,0);for(i=0;i<IHP_FIELDS;++i)atomic_init(&p->words[i],0);return 1;
}
/* Poison before registry/session/history lifetime mutation. Sticky: no refresh can undo it. */
static inline void ihp_poison(HistoryPublication* p){if(p)atomic_store(&p->poisoned,1);}
static inline int ihp_prepare(const InventoryHistory* h,const InventoryMembershipRegistry* registry,
 const ExtraSlotEvidence* recent,const ExtraSlotEvidence* weapon,unsigned recent_permissions,unsigned weapon_permissions,
 uint64_t captured_ms,uint64_t max_age,HistoryPrepared* output)
{
 HistoryPrepared v={0};unsigned i;
 if(!h||!h->initialized||!output||!max_age||(recent_permissions&~7u)||(weapon_permissions&~7u))return 0;
 v.thread=h->thread;v.owner=h->owner;v.session=h->session;v.words[0]=captured_ms;v.words[1]=max_age;v.words[2]=1;
 for(i=0;i<2;++i){
  const InventoryHistoryRef* ref=i?&h->weapon:&h->recent;unsigned at=3+i*IHP_STRIDE;InventoryMemberQuery q={0};InventoryMemberResult member={0};
  if(!ref->extra)continue; /* Native-only fields carry no duplicate selector. */
  v.words[at]=ref->selector;v.words[at+6]=i?weapon_permissions:recent_permissions;v.words[at+7]=1;
  q.use=IMR_OWNED;q.owner=h->owner;q.selector=ref->selector;q.thread=h->thread;q.session_ready=1;q.session=h->session;
  if(imr_lookup(registry,&q,&ref->handle,i?weapon:recent,&member)!=IMR_MEMBER||member.member_registration!=ref->registration)return 0;
  v.words[at+1]=member.member;v.words[at+2]=member.member_registration;v.words[at+3]=member.handle.incarnation;v.words[at+4]=member.handle.serial;v.words[at+5]=member.handle.index;
 }
 *output=v;return 1;
}
static inline int ihp_begin(HistoryPublication* p,unsigned thread,uint64_t* token)
{
 uint64_t before;if(!p||!token||thread!=p->thread||atomic_load(&p->poisoned))return 0;
 before=atomic_load(&p->sequence);if((before&1)||before>UINT64_MAX-2||!atomic_compare_exchange_strong(&p->sequence,&before,before+1))return 0;
 atomic_store(&p->words[2],0);*token=before+1;return 1;
}
static inline int ihp_abort(HistoryPublication* p,unsigned thread,uint64_t token)
{
 if(!p||thread!=p->thread||!(token&1)||atomic_load(&p->sequence)!=token)return 0;
 ihp_poison(p);atomic_store(&p->words[2],0);atomic_store(&p->sequence,token+1);return 1;
}
/* Close only this read-only publication attempt. Existing poison is sticky. */
static inline void ihp_cancel_refresh(HistoryPublication* p,unsigned thread,uint64_t token)
{
 if(!p||thread!=p->thread||!(token&1)||atomic_load(&p->sequence)!=token)return;
 atomic_store(&p->words[2],0);atomic_store(&p->sequence,token+1);
}
/* The writer owns effects and must poison on uncertain commit. A read-only
 * refresh instead removes fields native no longer names; no new extra is inferred. */
static inline int ihp_commit_observed(HistoryPublication* p,unsigned thread,uint64_t token,const InventoryHistory* h,
 const HistoryPrepared* prepared,HistoryScalarRead read,void* user,InventoryHistory* refreshed)
{
 uint32_t recent,weapon;unsigned i;HistoryPrepared publish;InventoryHistory view;
 if(!p||thread!=p->thread||!(token&1)||atomic_load(&p->sequence)!=token)return 0;
 if(!h||!ih_context(h,thread,p->owner,p->session)||!prepared||prepared->thread!=thread||prepared->owner!=p->owner||prepared->session!=p->session||!prepared->words[2]||!prepared->words[1]||prepared->words[1]>p->max_age||
  atomic_load(&p->poisoned)||!read||!read(user,&recent,&weapon))goto refuse;
 publish=*prepared;view=*h;
 /* This is the owned write's readback, not equality with a persistent stock
  * mirror. Both written words must match even when neither field is extra. */
 if(!refreshed&&(recent!=h->recent.selector||weapon!=h->weapon.selector))goto refuse;
 for(i=0;i<2;++i){
  const InventoryHistoryRef* ref=i?&h->weapon:&h->recent;unsigned at=3+i*IHP_STRIDE;
  if(prepared->words[at+7]!=ref->extra||(!ref->extra&&prepared->words[at])||
     (ref->extra&&(prepared->words[at]!=ref->selector||
      prepared->words[at+2]!=ref->registration||prepared->words[at+3]!=ref->handle.incarnation||prepared->words[at+4]!=ref->handle.serial||prepared->words[at+5]!=ref->handle.index)))goto refuse;
  if(ref->extra&&(i?weapon:recent)!=ref->selector){
   if(!refreshed)goto refuse;
   if(i)view.weapon=(InventoryHistoryRef){0};else view.recent=(InventoryHistoryRef){0};
   memset(&publish.words[at],0,IHP_STRIDE*sizeof(publish.words[0]));
  }
 }
 for(i=0;i<IHP_FIELDS;++i)atomic_store(&p->words[i],publish.words[i]);
 if(atomic_load(&p->poisoned))goto refuse;
 if(refreshed)*refreshed=view;
 atomic_store(&p->sequence,token+1);return 1;
refuse:
 if(!refreshed)(void)ihp_abort(p,thread,token);
 else ihp_cancel_refresh(p,thread,token); /* no effects owned; retain any existing poison */
 return 0;
}
static inline int ihp_commit(HistoryPublication* p,unsigned thread,uint64_t token,const InventoryHistory* h,
 const HistoryPrepared* prepared,HistoryScalarRead read,void* user)
{return ihp_commit_observed(p,thread,token,h,prepared,read,user,NULL);}
static inline int ihp_refresh_native(HistoryPublication* p,unsigned thread,uint64_t token,InventoryHistory* view,
 const HistoryPrepared* prepared,HistoryScalarRead read,void* user)
{return ihp_commit_observed(p,thread,token,view,prepared,read,user,view);}
static inline unsigned ihp_consume(const HistoryPublication* p,uint32_t owner,uint64_t session,unsigned ready,
 unsigned which,unsigned purpose,uint64_t now_ms,HistoryScalarRead read,void* user,HistoryPublishedRef* output)
{
 uint64_t before,words[IHP_FIELDS];uint32_t recent,weapon;unsigned i,at;HistoryPublishedRef result={0};
 if(!p||!output||!ready||owner!=p->owner||session!=p->session||(which!=IH_RECENT&&which!=IH_WEAPON)||
  (purpose!=IH_DISPLAY&&purpose!=IH_RETURN&&purpose!=IH_INPUT)||atomic_load(&p->poisoned))return IMR_REFUSE;
 before=atomic_load(&p->sequence);if(before&1)return IMR_REFUSE;
 for(i=0;i<IHP_FIELDS;++i)words[i]=atomic_load(&p->words[i]);
 if(!read||!read(user,&recent,&weapon))return IMR_REFUSE;
 if(atomic_load(&p->sequence)!=before||atomic_load(&p->poisoned))return IMR_REFUSE;
 result.selector=which==IH_WEAPON?weapon:recent;
 if(result.selector>=1&&result.selector<=(which==IH_WEAPON?3u:4u)){*output=result;return IMR_NATIVE;}
 if(!words[2]||!words[1]||words[1]>p->max_age||now_ms<words[0]||now_ms-words[0]>words[1])return IMR_REFUSE;
 at=3+(which==IH_WEAPON?IHP_STRIDE:0);
 if(result.selector<IMR_FIRST_EXTRA_SELECTOR||!words[at+7]||result.selector!=words[at]||!(words[at+6]&purpose))return IMR_REFUSE;
 result.extra=1;
 result.member=(uint32_t)words[at+1];result.registration=words[at+2];result.incarnation=words[at+3];result.serial=words[at+4];result.index=words[at+5];
 *output=result;return result.extra?IMR_MEMBER:IMR_NATIVE;
}
#endif
