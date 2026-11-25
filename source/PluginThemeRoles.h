#pragma once

/*
    PHONICS's own themeable colours, added to the house list in CelineUI/ThemeRoles.h.

    The page is drawn in neutral greys with the house accent kept for what is selected
    and what is being touched -- a scale of greys from the window's ground up to the ink,
    each named for what it is used for rather than for how light it is. See
    CelineUI/ThemeRoles.h for the shape of an entry and for the warning about renaming one.
*/
#define CELINE_PLUGIN_THEME_ROLES(X)                                                    \
    X (phWindow,  "Window",            "PHONICS", 0xff0f0f0f)                          \
    X (phPage,    "Page",              "PHONICS", 0xff171717)                          \
    X (phWell,    "Well",              "PHONICS", 0xff111111)                          \
    X (phTile,    "Tile",              "PHONICS", 0xff1f1f1f)                          \
    X (phControl, "Control",           "PHONICS", 0xff262626)                          \
    X (phTrack,   "Track",             "PHONICS", 0xff333333)                          \
    X (phRule,    "Rule",              "PHONICS", 0xff2e2e2e)                          \
    X (phInk,     "Ink",               "PHONICS", 0xfff5f5f5)                          \
    X (phDim,     "Value, secondary",  "PHONICS", 0xffa3a3a3)                          \
    X (phLabel,   "Label",             "PHONICS", 0xff737373)                          \
    X (phFaint,   "Label, faint",      "PHONICS", 0xff525252)                          \
    X (phIndex,   "Section note",      "PHONICS", 0xff4a4a4a)
