#include <ui/CabBuilder.h>
#include <ui/DriverList.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    The driver list edits the cabinet as a whole layout, through the builder's own rule of what
    fits. These hold it to that: what it adds fits, what would not fit is refused, and taking a
    speaker out closes the gap without ever emptying the box.
*/

namespace
{
    /** The add button and each row's remove button, found by what they say. */
    juce::Button* buttonNamed (juce::Component& parent, const juce::String& text, int nth = 0)
    {
        for (auto* child : parent.getChildren())
            if (auto* button = dynamic_cast<juce::Button*> (child))
                if (button->getButtonText() == text || button->getName() == text)
                    if (nth-- == 0)
                        return button;

        return nullptr;
    }
}

TEST_CASE ("The driver list adds a speaker where one fits, and keeps the box legal", "[builder]")
{
    DriverList list;
    // A 1x12's speaker in a box opened out wide and tall: room for more.
    auto layout = Physics::layoutFor (Physics::Preset::lemon);
    layout.widthM = Physics::maxWidthM;
    layout.heightM = 0.8f;

    Physics::CabinetLayout edited;
    int edits = 0;
    list.onLayout = [&] (const Physics::CabinetLayout& next) { edited = next; ++edits; };
    list.setState (layout, 0, 0, -1);

    auto* add = buttonNamed (list, "+ ADD SPEAKER");
    REQUIRE (add != nullptr);
    REQUIRE (add->isEnabled());

    add->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    REQUIRE (edits == 1);
    REQUIRE (edited.count == layout.count + 1);

    const auto& added = edited.drivers[(size_t) edited.count - 1];
    REQUIRE (CabBuilder::fits (edited, added.size, added.x, added.y, edited.count - 1));

    // A full 8x10 has no room left, so the button says so by being off.
    list.setState (Physics::layoutFor (Physics::Preset::usSv810), 0, 0, -1);
    REQUIRE_FALSE (add->isEnabled());
}

TEST_CASE ("The driver list takes a speaker out, and never the last one", "[builder]")
{
    DriverList list;
    auto layout = Physics::layoutFor (Physics::Preset::usTrad);   // a 4x12

    Physics::CabinetLayout edited;
    int edits = 0;
    list.onLayout = [&] (const Physics::CabinetLayout& next) { edited = next; ++edits; };
    list.setState (layout, 0, 0, -1);

    // The second row's remove button: the rest close up under it.
    auto* remove = buttonNamed (list, "Remove speaker", 1);
    REQUIRE (remove != nullptr);
    remove->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    REQUIRE (edits == 1);
    REQUIRE (edited.count == 3);
    REQUIRE (juce::exactlyEqual (edited.drivers[1].x, layout.drivers[2].x));
    REQUIRE (juce::exactlyEqual (edited.drivers[1].y, layout.drivers[2].y));

    // One speaker left: its remove button does nothing.
    auto single = Physics::layoutFor (Physics::Preset::lemon);
    list.setState (single, 0, 0, -1);
    edits = 0;

    buttonNamed (list, "Remove speaker", 0)->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    REQUIRE (edits == 0);
}
