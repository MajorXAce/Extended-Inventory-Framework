#ifndef EIF_NATIVE_RETURN_OWNER_H
#define EIF_NATIVE_RETURN_OWNER_H
#include <stdint.h>

/* Stack-owned by an individual native producer invocation. The producer
 * adapter copies the operand before the native lookup and shadows any parent,
 * including on refusal. It must leave on normal return and unwind. */
typedef enum EifReturnProducer {
    EIF_RETURN_THROW = 1,
    EIF_RETURN_CANCEL = 2
} EifReturnProducer;

typedef struct EifReturnOwner {
    struct EifReturnOwner* previous;
    EifReturnProducer producer;
    uint32_t key;
    unsigned used;
} EifReturnOwner;

void eif_return_owner_enter(EifReturnOwner*,EifReturnProducer,uint32_t key);
void eif_return_owner_leave(EifReturnOwner*);

#endif
