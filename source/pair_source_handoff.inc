/* EIF-R708 (from R696). Source identity supplied at native start, consumed at
 * native release. Nothing in this file writes a hook; expenditure_site_install.h
 * does, and only when every pinned byte matches.
 *
 *   753CFA  CALL StartAbility   EBX = source weapon W        -> psh_arm
 *   7CB0EE  row commit          new activation replaces old  -> psh_commit
 *   7C8989  tick loop, per row  activation this loop serves  -> psh_loop_site (asm)
 *   10A267B CALL clear flag     admission BEFORE the clear   -> psh_admit
 *   10A2697 tick5 CALL, 10A26EE finalizer TAIL               -> pair_expenditure.inc
 *
 * One record for the registered owner's ability row. Every commit of that row
 * rewrites it. It holds no slot contents and nothing reconciles it. */
#ifndef PAIR_SOURCE_HANDOFF_INC
#define PAIR_SOURCE_HANDOFF_INC
enum {PSH_UNKNOWN=0,PSH_OTHER,PSH_MEMBER};           /* what the source weapon is */
enum {PSH_NATIVE=0,PSH_EXACT,PSH_SPENT,PSH_HOLD};    /* what a release offer may do */
typedef struct PshSource {
 unsigned kind;
 uint32_t owner,ability,weapon,selector;   /* weapon is native W, all 32 bits */
 InventorySlotHandle handle;               /* registered member: identity of the WEAPON registration, */
 uint64_t registration,session,incarnation;/* which two activations can share */
} PshSource;
static struct {PshSource source;unsigned entered;} psh_row;

/* Read or written by the 7C8989 stub, so they have external linkage. */
uint64_t psh_activation=0;      /* identity of the ACTIVATION; only psh_commit advances it */
uint64_t psh_loop_activation=0; /* activation the current tick loop started serving */
uint32_t psh_loop_owner=0;      /* the one owner whose rows are recorded */

/* A start between 753CFA and its own commit, keyed by the invocation's entry
 * stack slot: a start nested inside the old finalizer cannot take or lose the
 * outer start's weapon. Per thread, because the key is a stack address. */
enum {PSH_PENDING=4};
static __declspec(thread) struct {const uintptr_t* entry;PshSource source;} psh_pending[PSH_PENDING];

/* Set by installation. */
uintptr_t psh_start_return=0;   /* game+753CFF */

/* Frames at this depth or deeper have returned once we are executing here. */
static void psh_forget(const uintptr_t* entry)
{
 for(unsigned i=0;i<PSH_PENDING;++i)if(psh_pending[i].entry&&psh_pending[i].entry<=entry)psh_pending[i].entry=NULL;
}

/* Is this owner the registry's owner, in a registry that can still name extras? */
static const InventoryMembershipRegistry* psh_scope(uint32_t owner)
{
 const InventoryMembershipRegistry* r=cand_registry();
 return r&&owner&&!r->retired&&owner==r->owner.binding.owner?r:NULL;
}

#ifdef EIF_SLOT_TABLE_A_LOCAL
static int psh_local_member(const InventoryMembershipRegistry* registry,const PickupMemberContext* member)
{
 return member->operation.state&&ct_local_matches(registry,member->selector,&member->registered,
        &member->operation.evidence,member->operation.registration);
}
static int psh_local_pending(const PickupMemberContext* member)
{
 return !member->operation.state&&member->runtime.extra.phase==EXTRA_BOUND&&
        member->completion.full_native_returned;
}
#endif

/* Exclusion by registered identity, not by a liveness check: W either IS one of
 * the registered extras' weapon entities or it is not one of ours. A member that
 * is momentarily unreadable therefore can never be mistaken for stock. */
void psh_arm(const uintptr_t* entry,uint32_t owner,uint32_t ability,uint32_t weapon)
{
 const InventoryMembershipRegistry* r;PshSource source={0};unsigned i,free_slot=PSH_PENDING;
 psh_forget(entry);
 if(!(r=psh_scope(owner)))return;
 source.owner=owner;source.ability=ability;source.weapon=weapon;
 source.session=r->session;source.incarnation=r->incarnation;
 source.kind=weapon?PSH_OTHER:PSH_UNKNOWN;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 if(r->thread==GetCurrentThreadId())for(i=0;i<eif_pair_actor.count;++i){
  const PickupMemberContext* member=&eif_pair_actor.frames.members[i];
  if(member->runtime.extra.evidence.member.entity!=weapon)continue;
  if(psh_local_pending(member)){source.kind=PSH_UNKNOWN;break;}
  if(!psh_local_member(r,member))continue;
  source.kind=PSH_MEMBER;source.selector=member->selector;
  source.registration=member->operation.registration;source.handle=member->registered;
  break;
 }else
#endif
 for(i=0;i<IMR_CAPACITY;++i){
  const InventoryRegistryEntry* item=&r->entries[i];
  if(!item->used||!item->state||item->state->evidence.member.entity!=weapon)continue;
  source.kind=PSH_MEMBER;source.selector=item->selector;source.registration=item->registration;
  source.handle.session=r->session;source.handle.incarnation=r->incarnation;
  source.handle.owner=owner;source.handle.serial=item->serial;source.handle.index=i;
 }
 for(i=0;i<PSH_PENDING;++i)if(!psh_pending[i].entry)free_slot=i;
 if(free_slot<PSH_PENDING){psh_pending[free_slot].source=source;psh_pending[free_slot].entry=entry;}
 XLOG("start owner=%u ability=%u weapon=%u kind=%u selector=%u kept=%u",owner,ability,weapon,source.kind,source.selector,free_slot<PSH_PENDING);
}

/* Called only from the 7CB0EE stub: after the old finalizer and every earlier
 * native call, before the first store of the successor row. */
void psh_commit(const uintptr_t* entry,uint32_t owner,uint32_t ability)
{
 const InventoryMembershipRegistry* r;PshSource source={0};unsigned i;
 if(!(r=psh_scope(owner))){psh_forget(entry);return;}
 source.owner=owner;source.ability=ability;source.session=r->session;source.incarnation=r->incarnation; /* UNKNOWN */
 for(i=0;i<PSH_PENDING;++i){
  if(psh_pending[i].entry!=entry)continue;
  if(*entry==psh_start_return&&psh_pending[i].source.owner==owner&&psh_pending[i].source.ability==ability)
   source=psh_pending[i].source;
 }
 psh_forget(entry);
 psh_loop_owner=owner;++psh_activation;psh_row.source=source;psh_row.entered=0;
#ifdef EIF_EXPEND_LOG
 {const unsigned at=xlog_committed++&7u;   /* found: who this StartAbility frame returns to; 753CFF is the empty weapon */
  xlog_commit[at].ability=ability;xlog_commit[at].kind=source.kind;xlog_commit[at].selector=source.selector;
  xlog_commit[at].found=(uint64_t)*entry;xlog_commit[at].activation=psh_activation;}
#endif
}

static int psh_registered(const InventoryMembershipRegistry* r,const PshSource* source)
{
#ifdef EIF_SLOT_TABLE_A_LOCAL
 if(r->thread==GetCurrentThreadId()){
 for(unsigned i=0;i<eif_pair_actor.count;++i){
  const PickupMemberContext* member=&eif_pair_actor.frames.members[i];
  if(member->selector==source->selector&&imr_handle_equal(member->registered,source->handle)&&
     member->operation.registration==source->registration&&psh_local_member(r,member))return 1;
 }
 return 0;
 }
#endif
 if(source->handle.index>=IMR_CAPACITY)return 0;
 const InventoryRegistryEntry* item=&r->entries[source->handle.index];
 return item->used&&item->serial==source->handle.serial&&item->registration==source->registration;
}

/* The source question only. Whether an exact release is possible right now is
 * asked separately (pex_admit), because it needs fresh native reads. */
static unsigned psh_decide(uint32_t owner,unsigned tick5,PshSource* source,uint64_t* activation)
{
 const InventoryMembershipRegistry* r=psh_scope(owner);unsigned i,extras=0;int current;
 if(!r)return PSH_NATIVE;
 current=psh_activation&&psh_row.source.owner==owner&&psh_row.source.session==r->session&&
    psh_row.source.incarnation==r->incarnation;
 if(current&&psh_row.source.kind==PSH_MEMBER&&psh_row.entered)return PSH_SPENT;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 if(r->thread==GetCurrentThreadId())for(i=0;i<eif_pair_actor.count;++i){
  const PickupMemberContext* member=&eif_pair_actor.frames.members[i];
  if(psh_local_member(r,member)||psh_local_pending(member)){extras=1;break;}
 }else
#endif
 for(i=0;i<IMR_CAPACITY;++i)extras|=r->entries[i].used;
 if(!extras)return PSH_NATIVE;               /* no extra exists that could be the source */
 if(!current||psh_row.source.kind==PSH_UNKNOWN)return PSH_HOLD;
 if(psh_row.source.kind==PSH_OTHER)return PSH_NATIVE;
 /* An older loop reloads the row's ability ID and would hand this successor its
  * own tick index. Leave the flag set: the successor's own loop reaches tick5. */
 if(tick5&&psh_loop_activation!=psh_activation)return PSH_HOLD;
 *source=psh_row.source;*activation=psh_activation;return PSH_EXACT;
}
#endif
