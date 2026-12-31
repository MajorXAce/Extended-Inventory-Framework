/* Native remembered-target return admission; NEVER rewrites the request.
 * Platform still9-only through the existing departure adapter. No native calls. */
#ifndef EIF_NATIVE_HISTORY_RETURN_ADAPTER_H
#define EIF_NATIVE_HISTORY_RETURN_ADAPTER_H
#include "native_temporary_return_adapter.h"
#include "inventory_history.h"
static inline int nhr_begin(NativeTemporaryReturn* r,NativeActionAdapter* departure,const NtrRequest* request,
 uint64_t expected_caller,const NscCapture* cap,const EntityInstance* ball,const InventoryHistory* history,
 unsigned permissions,uint64_t now,uint64_t timeout)
{
 InventoryHistoryRef reference={0};InventoryMemberResult member={0};
 if(!departure||!departure->slot||!departure->presentation||!request||!cap||!history||
 ih_resolve_native_history(history,request->identity.thread,request->identity.owner,request->identity.session,
 IH_RECENT,request->history,IH_RETURN,permissions,departure->presentation->session->registry,&cap->evidence,&reference,&member)!=IMR_MEMBER||
 !reference.extra||reference.selector!=request->requested||member.member!=departure->slot->evidence.member.entity||member.member_registration!=departure->slot->registration)return 0;
 return ntr_begin_policy(r,departure,request,expected_caller,cap,ball,now,timeout,1);
}
#endif
