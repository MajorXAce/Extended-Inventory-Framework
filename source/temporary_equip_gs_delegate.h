#ifndef EIF_TEMPORARY_EQUIP_GS_DELEGATE_H
#define EIF_TEMPORARY_EQUIP_GS_DELEGATE_H
/* The shims' unwind records stand in for the stock function's frame. Where that frame has an exception handler (every handler
 * carrier here uses the same stock handler, RVA EIF_TMPSITE_STOCK_GS_HANDLER_RVA, which by code reading is the compiler's GS
 * cookie check) the record names THIS routine as its handler, and this routine runs the STOCK handler unchanged, with the
 * dispatcher context the stock frame would have produced:
 *   ImageBase / FunctionEntry / HandlerData  -> the game's (the OS filled in ours, which are the provider DLL's);
 *   EstablisherFrame                         -> plus the shim's own allocation, because Windows reports the stack pointer it
 *                                               held when it started THIS record, and the stock cookie sits relative to the
 *                                               stock frame's pointer.
 * Nothing is skipped or substituted: if the stock function entry cannot be found the process fails fast, like a corrupt cookie.
 * Record data (3 dwords, emitted by unwind/gen_unwind.py): stock window RVA, shim allocation, RVA of the stock handler data. */
#include <stdint.h>
#include <windows.h>
#include "temporary_equip_sites.h"
#include "temporary_equip_unwind_pins.h"

extern uint64_t eif_tmpsite_base;
volatile LONG eif_tmpsite_gs_calls;       /* diagnostics for the HOST: how often the delegate dispatched to the stock handler */

__declspec(noinline) EXCEPTION_DISPOSITION eif_tmpsite_gs_for_image(PEXCEPTION_RECORD record, PVOID frame, PCONTEXT context, PDISPATCHER_CONTEXT dispatch, uint64_t game)
{
    const uint32_t *data = (const uint32_t *)dispatch->HandlerData;
    DISPATCHER_CONTEXT stock;
    DWORD64 image = 0;
    if (!game || !data) __fastfail(FAST_FAIL_INVALID_ARG);
    stock = *dispatch;
    stock.ImageBase = game;
    stock.FunctionEntry = RtlLookupFunctionEntry(game + data[0], &image, NULL);
    if (!stock.FunctionEntry || image != game) __fastfail(FAST_FAIL_INVALID_ARG);
    stock.HandlerData = (PVOID)(uintptr_t)(game + data[2]);
    stock.EstablisherFrame = dispatch->EstablisherFrame + data[1];
    return ((PEXCEPTION_ROUTINE)(uintptr_t)(game + EIF_TMPSITE_STOCK_GS_HANDLER_RVA))(record, (char *)frame + data[1], context, &stock);
}
__declspec(noinline) EXCEPTION_DISPOSITION eif_tmpsite_gs_delegate(PEXCEPTION_RECORD record, PVOID frame, PCONTEXT context, PDISPATCHER_CONTEXT dispatch)
{
    InterlockedIncrement(&eif_tmpsite_gs_calls);
    return eif_tmpsite_gs_for_image(record,frame,context,dispatch,eif_tmpsite_base);
}
#endif
