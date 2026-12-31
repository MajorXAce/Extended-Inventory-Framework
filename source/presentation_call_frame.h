/* Exact authored CALL-wrapper frame layout; original RDI and observed context are inputs.
 * Only the wrapper applies chosen/commit to its site-specific EDI return contract. */
#ifndef USS_PRESENTATION_CALL_FRAME_H
#define USS_PRESENTATION_CALL_FRAME_H
#include <stdint.h>
#include <stddef.h>
typedef struct PcwFrame {
 uint64_t original,owner,mode,caller_rsp,return_address;
 uint32_t chosen,commit;
 void* record;
} PcwFrame;
_Static_assert(sizeof(PcwFrame)==56,"ASM frame size");
_Static_assert(offsetof(PcwFrame,chosen)==40&&offsetof(PcwFrame,commit)==44&&offsetof(PcwFrame,record)==48,"ASM return offsets");
#endif
