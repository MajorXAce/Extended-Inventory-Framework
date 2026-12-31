/* Entry authorization for ONE synchronous selection call. No native invocation.
 * A platform must freshly capture evidence before begin and at lookup/finish. */
#ifndef USS_EXTRA_SELECTION_ENTRY_H
#define USS_EXTRA_SELECTION_ENTRY_H
#include "extra_slot_state.h"
enum { EXTRA_ENTRY_NATIVE=0,EXTRA_ENTRY_ARMED=1,EXTRA_ENTRY_REFUSE=2 };
enum { EXTRA_OUTGOING=0,EXTRA_INCOMING=1,EXTRA_LABEL=2 };
typedef struct ExtraSelectionEntry {
    unsigned thread,active,interrupted;
    uint64_t serial,token,registration,manager,row;
    uint32_t owner,outgoing,incoming,member;
} ExtraSelectionEntry;
static inline unsigned extra_entry_begin_ready(ExtraSelectionEntry* entry,ExtraSlotState* state,
    const ExtraSlotEvidence* current,unsigned thread,uint64_t manager,uint32_t owner,
    uint32_t requested,uint64_t* token,int ready)
{
    uint32_t outgoing;
    if(token)*token=0;
    if(!entry || !token || !current)return EXTRA_ENTRY_REFUSE;
    outgoing=binding_u32(current->owner.row+28);
    if(outgoing!=extra_slot_selector(state) && requested!=extra_slot_selector(state))return EXTRA_ENTRY_NATIVE;
    if(!thread || thread!=entry->thread || entry->active || entry->serial==UINT64_MAX ||
       !ready || !extra_slot_current(state,current) || manager!=current->owner.binding.manager ||
       owner!=current->owner.binding.owner ||
       (requested>6 && requested!=extra_slot_selector(state)))return EXTRA_ENTRY_REFUSE;
    entry->active=1;entry->interrupted=0;entry->token=++entry->serial;
    entry->registration=state->registration;entry->manager=manager;
    entry->row=current->owner.binding.row;entry->owner=owner;
    entry->outgoing=outgoing;entry->incoming=requested;entry->member=current->member.entity;
    *token=entry->token;return EXTRA_ENTRY_ARMED;
}
/* Normal requests retain idle readiness. Completion is a separate native
 * boundary and never changes the captured settled flag or action state. */
static inline unsigned extra_entry_begin(ExtraSelectionEntry* entry,ExtraSlotState* state,
    const ExtraSlotEvidence* current,unsigned thread,uint64_t manager,uint32_t owner,
    uint32_t requested,uint64_t* token)
{return extra_entry_begin_ready(entry,state,current,thread,manager,owner,requested,token,current && current->settled);}
typedef struct ExtraApplyState {
    uint32_t owner,mode,phase,timer,block,held,global_guard;unsigned flag47,state_byte;
} ExtraApplyState;
static inline int extra_apply_boundary_for(const ExtraSlotEvidence* current,const ExtraApplyState* apply,uint32_t selector)
{
    uint32_t magnitude;
    if(!current || !apply || !current->complete || binding_u32(current->owner.row+28)!=selector ||
       apply->owner!=current->owner.binding.owner || apply->mode!=selector || apply->held!=current->member.entity ||
       apply->block || apply->global_guard || apply->state_byte)return 0;
    if(current->settled && apply->phase==0 && !apply->timer && !apply->flag47)return 1;
    magnitude=apply->timer&0x7fffffffu;
    return apply->phase==1 && apply->flag47==1 && magnitude<0x7f800000u &&
        (!magnitude || (apply->timer&0x80000000u));
}
static inline int extra_apply_boundary(const ExtraSlotEvidence* current,const ExtraApplyState* apply)
{return extra_apply_boundary_for(current,apply,EIF163_EXTRA_SELECTOR);}
static inline unsigned extra_entry_begin_apply(ExtraSelectionEntry* entry,ExtraSlotState* state,
    const ExtraSlotEvidence* current,const ExtraApplyState* apply,unsigned thread,uint64_t manager,
    uint32_t owner,uint64_t* token)
{
    if(!state || !state->active || !extra_apply_boundary_for(current,apply,extra_slot_selector(state))){if(token)*token=0;return EXTRA_ENTRY_REFUSE;}
    return extra_entry_begin_ready(entry,state,current,thread,manager,owner,extra_slot_selector(state),token,1);
}
static inline int extra_entry_resolve(ExtraSelectionEntry* entry,ExtraSlotState* state,
    const ExtraSlotEvidence* current,unsigned thread,uint64_t token,uint64_t manager,
    uint32_t owner,uint64_t row,unsigned direction,uint32_t* member)
{
    uint32_t selection;
    if(!entry || !member || !entry->active || thread!=entry->thread || !token || token!=entry->token)return 0;
    selection=direction==EXTRA_OUTGOING?entry->outgoing:entry->incoming;
    if(direction>EXTRA_LABEL || selection!=extra_slot_selector(state) || !state || entry->registration!=state->registration ||
       !extra_slot_current(state,current) || manager!=entry->manager || owner!=entry->owner || row!=entry->row){
        entry->interrupted=1;return 0;
    }
    *member=entry->member;return 1;
}
/* A returned native call alone is not completion proof. The caller must capture
 * resulting selection AND held entity. Failure retains state as uncertain. */
static inline int extra_entry_finish(ExtraSelectionEntry* entry,ExtraSlotState* state,
    const ExtraSlotEvidence* current,unsigned thread,uint64_t token,uint32_t selected,uint32_t held)
{
    int ok;uint32_t expected=0;static const unsigned fields[6]={0,4,8,16,16,12};
    if(!entry || !entry->active || thread!=entry->thread || !token || token!=entry->token)return 0;
    if(current && selected>=1 && selected<=6)expected=binding_u32(current->owner.row+fields[selected-1]);
    ok=!entry->interrupted && state && entry->registration==state->registration &&
        extra_slot_current(state,current) && selected==entry->incoming && binding_u32(current->owner.row+28)==selected &&
        (selected==extra_slot_selector(state)?held==entry->member:
            selected==0?(held==0 || held==UINT32_MAX):
            expected && expected!=UINT32_MAX && held==expected);
    entry->active=0;
    if(!ok){extra_slot_invalidate(state,EXTRA_MANUAL_RESET);return 0;}
    return extra_slot_note_selection(state,entry->registration,current,selected==extra_slot_selector(state));
}
/* Native action updates may query the selected member after entry scope ends.
 * This read resolution is not permission to start another selection transaction. */
static inline int extra_action_member(const ExtraSelectionEntry* entry,const ExtraSlotState* state,
    const ExtraSlotEvidence* current,unsigned thread,uint64_t manager,uint32_t owner,uint64_t row,uint32_t* member)
{
    if(!entry || !member || !thread || thread!=entry->thread || !extra_slot_current(state,current) ||
       binding_u32(current->owner.row+28)!=extra_slot_selector(state) || manager!=current->owner.binding.manager ||
       owner!=current->owner.binding.owner || row!=current->owner.binding.row)return 0;
    if(!state->active && !(entry->active && !entry->interrupted && entry->registration==state->registration &&
        entry->incoming==extra_slot_selector(state) && entry->manager==manager && entry->owner==owner && entry->row==row))return 0;
    *member=state->evidence.member.entity;return 1;
}
#endif
