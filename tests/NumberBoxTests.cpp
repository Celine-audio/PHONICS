#include "helpers/test_helpers.h"

#include <ui/Controls.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace
{
    // Opens the box for typing, types, and ends it with Return or Escape.
    void typeInto (Ui::NumberBox& box, const juce::String& text, bool keep = true)
    {
        box.beginTyping();
        REQUIRE (box.isTyping());

        auto* editor = dynamic_cast<juce::TextEditor*> (box.getChildComponent (0));
        REQUIRE (editor != nullptr);

        editor->setText (text, false);

        if (keep)
            editor->onReturnKey();
        else
            editor->onEscapeKey();

        CHECK_FALSE (box.isTyping());
    }
}

TEST_CASE ("A number box takes a typed value", "[ui][numberbox]")
{
    Ui::NumberBox drive;
    drive.setRange (-18.0f, 18.0f, 0.0f, 1, "DB");
    drive.setValue (0.0f);
    drive.setBounds (0, 0, 120, 20);

    float last = 0.0f;
    int changes = 0, gestures = 0, openGestures = 0;
    drive.onChange = [&] (float v) { last = v; ++changes; };
    drive.onGesture = [&] (bool begin)
    {
        openGestures += begin ? 1 : -1;
        gestures += begin ? 1 : 0;
    };

    SECTION ("unit or not, and as one gesture")
    {
        typeInto (drive, "-4.5");
        CHECK (last == Catch::Approx (-4.5f));

        typeInto (drive, "+3 dB");
        CHECK (last == Catch::Approx (3.0f));

        typeInto (drive, "7DB");
        CHECK (last == Catch::Approx (7.0f));

        CHECK (gestures == 3);
        CHECK (openGestures == 0);
    }

    SECTION ("rounded to the decimals shown and clamped to the range")
    {
        typeInto (drive, "2.345");
        CHECK (last == Catch::Approx (2.3f));

        typeInto (drive, "500");
        CHECK (last == Catch::Approx (18.0f));

        typeInto (drive, "-500");
        CHECK (last == Catch::Approx (-18.0f));
    }

    SECTION ("and left alone by Escape or by text that is not a value")
    {
        typeInto (drive, "-8", false);
        typeInto (drive, "loud");
        typeInto (drive, "");

        CHECK (changes == 0);
        CHECK (gestures == 0);
    }

    SECTION ("opened with the bare number, and closed when it is hidden")
    {
        drive.setVisible (true);
        drive.setValue (-6.0f);
        drive.beginTyping();

        auto* editor = dynamic_cast<juce::TextEditor*> (drive.getChildComponent (0));
        REQUIRE (editor != nullptr);
        CHECK (editor->getText() == "-6.0");

        drive.setVisible (false);
        CHECK_FALSE (drive.isTyping());
        CHECK (changes == 0);
    }

    // The editors are deleted on the message loop once their own handlers have unwound.
    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
}
