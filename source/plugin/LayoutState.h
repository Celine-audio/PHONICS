#pragma once

#include "physics/CabinetLayout.h"

#include <juce_data_structures/juce_data_structures.h>

#include <optional>

/**
    The built cabinet in a session: a `CABINET` child of the plugin's state, with a
    `DRIVER` child per cone.

    The built cabinet is not a parameter -- eight positions and a size each is nothing a
    host can automate -- so it travels in the state tree beside them.
*/
namespace LayoutState
{
    /** Writes `layout` into `state`, replacing any built cabinet already there. Call it
        on a copy of the state, never on the live tree, which a host may be copying on
        another thread. */
    void write (juce::ValueTree& state, const Physics::CabinetLayout& layout);

    /** The built cabinet `state` holds, held to the builder's rules -- or nothing, for a
        session saved before the builder existed. */
    std::optional<Physics::CabinetLayout> read (const juce::ValueTree& state);
}
