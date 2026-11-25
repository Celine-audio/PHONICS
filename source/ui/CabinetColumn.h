#pragma once

#include "Style.h"

/**
    The grid the cabinet's column is drawn on: ENCLOSURE, DRIVERS, PORTS and TECHNICAL, one under
    the other beside the builder. Shared so the four line up: a row's label or number sits in the
    first `fieldsLeft` pixels and its first field starts there in all of them, so the size fields,
    the speakers' models and the ports' sizes begin on one vertical.

    Every width here is a whole pixel, and the three size fields are an exact third of what is left
    after the label: fields placed on fractions round to different widths and gaps, which is what
    made W, H and D look unevenly spaced.
*/
namespace CabinetColumn
{
    inline constexpr int width = 440;

    /** Where the first field of a row starts, after its label or its number and the cell gap. */
    inline constexpr int fieldsLeft = 84;

    /** A third of what is right of the label, with a cell gap between each: the W, H and D fields. */
    inline constexpr int third = (width - fieldsLeft - 2 * Ui::Space::cell) / 3;

    static_assert (fieldsLeft + 3 * third + 2 * Ui::Space::cell == width, "the three size fields fill the row exactly");

    /** The space between one section of the column and the next. */
    inline constexpr int sectionGap = Ui::Space::outer;
}
