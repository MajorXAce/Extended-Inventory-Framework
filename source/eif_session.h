/* Who may run EIF on this PC: its own player, playing alone, hosting or joined (EIF-JOINED-PLAYER-UTILITIES-076).
 *
 * The callers already take the character from the local player, so this only says that the session is one we
 * understand. self and host are the two peer ids the game keeps: they are equal exactly when this PC is the host. */
#ifndef EIF_SESSION_H
#define EIF_SESSION_H
#include "hellforge_mod.h"

static inline int eif_own_session(uint32_t role, uint32_t count, uint64_t self, uint64_t host)
{
    if (!count || !self || !host) return 0;
    if (role == HF_SESSION_SOLO) return count == 1 && self == host;
    if (role == HF_SESSION_HOST) return self == host;
    return role == HF_SESSION_JOINER && self != host;
}
#endif
