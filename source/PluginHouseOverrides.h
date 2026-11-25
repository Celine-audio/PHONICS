#pragma once

/*
    PHONICS's own identity beyond its colours: the faces and the corner radius the kit
    draws its own windows with (see CelineUI/HouseOverrides.h). The colours are in
    PluginThemeRoles.h, as CELINE_PLUGIN_SHARED_ROLE_VALUES.

    The other Céline plugins share one look: aubergine chrome, a violet accent, rounded
    controls and Jura. PHONICS is the one that is not part of that family, by the
    decision of the person who makes them. It is a physical model, the page is drawn in
    neutral greys, its controls are square, and its labels are Inter. Those choices are
    made here, once, so that the kit's windows -- About and the theme editor -- and every
    popup, field and tooltip read as the same plugin as the page they belong to.

    The accent is kept. It is the one house colour PHONICS uses, and only for what is
    selected or being touched, which is the same rule the house draws it by.
*/

/** Square everywhere. Every rounded path in the kit reads this, so a button, a field, a
    popup and a window's panel are all square without any of them being touched. */
#define CELINE_PLUGIN_CORNER_RADIUS 0.0f

/** Inter, in the two weights the page uses. The kit's "light" is the label face (Inter
    Bold, so it reads at small sizes on a dark ground) and its "bold" is the heavier one
    the page reserves for titles. The logo face is the heavier one too: a name set in the
    same face as the page's titles is the same mark as the page's titles. */
#define CELINE_PLUGIN_FONT_LIGHT "Inter-Bold.ttf"
#define CELINE_PLUGIN_FONT_BOLD  "Inter-ExtraBold.ttf"
#define CELINE_PLUGIN_FONT_LOGO  "Inter-ExtraBold.ttf"
