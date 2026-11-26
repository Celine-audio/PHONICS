#include "TechnicalPanel.h"

#include "Style.h"

#include "physics/Alignment.h"
#include "physics/Materials.h"

#include <cmath>

using namespace Ui;

TechnicalPanel::TechnicalPanel()
{
    setTitle ("Technical");
    setSize (designWidth, designHeight);
}

void TechnicalPanel::setState (const CabinetSettings& next, const Physics::CabinetLayout& nextLayout)
{
    const auto changed = ! (next == settings) || nextLayout != layout;

    settings = next;
    layout = nextLayout;

    if (changed)
        repaint();
}

void TechnicalPanel::setExcursion (float next)
{
    if (std::abs (next - excursion) > 0.005f)
    {
        excursion = next;
        repaint (excursionArea().toNearestInt());
    }
}

juce::Rectangle<float> TechnicalPanel::excursionArea() const
{
    return { 0.0f, (float) (getHeight() - excursionHeight), (float) getWidth(), (float) excursionHeight };
}

void TechnicalPanel::paint (juce::Graphics& g)
{
    const auto w = (float) getWidth();
    const auto headingHeight = (float) Space::sectionHeader;
    const auto rowHeight = (float) Space::row;
    const auto times = juce::String::fromUTF8 ("\xc3\x97");

    Sheet::drawHeading (g, { 0.0f, 0.0f, w, headingHeight }, "TECHNICAL");

    auto mostSize = Physics::size12, most = 0;

    for (int s = 0; s < Physics::numSizes; ++s)
        if (const auto n = layout.conesOfSize (s); n > most || (n == most && s == Physics::size12))
        {
            most = n;
            mostSize = s;
        }

    const auto& driver = Physics::driverForSize (mostSize, settings.speaker, settings.speaker10);
    const auto alignment = Physics::alignmentFor (layout, driver);
    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
    // Ports work only in a closed box: with the back off, the figures are the box's, not a tuning.
    const auto ported = layout.tuningHz > 0.0f && ! settings.openBack;

    const juce::String rows[][2] = {
        { "INT VOL", juce::String (juce::roundToInt (layout.boxLitres)) + " L" },
        { "PER CONE", juce::String (juce::roundToInt (layout.boxLitres / (float) juce::jmax (1, layout.count))) + " L" },
        { "FS", juce::String (driver.fs, 1) + " HZ" },
        { ported ? "FB" : "FC", juce::String (alignment.boxResonanceHz, 1) + " HZ" },
        { ported ? "F3" : "QTC", ported ? juce::String (alignment.f3Hz, 1) + " HZ" : juce::String (alignment.qtc, 2) },
        { "XMAX", juce::String (driver.xmax * 1000.0f, 1) + " MM" },
        { "PANEL", juce::String (juce::roundToInt (material.firstModeHz (layout.widthM, layout.heightM))) + " HZ" },
        { "SPEAKER", "INSPIRED BY " + juce::String (driver.inspiredBy).toUpperCase() },
    };

    // Two to a line, in halves with a wide gutter between them, so a figure on the left never reads
    // as the label of the one beside it.
    const auto gutter = 3.0f * (float) Space::gutter;
    const auto half = (w - gutter) * 0.5f;

    for (int i = 0; i < 2 * figureRows; ++i)
    {
        const auto x = (float) (i % 2) * (half + gutter);
        const auto y = headingHeight + (float) (i / 2) * rowHeight;
        drawReadout (g, { x, y, half, rowHeight }, rows[i][0], rows[i][1], Theme::phDim());
    }


    // How hard the cones are working, against their linear excursion, at the panel's foot.
    const auto block = excursionArea();

    text (g, "CONE EXCURSION", block.withHeight (12.0f), spaced (medium (8.0f), 1.0f), Theme::phLabel());
    text (g, juce::String (excursion, 2) + " " + times + " XMAX", block.withHeight (12.0f), mono (9.5f), Theme::phDim(),
          juce::Justification::centredRight);

    const auto meter = juce::Rectangle<float> (0.0f, block.getBottom() - 6.0f, w, 6.0f);
    g.setColour (Theme::phControl());
    g.fillRect (meter);
    g.setColour (Theme::phDim());
    g.fillRect (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, excursion * 0.5f)));
    g.setColour (Theme::phFaint());
    g.fillRect (juce::Rectangle<float> (1.0f, 12.0f).withCentre ({ meter.getX() + meter.getWidth() * 0.5f, meter.getCentreY() }));
}
