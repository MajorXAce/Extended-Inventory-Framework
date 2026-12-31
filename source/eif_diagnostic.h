#ifndef EIF_DIAGNOSTIC_H
#define EIF_DIAGNOSTIC_H
/* Scalar diagnostic control ABI (Windows x64, fixed-width scalars, no pointers).
 *
 * Two exports of the observer DLL. A caller may be any thread. Neither export touches the SDK, the game, hooks, native
 * fields or files, and neither waits: a request only validates scalars and the caller's idea of this process, then
 * atomically enqueues one command for the SDK game-thread callback, which applies it (or refuses it) later.
 *
 *   uint32_t eif_diagnostic_request(module, command, expected_pid, expected_birth)
 *       Returns 0 for a refusal, or a positive ticket (1..EIF_DIAG_MAX_TICKETS) for a queued request.
 *       A positive result means "queued", never "applied": read the status to see the outcome.
 *   uint64_t eif_diagnostic_status(module, expected_pid, expected_birth)
 *       Returns 0 for a refusal, otherwise the packed snapshot below (version >= 1 so a snapshot is never 0).
 *
 * expected_pid / expected_birth: this process's ID and creation time (FILETIME, 100 ns ticks since 1601) as the caller
 * just observed them. A stale or foreign value is refused. They are identity checks, not permission or authentication. */
#include <stdint.h>

#define EIF_DIAG_ABI_VERSION 1u
#define EIF_DIAG_MODULE_DROP 1u
#define EIF_DIAG_MODULE_RAW_RADIAL 2u /* Commands1..4; phase4 RAW_METADATA_ARMED only; gameplay/lifecycle HELD. */
#define EIF_DIAG_CMD_SETUP   1u   /* bind the post-launch control file, validate, install the (at most two) hooks; capture stays off */
#define EIF_DIAG_CMD_ARM     2u   /* open the next 5 s / 300 tick / 2048 row window (needs a completed setup) */
#define EIF_DIAG_CMD_FINISH  3u   /* end the active window and write its complete file */
#define EIF_DIAG_CMD_REMOVAL_PERMIT 5u   /* OPTIONAL (167): ask for the one-shot lab removal permission for THIS run. Validates the same current-process control as SETUP but never sets up, binds the recorder run, installs hooks or arms. An older component refuses it as BAD_COMMAND. */
#define EIF_DIAG_CMD_CONSUMER_SNAPSHOT 6u /* read-only owner snapshot +one bounded capture; no setup/permission */
#define EIF_DIAG_CMD_UNIT_TARGETS 7u /* Private default-off module-only packet; no consumer snapshot or native getters. */
#define EIF_DIAG_CMD_STOP    4u   /* terminal: end capture, discard an unfinished window, keep forwarding; no unload, no retry */

/* Limits (own mailbox only; they do not change the capture bounds of three windows, 5 s, 300 ticks, 2048 rows). */
#define EIF_DIAG_MAX_TICKETS       64u    /* accepted requests per process; refused requests consume no ticket */
#define EIF_DIAG_MAX_REQUEST_CALLS 256u   /* calls that reach identity validation, accepted or refused; later calls return 0 without any OS query */
#define EIF_DIAG_MAX_STATUS_CALLS  4096u  /* same for status */

/* Status word, one 64-bit atomic. Bit positions are part of the ABI. Fields are published together by single compare-exchange
 * updates, so one read is consistent; a snapshot can lag the SDK callback by up to one tick (phase) or one export. */
#define EIF_DIAG_SH_VERSION        0    /*  8 bits  EIF_DIAG_ABI_VERSION (added on read) */
#define EIF_DIAG_SH_PHASE          8    /*  4 bits  EIF_DIAG_PHASE_* */
#define EIF_DIAG_SH_WINDOWS        12   /*  2 bits  windows armed so far (0..3) */
#define EIF_DIAG_SH_EXPORTS        14   /*  2 bits  complete files written (0..3) */
#define EIF_DIAG_SH_LAST_RESULT    16   /*  2 bits  EIF_DIAG_RESULT_* of the last completed request */
#define EIF_DIAG_SH_LAST_REASON    18   /*  6 bits  EIF_DIAG_REASON_* (also the last export-side refusal) */
#define EIF_DIAG_SH_TICKETS_ISSUED 24   /*  7 bits  tickets handed out so far (0..64) */
#define EIF_DIAG_SH_EXECUTING      31   /*  1 bit   the SDK callback has taken the pending request */
#define EIF_DIAG_SH_TICKET_DONE    32   /*  7 bits  ticket of the last completed request */
#define EIF_DIAG_SH_PENDING_CMD    40   /*  3 bits  queued command, 0 when the mailbox is free (BUSY otherwise) */
#define EIF_DIAG_SH_TERMINAL       44   /*  6 bits  terminal reason code of the capture component (0 while live) */
#define EIF_DIAG_SH_PERMIT         50   /*  3 bits  ERP_* state of the removal permission (0 absent,1 granted,2 consumed,3 entered,4 revoked,5 expired); additive in version 1, old readers ignore it */
/* bits 53..63 are zero in version 1. */
#define EIF_DIAG_FIELD(word, shift, bits) ((unsigned)(((word) >> (shift)) & ((1ull << (bits)) - 1ull)))

enum {  /* EIF_DIAG_SH_PHASE */
    EIF_DIAG_PHASE_OFF = 0,          /* component not initialised or refused at init: requests refuse; status may return versioned OFF */
    EIF_DIAG_PHASE_IDLE = 1,         /* callbacks registered, nothing started: no hooks, no capture, no polling */
    EIF_DIAG_PHASE_WAITING_BIND = 2, /* finite wait for a valid control file; no hooks */
    EIF_DIAG_PHASE_READY = 3,        /* hooks installed, capture off */
    EIF_DIAG_PHASE_ARMED = 4,        /* a window is sampling */
    EIF_DIAG_PHASE_STOPPED = 6,      /* STOP applied (terminal) */
    EIF_DIAG_PHASE_ENDED = 7         /* any other terminal cause: see the terminal reason */
};
enum { EIF_DIAG_RESULT_NONE = 0, EIF_DIAG_RESULT_APPLIED = 1, EIF_DIAG_RESULT_REFUSED = 2 };
enum {  /* EIF_DIAG_SH_LAST_REASON */
    EIF_DIAG_REASON_NONE = 0, EIF_DIAG_REASON_BAD_MODULE = 1, EIF_DIAG_REASON_BAD_COMMAND = 2, EIF_DIAG_REASON_BAD_IDENTITY = 3,
    EIF_DIAG_REASON_BUSY = 4, EIF_DIAG_REASON_TICKETS_EXHAUSTED = 5, EIF_DIAG_REASON_TERMINAL = 6,
    /* 7 (not initialised) and 8 (call budget) return 0 and are not recorded. */
    EIF_DIAG_REASON_PHASE = 9, EIF_DIAG_REASON_NOT_LOADED = 10, EIF_DIAG_REASON_SETUP_FAILED = 11, EIF_DIAG_REASON_ARM_REFUSED = 12,
    EIF_DIAG_REASON_FINISH_FAILED = 13, EIF_DIAG_REASON_SESSION_END = 14,
    EIF_DIAG_REASON_BIND_BASE = 16,  /* setup (or permission) refused by the control check: 16 + bind reason (1 unreadable, 2 malformed, 3 process metadata, 4 PID, 5 birth, 6 run ID used) */
    EIF_DIAG_REASON_PERMIT_STATE = 32,    /* a removal permission was already granted, consumed, revoked or expired in this process (one per process) */
    EIF_DIAG_REASON_CONSUMER_OWNER = 34, EIF_DIAG_REASON_CONSUMER_CAPTURE = 35, EIF_DIAG_REASON_CONSUMER_CHANGED = 36,
    EIF_DIAG_REASON_PERMIT_ATTEMPTS = 33  /* control validation for a permission failed 4 times; no more attempts */
};

#ifdef __cplusplus
extern "C" {
#endif
__declspec(dllexport) uint32_t eif_diagnostic_request(uint32_t module, uint32_t command, uint32_t expected_pid, uint64_t expected_birth);
__declspec(dllexport) uint64_t eif_diagnostic_status(uint32_t module, uint32_t expected_pid, uint64_t expected_birth);
#ifdef __cplusplus
}
#endif
#endif
