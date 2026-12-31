#ifndef EIF_SAMPLE_FILL_H
#define EIF_SAMPLE_FILL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t id;
    uint32_t generation;
} eif_sample_fill_identity;

/* Supplied by the native owner phase, after resolving both units and the
 * current child row. The caller does not retain a copy between invocations. */
typedef struct {
    eif_sample_fill_identity owner;
    eif_sample_fill_identity child;
    eif_sample_fill_identity held;
    uint32_t child_total;
    bool child_row_current;
    bool samples_selected;
} eif_sample_fill_view;

static inline bool eif_sample_fill_same(eif_sample_fill_identity a,
                                        eif_sample_fill_identity b)
{
    return a.id == b.id && a.generation == b.generation;
}

static inline bool eif_sample_fill_valid(eif_sample_fill_identity unit)
{
    return unit.id != 0 && unit.id != UINT32_MAX;
}

/* Use only at the stock fill property assignment, with a view for the same
 * native invocation. The stock setter owns the visual write. */
static inline float eif_sample_fill_scalar(const eif_sample_fill_view *view,
                                           eif_sample_fill_identity owner,
                                           eif_sample_fill_identity target,
                                           uint32_t property,
                                           float stock_value)
{
    if (property != UINT32_C(0x1c326a98) || !view ||
        !view->samples_selected || !view->child_row_current ||
        !eif_sample_fill_valid(owner) ||
        !eif_sample_fill_same(owner, view->owner) ||
        !eif_sample_fill_valid(view->child) ||
        !eif_sample_fill_valid(view->held) ||
        view->child.id == view->held.id) {
        return stock_value;
    }

    if (eif_sample_fill_same(target, view->child))
        return 0.0f;
    if (eif_sample_fill_same(target, view->held))
        return (float)view->child_total;
    return stock_value;
}

#endif
