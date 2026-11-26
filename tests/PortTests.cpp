#include "helpers/test_helpers.h"

#include <dsp/PhysicalCabinet.h>
#include <plugin/LayoutState.h>
#include <ui/CabBuilder.h>
#include <ui/PortList.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

/*
    Ports and slanted fronts. A port is geometry -- a tube or a slot of a size and a length -- and
    the box's tuning is what that geometry comes out to, never a number of its own. These hold the
    presets to the tunings they were measured at, the builder to its rules, the session to what was
    built, and the model to hearing a port from where its mouth is.
*/

namespace
{
    constexpr double rate = 48000.0;

    float rmsAt (const PhysicalCabinet::Settings& settings, float hz)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        constexpr int length = 48000;
        std::vector<float> in ((size_t) length), left ((size_t) length), right ((size_t) length);

        for (int i = 0; i < length; ++i)
            in[(size_t) i] = 0.1f * std::sin (juce::MathConstants<float>::twoPi * hz * (float) i / (float) rate);

        engine.process (in.data(), left.data(), right.data(), length);

        auto energy = 0.0;

        for (int i = length / 2; i < length; ++i)
            energy += (double) left[(size_t) i] * (double) left[(size_t) i];

        return (float) std::sqrt (energy / (double) (length / 2));
    }

    PhysicalCabinet::Settings builtFrom (const Physics::CabinetLayout& layout)
    {
        PhysicalCabinet::Settings settings;
        settings.roomMix = 0.0f;
        settings.customLayout = true;
        settings.layout = Physics::constrain (layout);
        return settings;
    }
}

TEST_CASE ("Ports: every ported preset's ports tune it to its published tuning", "[ports]")
{
    for (int c = 0; c < Physics::numCabinets; ++c)
    {
        const auto& spec = Physics::cabinets[(size_t) c];
        const auto layout = Physics::layoutFor (c);

        INFO (spec.name);

        if (spec.tuningHz <= 0.0f)
        {
            CHECK (layout.portCount == 0);
            CHECK (juce::exactlyEqual (layout.tuningHz, 0.0f));
            continue;
        }

        REQUIRE (layout.portCount == spec.portCount);
        CHECK_THAT (layout.tuningHz, Catch::Matchers::WithinAbs (spec.tuningHz, 0.05f));

        // Built by hand it is the same box: every port fits where the preset put it.
        CHECK (Physics::constrain (layout) == layout);

        for (int i = 0; i < layout.portCount; ++i)
            CHECK (layout.ports[(size_t) i].lengthM >= Physics::minPortLengthM);
    }
}

TEST_CASE ("Ports: the tuning is Helmholtz's, from the ports' area and length", "[ports]")
{
    // One four-inch tube, 12 cm long, in 50 litres, worked by hand: an effective length of the tube
    // plus 1.46 radii, and c / 2 pi times the root of area over effective length over volume.
    std::array<Physics::LayoutPort, Physics::maxLayoutPorts> ports {};
    ports[0].widthM = 0.10f;
    ports[0].lengthM = 0.12f;

    const auto area = juce::MathConstants<float>::pi * 0.05f * 0.05f;
    const auto effective = 0.12f + 1.46f * 0.05f;
    const auto expected = 343.0f / juce::MathConstants<float>::twoPi * std::sqrt (area / effective / 0.05f);

    CHECK_THAT (Physics::portTuningHz (ports, 1, 50.0f), Catch::Matchers::WithinRel (expected, 1.0e-4f));

    // Longer is lower; a second port the same is higher by the root of two; a sealed box has none.
    auto longer = ports;
    longer[0].lengthM = 0.24f;
    CHECK (Physics::portTuningHz (longer, 1, 50.0f) < Physics::portTuningHz (ports, 1, 50.0f));

    ports[1] = ports[0];
    CHECK_THAT (Physics::portTuningHz (ports, 2, 50.0f), Catch::Matchers::WithinRel (expected * std::sqrt (2.0f), 1.0e-4f));
    CHECK (juce::exactlyEqual (Physics::portTuningHz (ports, 0, 50.0f), 0.0f));

    // And the length that tunes a box is the inverse of the tuning.
    const auto solved = Physics::portLengthFor (45.0f, 1, 0.10f, 80.0f);
    std::array<Physics::LayoutPort, Physics::maxLayoutPorts> one {};
    one[0].widthM = 0.10f;
    one[0].lengthM = solved;
    CHECK_THAT (Physics::portTuningHz (one, 1, 80.0f), Catch::Matchers::WithinAbs (45.0f, 0.01f));
}

TEST_CASE ("Ports: a front port is never on a cone, and a cone never on a front port", "[ports][builder]")
{
    auto layout = Physics::layoutFor (Physics::Preset::lemon);   // a 1x12, one cone at the centre
    layout.portCount = 1;
    layout.ports[0].widthM = 0.10f;
    layout.ports[0].x = 0.0f;
    layout.ports[0].y = 0.0f;

    // Over the cone: dropped, not moved, because there is no telling where it was meant to go.
    CHECK (Physics::constrain (layout).portCount == 0);

    // The same port in the back is where it may be.
    layout.ports[0].rear = true;
    CHECK (Physics::constrain (layout).portCount == 1);

    // A front port in the corner; a speaker moved onto it is refused by the builder's rule.
    layout.ports[0] = { 0, 0.08f, 0.05f, 0.1f, -0.24f, -0.21f, false };
    REQUIRE (Physics::constrain (layout).portCount == 1);
    CHECK_FALSE (CabBuilder::fits (layout, Physics::size12, -0.14f, -0.12f, 0));
}

TEST_CASE ("Ports: ports and a slant survive the session", "[ports][state]")
{
    auto layout = Physics::layoutFor (Physics::Preset::usTrad);
    layout.slantDegrees = 12.0f;
    layout.boxLitres = Physics::internalLitres (layout.widthM, layout.heightM, layout.depthM, layout.slantDegrees);
    layout.portCount = 2;
    layout.ports[0] = { 0, 0.06f, 0.05f, 0.10f, -0.34f, -0.34f, false };
    layout.ports[1] = { 1, 0.20f, 0.05f, 0.15f, 0.0f, -0.32f, true };

    juce::ValueTree state ("STATE");
    LayoutState::write (state, Physics::constrain (layout));
    const auto back = LayoutState::read (state);

    REQUIRE (back.has_value());
    CHECK (*back == Physics::constrain (layout));
    CHECK (back->portCount == 2);
    CHECK (back->tuningHz > 0.0f);
}

TEST_CASE ("Ports: a session from before ports keeps its tuning with a port in the back", "[ports][state]")
{
    // A built cabinet saved when a tuning was a number: no PORT children, a tuning on the box.
    auto layout = Physics::layoutFor (Physics::Preset::britDbs115);
    layout.portCount = 0;

    juce::ValueTree state ("STATE");
    LayoutState::write (state, layout);
    auto tree = state.getChildWithName ("CABINET");
    tree.setProperty ("tuning", 38.0f, nullptr);

    const auto back = LayoutState::read (state);

    REQUIRE (back.has_value());
    REQUIRE (back->portCount == 1);
    CHECK (back->ports[0].rear);
    CHECK_THAT (back->tuningHz, Catch::Matchers::WithinAbs (38.0f, 0.1f));
}

TEST_CASE ("Ports: a port is heard from its mouth", "[ports][physics]")
{
    // A 1x15's box and speaker with one port, the capsule over the port's mouth: in the front the
    // port is a few centimetres from the capsule, in the back it is round the box, so at the tuning
    // -- where the port carries the sound -- the front one is louder.
    auto layout = Physics::layoutFor (Physics::Preset::britDbs115);
    layout.portCount = 1;
    layout.ports[0] = { 0, 0.10f, 0.05f, 0.12f, 0.22f, -0.24f, false };

    auto front = builtFrom (layout);
    front.mics[0].offsetXCm = 22.0f;
    front.mics[0].offsetYCm = -24.0f;

    auto rear = front;
    rear.layout.ports[0].rear = true;

    const auto tuning = front.layout.tuningHz;
    REQUIRE (tuning > 20.0f);

    const auto frontLevel = rmsAt (front, tuning);
    const auto rearLevel = rmsAt (rear, tuning);

    WARN ("at the " << tuning << " Hz tuning, a front port over the capsule is "
                    << 20.0f * std::log10 (frontLevel / rearLevel) << " dB over the same port in the back");
    CHECK (frontLevel > rearLevel * 1.4f);
}

TEST_CASE ("Slant: a slanted front costs air and moves the upper cones", "[slant][physics]")
{
    // The wedge comes out of the top half's depth.
    CHECK (Physics::internalLitres (0.78f, 0.78f, 0.36f, 12.0f) < Physics::internalLitres (0.78f, 0.78f, 0.36f));
    CHECK (juce::exactlyEqual (Physics::internalLitres (0.78f, 0.78f, 0.36f, 0.0f), Physics::internalLitres (0.78f, 0.78f, 0.36f)));

    // Held to the builder's limit.
    auto layout = Physics::layoutFor (Physics::Preset::usTrad);
    layout.slantDegrees = 60.0f;
    CHECK (juce::exactlyEqual (Physics::constrain (layout).slantDegrees, Physics::maxSlantDegrees));

    // A capsule over an upper cone of a slanted 4x12 is further from it, and hears it from below
    // its axis: a different sound from the straight one, finite and at a similar level.
    auto straight = builtFrom (Physics::layoutFor (Physics::Preset::usTrad));
    straight.mics[0].offsetXCm = -18.5f;
    straight.mics[0].offsetYCm = 18.5f;

    auto slanted = straight;
    slanted.layout.slantDegrees = 12.0f;

    // Across three tones rather than at one: the preamp holds the level, so the difference is in
    // the shape, and any one tone can sit where the two happen to agree.
    auto widest = 0.0f;

    for (float hz : { 500.0f, 2000.0f, 5000.0f })
    {
        const auto a = rmsAt (straight, hz), b = rmsAt (slanted, hz);
        REQUIRE (std::isfinite (b));
        const auto apart = std::abs (20.0f * std::log10 (b / a));
        CHECK (apart < 12.0f);
        widest = juce::jmax (widest, apart);
    }

    CHECK (widest > 0.05f);
}

TEST_CASE ("Ports: the port list adds a port that fits, tuned to the speaker", "[ports][builder]")
{
    PortList list;

    // The 1x15's box sealed, with its own speaker's resonance: one tube of about four inches tunes
    // it there (four and a bit: a four-inch one would be shorter than the panel is thick).
    auto layout = Physics::layoutFor (Physics::Preset::britDbs115);
    layout.portCount = 0;
    layout = Physics::constrain (layout);

    Physics::CabinetLayout edited;
    int edits = 0;
    list.onLayout = [&] (const Physics::CabinetLayout& next) { edited = next; ++edits; };
    list.setState (layout, Physics::bass15.fs);

    juce::Button* add = nullptr;

    for (auto* child : list.getChildren())
        if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getButtonText() == "+ ADD PORT")
            add = button;

    REQUIRE (add != nullptr);
    REQUIRE (add->isEnabled());
    add->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    REQUIRE (edits == 1);
    REQUIRE (edited.portCount == 1);
    CHECK (Physics::portFits (edited, edited.ports[0], 0));

    const auto held = Physics::constrain (edited);
    REQUIRE (held.portCount == 1);
    CHECK (held.ports[0].widthM >= PortList::defaultDiameterM);
    CHECK (held.ports[0].widthM < 0.13f);
    CHECK_THAT (held.tuningHz, Catch::Matchers::WithinAbs (Physics::bass15.fs, 0.5f));

    // A 4x12 and a Vintage 30's 75 Hz: a four-inch tube cannot tune 130 litres that high, so the
    // bore is widened, and the box comes out as near as a round port will take it.
    edits = 0;
    list.setState (Physics::layoutFor (Physics::Preset::usTrad), 75.0f);
    add->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    REQUIRE (edits == 1);
    const auto wide = Physics::constrain (edited);
    REQUIRE (wide.portCount == 1);
    CHECK (wide.ports[0].widthM > PortList::defaultDiameterM);
    CHECK (wide.tuningHz > 50.0f);
}

TEST_CASE ("Ports: with the back open, ports do nothing at all", "[ports][physics]")
{
    // A port works against the air a closed box holds. With the back off there is none, so the
    // same open box with its ports and without them is the same sound, sample for sample.
    auto withPorts = Physics::layoutFor (Physics::Preset::britDbs115);   // the 1x15, two front ports
    REQUIRE (withPorts.portCount > 0);

    auto withoutPorts = withPorts;
    withoutPorts.portCount = 0;

    auto a = builtFrom (withPorts);
    auto b = builtFrom (withoutPorts);
    a.openBack = b.openBack = true;
    a.mics[0].offsetXCm = b.mics[0].offsetXCm = 22.0f;   // over a port's mouth
    a.mics[0].offsetYCm = b.mics[0].offsetYCm = -24.0f;

    const auto render = [] (const PhysicalCabinet::Settings& settings)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        std::vector<float> in (4096), left (4096), right (4096);
        juce::Random random (3);

        for (auto& x : in)
            x = 0.2f * (random.nextFloat() * 2.0f - 1.0f);

        engine.process (in.data(), left.data(), right.data(), (int) in.size());
        return left;
    };

    const auto x = render (a), y = render (b);

    for (size_t i = 0; i < x.size(); ++i)
        REQUIRE (juce::exactlyEqual (x[i], y[i]));

    // And closed, the same ports are heard.
    a.openBack = b.openBack = false;
    const auto closedWith = render (a), closedWithout = render (b);
    auto differs = false;

    for (size_t i = 0; i < closedWith.size(); ++i)
        differs = differs || ! juce::exactlyEqual (closedWith[i], closedWithout[i]);

    CHECK (differs);
}
