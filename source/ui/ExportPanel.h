#pragma once

#include "Controls.h"
#include "plugin/IrExport.h"

#include <functional>

/**
    The "EXPORT IR" panel, in the call-out the toolbar's button opens, as AURA's export is: the
    choices, then EXPORT… to pick where the file goes.

    - **WHAT**: the cab alone, mono -- every close microphone summed, no room -- or the cab and
      the room, stereo, the room microphones and the tail baked in.
    - **RATE**: the session's, or 44.1, 48 or 96 kHz.
    - **LEVEL**: as heard, or normalised to -1 dBFS.

    Holds no state but its choices; the owner picks the file and writes it.
*/
class ExportPanel : public juce::Component
{
public:
    /** `sessionRate` is named on the SESSION choice, so the default says what it will write. */
    explicit ExportPanel (double sessionRate);

    /** Called with the chosen options on EXPORT…; the call-out then closes. */
    std::function<void (IrExport::Options)> onExport;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 360, designHeight = 168;

private:
    IrExport::Options currentOptions() const;
    void close();

    Ui::Segments what, rate, level;
    juce::TextButton exportButton { juce::String::fromUTF8 ("EXPORT\xe2\x80\xa6") }, cancelButton { "CANCEL" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportPanel)
};
