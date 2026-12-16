#include "LayoutState.h"

namespace
{
    const juce::Identifier layoutTag { "CABINET" };
    const juce::Identifier driverTag { "DRIVER" };
    const juce::Identifier portTag { "PORT" };
}

void LayoutState::write (juce::ValueTree& state, const Physics::CabinetLayout& layout)
{
    juce::ValueTree tree (layoutTag);
    tree.setProperty ("width", layout.widthM, nullptr);
    tree.setProperty ("height", layout.heightM, nullptr);
    tree.setProperty ("depth", layout.depthM, nullptr);
    tree.setProperty ("litres", layout.boxLitres, nullptr);
    tree.setProperty ("grille", layout.grilleDepthM, nullptr);
    tree.setProperty ("openBack", layout.openBack, nullptr);
    tree.setProperty ("slant", layout.slantDegrees, nullptr);

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        juce::ValueTree driver (driverTag);
        driver.setProperty ("size", d.size, nullptr);
        driver.setProperty ("x", d.x, nullptr);
        driver.setProperty ("y", d.y, nullptr);
        driver.setProperty ("rearMounted", d.rearMounted, nullptr);
        tree.appendChild (driver, nullptr);
    }

    for (int i = 0; i < layout.portCount; ++i)
    {
        const auto& p = layout.ports[(size_t) i];
        juce::ValueTree port (portTag);
        port.setProperty ("shape", p.shape, nullptr);
        port.setProperty ("width", p.widthM, nullptr);
        port.setProperty ("height", p.heightM, nullptr);
        port.setProperty ("length", p.lengthM, nullptr);
        port.setProperty ("x", p.x, nullptr);
        port.setProperty ("y", p.y, nullptr);
        port.setProperty ("rear", p.rear, nullptr);
        tree.appendChild (port, nullptr);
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
    layout.grilleDepthM = (float) tree.getProperty ("grille", layout.grilleDepthM);
    layout.openBack = (float) tree.getProperty ("openBack", layout.openBack);
    layout.slantDegrees = (float) tree.getProperty ("slant", 0.0f);
    const auto defaultRearMounted = (bool) tree.getProperty ("rearMounted", true);
    layout.count = 0;
    layout.portCount = 0;

    for (const auto& driver : tree)
    {
        if (driver.hasType (portTag) && layout.portCount < Physics::maxLayoutPorts)
        {
            auto& p = layout.ports[(size_t) layout.portCount++];
            p.shape = (int) driver.getProperty ("shape", 0);
            p.widthM = (float) driver.getProperty ("width", p.widthM);
            p.heightM = (float) driver.getProperty ("height", p.heightM);
            p.lengthM = (float) driver.getProperty ("length", p.lengthM);
            p.x = (float) driver.getProperty ("x", 0.0f);
            p.y = (float) driver.getProperty ("y", 0.0f);
            p.rear = (bool) driver.getProperty ("rear", false);
            continue;
        }

        if (! driver.hasType (driverTag) || layout.count >= Physics::maxLayoutDrivers)
            continue;

        layout.drivers[(size_t) layout.count++] = { (int) driver.getProperty ("size", Physics::size12),
                                                     (float) driver.getProperty ("x", 0.0f),
                                                     (float) driver.getProperty ("y", 0.0f),
                                                     (bool) driver.getProperty ("rearMounted", defaultRearMounted) };
    }

    return Physics::constrain (layout);
}
