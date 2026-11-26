#pragma once

#include "Style.h"
#include "dsp/CabinetSettings.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

/**
    IMPULSE RESPONSE, at the page's foot: the cabinet as it stands, close microphones only, answering
    an impulse -- the very IR EXPORT IR writes (`IrExport::render`, cab, mono) -- drawn twice: as
    its frequency response under the left half, and as the impulse itself, its first
    `shownSeconds`, under the right half.

    It is information, so it is plain: no box, nothing to click.

    **Rendered on a thread of its own.** A cab IR is the model run offline for a quarter of a second,
    a few milliseconds in a release build and many more in a debug one, too much for the message
    thread at every tick of a drag and nothing the audio thread may do at all. `setState` hands the
    thread the latest settings and it renders them when it is free; a drag that moves faster than
    it renders is drawn at the last settings it finished, and settles on the ones it ends on. The
    room's controls are not part of what it is asked for, so moving the room renders nothing.
*/
class IrView : public juce::Component,
               private juce::Thread
{
public:
    IrView();
    ~IrView() override;

    /** The view's height in the design: the heading and the two plots with their scales under them. */
    static constexpr int plotHeight = 96;
    static constexpr int designHeight = Ui::Space::sectionHeader + Ui::Space::gutter + plotHeight;

    /** How much of the impulse is drawn: the cone, the box and the microphone have said nearly
        everything by then. */
    static constexpr double shownSeconds = 0.01;

    /** The response's range under its peak, decibels. */
    static constexpr float floorDb = -42.0f;

    /** Where the two plots are across the view: the response from the left edge, `leftWidth`
        wide, and the impulse from `rightLeft` to the right edge. The page lines them up with its
        halves. */
    void setColumns (int leftWidth, int rightLeft);

    /** The settings in force, from the page's poll. Asks for a render when what the cab IR depends
        on has changed, and takes up a render that has finished. Message thread. */
    void setState (const CabinetSettings&);

    /** Blocks until the render of the last settings given has been taken up, or `timeoutMs` has
        passed. For tests, which have no timer to wait on. */
    bool waitForRender (int timeoutMs);

    /** What is drawn: the impulse at the rate it was rendered at, its peak at one, and the response
        at `responseFrequencies()`, in decibels under its peak. Empty before the first render. */
    const std::vector<float>& getImpulse() const noexcept { return shown.impulse; }
    const std::vector<float>& getResponseDb() const noexcept { return shown.responseDb; }

    /** The frequencies the response is drawn at: log-spaced from 20 Hz to 20 kHz. */
    static const std::vector<float>& responseFrequencies();

    void paint (juce::Graphics&) override;

private:
    struct Result
    {
        std::vector<float> impulse, responseDb;
        bool silent = true;
        int generation = 0;
    };

    void run() override;

    /** Takes up a finished render, if there is one. Returns whether it did. */
    bool takeFinished();

    /** The settings with everything only the room hears put back to its defaults, so two settings
        that give the same cab IR compare equal. */
    static CabinetSettings cabOnly (CabinetSettings);

    static Result render (const CabinetSettings&, int generation);

    void paintImpulse (juce::Graphics&, juce::Rectangle<float> area) const;
    void paintResponse (juce::Graphics&, juce::Rectangle<float> area) const;

    int leftWidth = 0, rightLeft = 0;

    // Message thread.
    std::optional<CabinetSettings> requested;
    int requestedGeneration = 0;
    Result shown;

    // Shared with the render thread, under `lock`.
    juce::CriticalSection lock;
    std::optional<CabinetSettings> pending;
    int pendingGeneration = 0;
    std::optional<Result> finished;
    juce::WaitableEvent wake;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IrView)
};
