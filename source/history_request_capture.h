/* Read-only request-boundary witness using the existing guarded action reader.
 * Platform separately pins module/session and supplies current thread/epoch.
 * Does not admit native effects, assume settled selection or require a ball. */
#ifndef EIF_HISTORY_REQUEST_CAPTURE_H
#define EIF_HISTORY_REQUEST_CAPTURE_H
/* Native mode/request0 is valid; it is not a remembered weapon/entity identity.
 * All owner, provenance, serial and publication checks remain independent. */
#include "action_state.h"
#include "history_callback_scope.h"
#include "inventory_history_observation.h"
typedef struct HistoryRequestWitness {HistoryCallbackIdentity identity;HistoryNativeWords words;uintptr_t context;uint32_t index,count;} HistoryRequestWitness;
static inline int hrc_capture(Reader* reader,uintptr_t action_global,const HistoryCallbackIdentity* expected,unsigned current_thread,uint64_t current_epoch,HistoryRequestWitness* output)
{
 UssActionState first={0},last={0};HistoryRequestWitness value={0};
 if(!reader||!expected||!output||!action_global||!current_thread||!current_epoch||expected->thread!=current_thread||expected->session!=current_epoch||!expected->serial||expected->requested==UINT32_MAX)return 0;
 if(!action_record(reader,action_global,expected->owner,&first)||first.manager!=expected->manager||first.record!=expected->record)return 0;
 if(!action_record(reader,action_global,expected->owner,&last)||first.manager!=last.manager||first.record!=last.record||first.context!=last.context||first.index!=last.index||first.count!=last.count||memcmp(&first.layout,&last.layout,sizeof(first.layout))||memcmp(first.row,last.row,sizeof(first.row)))return 0;
 value.identity=*expected;value.words=(HistoryNativeWords){u32(last.row),u32(last.row+4),u32(last.row+8),u32(last.row+12)};
 value.context=last.context;value.index=last.index;value.count=last.count;*output=value;return 1;
}
#endif
