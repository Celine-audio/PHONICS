#pragma once

#include "Controls.h"
#include "Windows.h"
#include "plugin/IrExport.h"

#include <functional>

/**
    The "EXPORT IR" panel, in the call-out the toolbar's button opens, as AURA's export is: the
    choices, then EXPORT… to pick where the file goes.

    - **WHAT**: the cab alone, mono -- every close microphone summed, no room -- or the cab and
      the room, stereo, the room microphones and the tail baked in.

    The file is always 48 kHz (`IrExport::rate`) and normalised to -1 dBFS.

    Holds no state but its choices; the owner picks the file and writes it.
*/
class ExportPanel : public juce::Component
{
public:
    ExportPanel();

    /** Called with the chosen options on EXPORT…; the call-out then closes. */
    std::function<void (IrExport::Options)> onExport;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 360, designHeight = 124;

private:
    IrExport::Options currentOptions() const;
    void close();

    Ui::Segments what;
    // The windows' buttons, so the call-out answers as they do: EXPORT… the one Return would press.
    Ui::WindowButton exportButton { juce::String::fromUTF8 ("Export\xe2\x80\xa6"), true }, cancelButton { "Cancel" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportPanel)
};
