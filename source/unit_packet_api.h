#ifndef EIF_UNIT_PACKET_API_H
#define EIF_UNIT_PACKET_API_H
#include "unit_targets.h"
/* Internal linked C functions, not DLL exports or arbitrary pointer transport. */
unsigned eif_unit_target_packet(unsigned,const char*,UtPacket*);
unsigned eif_unit_target_current(const UtPacket*);
#endif
