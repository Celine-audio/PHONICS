#pragma once

#include "CabinetColumn.h"
#include "Controls.h"
#include "physics/CabinetLayout.h"

#include <array>
#include <functional>
#include <memory>

/**
    The cabinet's ports as a sheet, one row per port, the way the driver list lists the speakers:
    its number, its shape (a round tube or a slot), its size and its length, where its mouth is on
    the panel, which panel -- the front or the back -- and a way to take it out; under the rows, a
    way to put one in. With no ports the box is sealed; with any, it is a Helmholtz resonator, and
    the heading says what it is tuned to. The tuning is never set: it is what ports of these sizes
    come out to in this box (`Physics::portTuningHz`), which is how a real one is built.

    **An edit that cannot be built is refused**, by the layout's own rule (`Physics::portFits`): a
    port on the front must clear the cones and the other front ports and stay on the baffle. Every
    edit is a whole layout handed to `onLayout`, so this keeps no state of its own.
*/
class PortList : public juce::Component
{
public:
    PortList();
    ~PortList() override;

    /** Shows `layout`; `speakerFs` is the resonance a first port is tuned to. With `backOpen` the
        ports do nothing -- a port needs a sealed box to work against -- so the sheet is greyed and
        takes no edits, and keeps the ports for when the back goes on again. */
    void setState (const Physics::CabinetLayout&, float speakerFs, bool backOpen = false);

    std::function<void (const Physics::CabinetLayout&)> onLayout;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int maxRows = Physics::maxLayoutPorts;

    static constexpr int designWidth = CabinetColumn::width;
    static constexpr int designHeight = 2 * Ui::Space::sectionHeader + maxRows * Ui::Space::row;

    /** A first port's bore, metres: four inches, a common bass cabinet's. */
    static constexpr float defaultDiameterM = 0.10f;

    /** The widest round port a first port is widened to, to reach a high tuning: eight inches. */
    static constexpr float maxRoundDiameterM = 0.20f;

private:
    struct Row;

    void edit (const Physics::CabinetLayout&);
    void showShapeMenu (int port);
    void showSideMenu (int port);
    void addPort();

    /** Where a port like `port` could go on its panel: the first place it fits, from the bottom left. */
    static bool freeSpot (const Physics::CabinetLayout&, Physics::LayoutPort& port);

    std::array<std::unique_ptr<Row>, maxRows> rows;
    juce::TextButton add { "+ ADD PORT" };

    Physics::CabinetLayout layout;
    float fs = 60.0f;
    bool inactive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PortList)
};
