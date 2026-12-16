#include <PluginProcessor.h>
#include <ui/Stage.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    The stage, drawn and clicked. The pictures are the part a test cannot judge by reading the
    code: whether a microphone looks like one, whether the aim lies on the face, whether the room
    has anything in it. So the cases render the stage at the sizes the page gives it, save the
    pictures to /tmp to be looked at, and hold the one promise the camera makes in numbers: that
    the cabinet is centred.
*/

namespace
{
    /** The picture's settings: three close microphones of three families at different distances
        and angles, the second one being edited; the fourth is off, so it is not drawn. */
    PhysicalCabinet::Settings demoSettings (PluginProcessor& plugin)
    {
        auto settings = plugin.getPhysicsSettings();

        auto& first = settings.mics[0];
        first.enabled = true;
        first.model = 0;                // Dynamic 1: the grille outline
        first.distanceCm = 7.0f;
        first.offsetXCm = 0.0f;
        first.offsetYCm = 0.0f;
        first.angleDegrees = 0.0f;

        auto& second = settings.mics[1];
        second.enabled = true;
        second.model = 2;               // Condenser 1: the pill outline
        second.distanceCm = 12.0f;
        second.offsetXCm = -22.0f;
        second.offsetYCm = 18.0f;
        second.angleDegrees = 20.0f;
        second.elevationDegrees = 15.0f;

        auto& third = settings.mics[2];
        third.enabled = true;
        third.model = 1;                // Ribbon 1: the ribbon outline
        third.distanceCm = 5.0f;
        third.offsetXCm = 16.0f;
        third.offsetYCm = -20.0f;
        third.angleDegrees = -15.0f;
        third.elevationDegrees = -20.0f;

        settings.mics[3].enabled = false;

        return settings;
    }

    PhysicalCabinet::Settings withoutMics (PhysicalCabinet::Settings settings)
    {
        for (auto& mic : settings.mics)
            mic.enabled = false;

        return settings;
    }

    juce::Image snapshot (Stage& stage, int width, int height)
    {
        stage.setBounds (0, 0, width, height);
        return stage.createComponentSnapshot (stage.getLocalBounds(), true, 1.0f);
    }

    /** Writes a picture to the temp folder under `name`, and a copy to /tmp where that is
        somewhere else (macOS; on Linux it is the temp folder, and Windows has none). */
    juce::File save (const juce::Image& image, const juce::String& name)
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
        file.deleteFile();

        if (auto stream = file.createOutputStream())
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }

       #if ! JUCE_WINDOWS
        if (const auto copy = juce::File ("/tmp").getChildFile (name); copy != file)
        {
            copy.deleteFile();
            file.copyFileTo (copy);
        }
       #endif

        return file;
    }

    /** A mouse event at `at` on `stage`, the way a click arrives: a double click is the second of two. */
    juce::MouseEvent clickAt (Stage& stage, juce::Point<float> at, int clicks)
    {
        const auto now = juce::Time::getCurrentTime();

        return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                 0.0f, 0.0f, &stage, &stage, now, at, now, clicks, false };
    }
}

TEST_CASE ("The close camera keeps the cabinet where it is, whatever the microphones do", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);
    const auto layout = settings.effectiveLayout();

    for (const auto width : { 716, 980 })
    {
        Stage stage;
        stage.setBounds (0, 0, width, 430);
        stage.setMode (Stage::Mode::close, false);

        INFO ("width " << width);

        stage.setState (withoutMics (settings), layout, 0);
        const auto alone = stage.cabinetScreenBounds();

        // Inside the view, with room round it.
        REQUIRE (stage.getLocalBounds().toFloat().reduced (10.0f).contains (alone));

        // A microphone pulled out to a corner of its range, far from the cloth, does not move or
        // rescale the picture: the camera frames a fixed space, not what happens to be in it.
        auto cornered = settings;
        cornered.mics[1].offsetXCm = -40.0f;
        cornered.mics[1].offsetYCm = 60.0f;
        cornered.mics[1].distanceCm = 32.0f;
        stage.setState (cornered, layout, 1);

        const auto withMics = stage.cabinetScreenBounds();
        REQUIRE_THAT (withMics.getX(), Catch::Matchers::WithinAbs (alone.getX(), 0.01));
        REQUIRE_THAT (withMics.getY(), Catch::Matchers::WithinAbs (alone.getY(), 0.01));
        REQUIRE_THAT (withMics.getWidth(), Catch::Matchers::WithinAbs (alone.getWidth(), 0.01));

        // And the microphone it moved is still in the picture.
        REQUIRE (stage.getLocalBounds().toFloat().contains (stage.micScreenPosition (1)));
    }
}

TEST_CASE ("The stage is drawn in both views at the page's sizes, and saved for looking at", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);
    const auto layout = settings.effectiveLayout();

    for (const auto width : { 716, 980 })
    {
        const auto suffix = width == 716 ? juce::String() : juce::String ("-wide");

        Stage stage;
        stage.setState (settings, layout, 1);
        stage.setMode (Stage::Mode::close, false);

        const auto close = snapshot (stage, width, 430);
        const auto closeFile = save (close, "phonics-stage-close" + suffix + ".png");
        REQUIRE (closeFile.getSize() > 0);

        // A three-times crop round each of the three microphones in the picture, one per family, for the
        // detail: the heads are a few pixels across at this size, and only a crop shows what they are made of.
        if (width == 716)
        {
            for (const int slot : { 0, 1, 2 })
            {
                const auto mic = stage.micScreenPosition (slot);
                const juce::Rectangle<int> area (juce::roundToInt (mic.x) - 80, juce::roundToInt (mic.y) - 70, 160, 140);
                auto crop = close.getClippedImage (area.getIntersection (close.getBounds()));
                crop = crop.rescaled (crop.getWidth() * 3, crop.getHeight() * 3, juce::Graphics::highResamplingQuality);

                const auto cropFile = save (crop, "phonics-stage-close-crop" + (slot == 1 ? juce::String() : "-mic" + juce::String (slot + 1)) + ".png");
                REQUIRE (cropFile.getSize() > 0);
            }
        }

        // The room, with the room microphones as a pair and the cabinet turned by 30 degrees.
        auto room = settings;
        room.cabAngleDegrees = 30.0f;
        room.roomMicMode = 1;
        stage.setState (room, layout, 1);
        stage.setMode (Stage::Mode::room, false);

        const auto roomFile = save (snapshot (stage, width, 430), "phonics-stage-room" + suffix + ".png");
        REQUIRE (roomFile.getSize() > 0);

        if (width != 716)
            continue;

        // A cabinet leaned back on its stand, in a room damped hard enough to be covered in panels.
        auto treated = room;
        treated.cabTiltDegrees = 20.0f;
        treated.roomDamping = 0.85f;
        stage.setState (treated, layout, 1);

        const auto tiltFile = save (snapshot (stage, width, 430), "phonics-stage-room-tilt.png");
        REQUIRE (tiltFile.getSize() > 0);

        // The close view turned round to the cabinet's side, as a right-drag leaves it.
        stage.setState (settings, layout, 1);
        stage.setMode (Stage::Mode::close, false);

        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
        const auto now = juce::Time::getCurrentTime();
        const juce::Point<float> from { 300.0f, 200.0f }, to { 230.0f, 150.0f };

        stage.mouseDown ({ source, from, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, from, now, 1, false });
        stage.mouseDrag ({ source, to, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, from, now, 1, true });
        stage.mouseUp ({ source, to, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, from, now, 1, true });

        const auto orbitFile = save (snapshot (stage, width, 430), "phonics-stage-close-orbit.png");
        REQUIRE (orbitFile.getSize() > 0);

        // Round the back, with the back taken off: the hole and the speakers' magnets through it.
        auto openBack = settings;
        openBack.openBack = true;
        stage.setState (openBack, layout, 1);
        stage.setMode (Stage::Mode::room, false);
        stage.setMode (Stage::Mode::close, false);

        const juce::Point<float> start { 200.0f, 200.0f }, round { 600.0f, 230.0f };
        stage.mouseDown ({ source, start, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, false });
        stage.mouseDrag ({ source, round, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, true });
        stage.mouseUp ({ source, round, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, true });

        const auto backFile = save (snapshot (stage, width, 430), "phonics-stage-close-back.png");
        REQUIRE (backFile.getSize() > 0);

        // Round the back of the front-ported 1x15, from lower down and with the back fully off: the
        // speaker's back and the ports' tubes standing back from the baffle inside the box.
        auto ported = Physics::layoutFor (Physics::Preset::britDbs115);
        ported.openBack = 1.0f;
        stage.setState (openBack, ported, 0);
        stage.setMode (Stage::Mode::room, false);
        stage.setMode (Stage::Mode::close, false);

        const juce::Point<float> low { 600.0f, 150.0f };
        stage.mouseDown ({ source, start, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, false });
        stage.mouseDrag ({ source, low, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, true });
        stage.mouseUp ({ source, low, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, true });

        const auto portsFile = save (snapshot (stage, width, 430), "phonics-stage-close-back-ports.png");
        REQUIRE (portsFile.getSize() > 0);
    }
}

TEST_CASE ("A double-click on the cabinet in ROOM asks for CLOSE, and the stage stays where it is", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);

    Stage stage;
    stage.setBounds (0, 0, 716, 430);
    stage.setState (settings, settings.effectiveLayout(), 1);
    stage.setMode (Stage::Mode::room, false);

    int requests = 0;
    Stage::Mode requested = Stage::Mode::room;

    stage.onModeRequested = [&] (Stage::Mode mode)
    {
        ++requests;
        requested = mode;
    };

    const auto onCabinet = stage.cabinetScreenPosition();
    stage.mouseDoubleClick (clickAt (stage, onCabinet, 2));

    REQUIRE (requests == 1);
    REQUIRE (requested == Stage::Mode::close);
    REQUIRE (stage.getMode() == Stage::Mode::room);

    // Off the cabinet, a double-click asks for nothing.
    stage.mouseDoubleClick (clickAt (stage, { 5.0f, 5.0f }, 2));
    REQUIRE (requests == 1);
}

TEST_CASE ("A double-click in CLOSE away from the microphones asks for ROOM", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);

    Stage stage;
    stage.setBounds (0, 0, 716, 430);
    stage.setState (settings, settings.effectiveLayout(), 1);
    stage.setMode (Stage::Mode::close, false);

    int requests = 0;
    Stage::Mode requested = Stage::Mode::close;

    stage.onModeRequested = [&] (Stage::Mode mode)
    {
        ++requests;
        requested = mode;
    };

    // On a microphone, a double-click is a click on the microphone, not a request for the room.
    stage.mouseDoubleClick (clickAt (stage, stage.micScreenPosition (1), 2));
    REQUIRE (requests == 0);

    stage.mouseDoubleClick (clickAt (stage, { 5.0f, 5.0f }, 2));

    REQUIRE (requests == 1);
    REQUIRE (requested == Stage::Mode::room);
    REQUIRE (stage.getMode() == Stage::Mode::close);
}

TEST_CASE ("A right-drag in CLOSE turns the camera round the cabinet, and a right-click puts it back", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);

    Stage stage;
    stage.setBounds (0, 0, 716, 430);
    stage.setState (settings, settings.effectiveLayout(), 0);
    stage.setMode (Stage::Mode::close, false);

    const auto right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> start { 300.0f, 200.0f }, end { 360.0f, 170.0f };

    const auto before = stage.micScreenPosition (1);

    const juce::MouseEvent down { source, start, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, false };
    const juce::MouseEvent drag { source, end, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, true };

    stage.mouseDown (down);
    stage.mouseDrag (drag);
    stage.mouseUp (drag);

    // Turned: the azimuth moved with the drag across, the elevation with the drag up, and the
    // microphone is somewhere else on the screen because the camera is.
    REQUIRE_FALSE (juce::exactlyEqual (stage.getCloseAzimuth(), Scene::isoAzimuthDegrees));
    REQUIRE (stage.getCloseElevation() < Scene::isoElevationDegrees);
    REQUIRE (stage.micScreenPosition (1).getDistanceFrom (before) > 5.0f);

    // The cabinet stays in the picture from the new side.
    REQUIRE (stage.getLocalBounds().toFloat().contains (stage.cabinetScreenBounds().getCentre()));

    // A right-click without a drag goes back to where the view started.
    const juce::MouseEvent click { source, start, right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, start, now, 1, false };
    stage.mouseDown (click);
    stage.mouseUp (click);

    REQUIRE (juce::exactlyEqual (stage.getCloseAzimuth(), Scene::isoAzimuthDegrees));
    REQUIRE (juce::exactlyEqual (stage.getCloseElevation(), Scene::isoElevationDegrees));
    REQUIRE (stage.micScreenPosition (1).getDistanceFrom (before) < 0.01f);
}

TEST_CASE ("Holding a microphone, the wheel moves it in and out and the right button aims it", "[stage]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    const auto settings = demoSettings (plugin);

    Stage stage;
    stage.setBounds (0, 0, 716, 430);
    stage.setState (settings, settings.effectiveLayout(), 1);
    stage.setMode (Stage::Mode::close, false);

    float distance = -1.0f, angle = -100.0f, elevation = -100.0f;
    int gestures = 0;

    stage.onMicDistance = [&] (int slot, float cm) { REQUIRE (slot == 1); distance = cm; };
    stage.onMicAimed = [&] (int slot, float h, float v) { REQUIRE (slot == 1); angle = h; elevation = v; };
    stage.onMicGesture = [&] (int, bool begin) { gestures += begin ? 1 : -1; };

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto at = stage.micScreenPosition (1);
    const auto none = juce::ModifierKeys();
    const auto rightButton = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);

    // Held with the left button: one notch of the wheel up brings it a centimetre nearer the cone.
    stage.mouseDown ({ source, at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                       &stage, &stage, now, at, now, 1, false });
    REQUIRE (gestures == 1);

    juce::MouseWheelDetails notch {};
    notch.deltaY = 0.25f;
    stage.mouseWheelMove ({ source, at, none, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, false }, notch);

    REQUIRE_THAT (distance, Catch::Matchers::WithinAbs (settings.mics[1].distanceCm - 1.0f, 1.0e-4));

    stage.mouseUp ({ source, at, none, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, false });
    REQUIRE (gestures == 0);

    // Not held, the wheel moves nothing.
    distance = -1.0f;
    stage.mouseWheelMove ({ source, at, none, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, false }, notch);
    REQUIRE (juce::exactlyEqual (distance, -1.0f));

    // The right button on the microphone aims it like a joystick: right turns it right, up tips it up.
    const auto to = at + juce::Point<float> (20.0f, -10.0f);
    stage.mouseDown ({ source, at, rightButton, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, false });
    stage.mouseDrag ({ source, to, rightButton, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, true });
    stage.mouseUp ({ source, to, rightButton, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &stage, &stage, now, at, now, 1, true });

    REQUIRE (angle > settings.mics[1].angleDegrees);
    REQUIRE (elevation > settings.mics[1].elevationDegrees);
    REQUIRE (gestures == 0);

    // And it did not turn the camera: that is what the right button does away from a microphone.
    REQUIRE (juce::exactlyEqual (stage.getCloseAzimuth(), Scene::isoAzimuthDegrees));
}
