/* Experimental policy only: returns a proposed byte, never writes native memory.
 * Classification/event role and destination are deliberately distinct. */
#ifndef EIF_PICKUP_ACTIVATION_DECISION_H
#define EIF_PICKUP_ACTIVATION_DECISION_H
#include "pickup_activation_snapshot.h"
typedef enum PickupActivationDecision { PAC_KEEP_NATIVE=0,PAC_CLEAR_ACTIVE_PLACEMENT=1 } PickupActivationDecision;
static inline PickupActivationDecision pac_decide(const PickupActivationSnapshot* s,unsigned destination)
{
 /* Scope the first experiment to the measured ordinary-held switch-No case.
  * Zero temporary/sentinel keeps the conditional native selector meaningful.
  * Any incomplete evidence leaves native behavior untouched. */
 if(!s||!s->attempted||s->mask!=255||s->failed||s->fault||!s->token||!s->parent||
    !s->actor||!s->member||s->member==s->ordinary||destination<=4||destination==UINT32_MAX||
    s->role!=3||s->flag!=1||s->preference!=0||s->selected!=3||
    !s->ordinary||s->held!=s->ordinary||s->temporary||s->sentinel||!s->key)return PAC_KEEP_NATIVE;
 return PAC_CLEAR_ACTIVE_PLACEMENT;
}
#endif
