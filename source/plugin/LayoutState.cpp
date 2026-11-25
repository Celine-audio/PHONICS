#include "LayoutState.h"

namespace
{
    const juce::Identifier layoutTag { "CABINET" };
    const juce::Identifier driverTag { "DRIVER" };
}

void LayoutState::write (juce::ValueTree& state, const Physics::CabinetLayout& layout)
{
    juce::ValueTree tree (layoutTag);
    tree.setProperty ("width", layout.widthM, nullptr);
    tree.setProperty ("height", layout.heightM, nullptr);
    tree.setProperty ("depth", layout.depthM, nullptr);
    tree.setProperty ("litres", layout.boxLitres, nullptr);
    tree.setProperty ("tuning", layout.tuningHz, nullptr);
    tree.setProperty ("grille", layout.grilleDepthM, nullptr);
    tree.setProperty ("openBack", layout.openBack, nullptr);
    tree.setProperty ("trim", layout.levelTrimDb, nullptr);

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        juce::ValueTree driver (driverTag);
        driver.setProperty ("size", d.size, nullptr);
        driver.setProperty ("x", d.x, nullptr);
        driver.setProperty ("y", d.y, nullptr);
        tree.appendChild (driver, nullptr);
    }

    if (auto existing = state.getChildWithName (layoutTag); existing.isValid())
        state.removeChild (existing, nullptr);

    state.appendChild (tree, nullptr);
}

std::optional<Physics::CabinetLayout> LayoutState::read (const juce::ValueTree& state)
{
    const auto tree = state.getChildWithName (layoutTag);

    if (! tree.isValid())
        return std::nullopt;

    Physics::CabinetLayout layout;
    layout.widthM = (float) tree.getProperty ("width", layout.widthM);
    layout.heightM = (float) tree.getProperty ("height", layout.heightM);
    layout.depthM = (float) tree.getProperty ("depth", layout.depthM);
    layout.boxLitres = (float) tree.getProperty ("litres", layout.boxLitres);
    layout.tuningHz = (float) tree.getProperty ("tuning", layout.tuningHz);
    layout.grilleDepthM = (float) tree.getProperty ("grille", layout.grilleDepthM);
    layout.openBack = (float) tree.getProperty ("openBack", layout.openBack);
    layout.levelTrimDb = (float) tree.getProperty ("trim", layout.levelTrimDb);
    layout.count = 0;

    for (const auto& driver : tree)
    {
        if (! driver.hasType (driverTag) || layout.count >= Physics::maxLayoutDrivers)
            continue;

        layout.drivers[(size_t) layout.count++] = { (int) driver.getProperty ("size", Physics::size12),
                                                     (float) driver.getProperty ("x", 0.0f),
                                                     (float) driver.getProperty ("y", 0.0f) };
    }

    return Physics::constrain (layout);
}
