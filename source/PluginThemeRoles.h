#pragma once

/*
    PHONICS's own themeable colours, added to the house list in CelineUI/ThemeRoles.h.

    The page is drawn in neutral greys with the house accent kept for what is selected
    and what is being touched -- a scale of greys from the window's ground up to the ink,
    each named for what it is used for rather than for how light it is. The one colour
    among them is the value fill: the bar a number box fills up to its value, as Ableton's
    do, so a field says how far along it is before it is read. AURA carries the same role
    under the same name, so a theme saved in either moves it in both. See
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
    X (phIndex,   "Section note",      "PHONICS", 0xff4a4a4a)                          \
    X (phFill,    "Value fill",        "PHONICS", 0xff3a5366)

/** PHONICS's own values for the house's shared roles, so the kit's windows -- About, the
    theme editor -- and every popup and field wear the page's greys rather than the house
    aubergine. PHONICS has an identity of its own by the decision of the person who makes
    these plugins; see PluginHouseOverrides.h for the rest of it. The accent is kept. */
#define CELINE_PLUGIN_SHARED_ROLE_VALUES(X)                                             \
    X (consoleBackground, 0xff171717)  /* phPage: the ground behind everything    */    \
    X (background,        0xff111111)  /* phWell: the recessed panes             */    \
    X (line,              0xff2e2e2e)  /* phRule: the one rule on the page       */    \
    X (headerBackground,  0xff0f0f0f)  /* phWindow: the band behind the toolbar  */    \
    X (headerText,        0xfff5f5f5)  /* phInk                                  */    \
    X (graphText,         0xffa3a3a3)  /* phDim                                  */    \
    X (grid,              0xff333333)  /* phTrack                                */    \
    X (button,            0xff262626)  /* phControl: what a button is filled with */   \
    X (field,             0xff111111)  /* phWell                                 */    \
    X (surface,           0xff262626)  /* phControl                              */    \
    X (surfaceBright,     0xff333333)  /* phTrack: hover and selection           */    \
    X (track,             0xff333333)  /* phTrack                                */    \
    X (handle,            0xfff5f5f5)  /* phInk                                  */    \
    X (text,              0xfff5f5f5)  /* phInk                                  */    \
    X (textDim,           0xffa3a3a3)  /* phDim                                  */    \
    X (comment,           0xff737373)  /* phLabel                                */    \
    X (textDisabled,      0xff525252)  /* phFaint                                */    \
    X (chrome,            0xff1f1f1f)  /* phTile: the popup and window panel     */

