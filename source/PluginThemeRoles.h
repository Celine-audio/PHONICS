#pragma once

#include <CelineUI/Lean/LeanThemeRoles.h>

/*
    PHONICS's themeable colours, added to the house list in CelineUI/ThemeRoles.h: LEAN's greys
    (CelineUI/Lean/LeanThemeRoles.h), listed in the theme editor under PHONICS, and nothing of
    its own beyond them. See CelineUI/ThemeRoles.h for the shape of an entry and for the warning
    about renaming one.
*/
#define CELINE_PLUGIN_THEME_ROLES(X) CELINE_LEAN_THEME_ROLES (X, "PHONICS")

/** LEAN's values for the house's shared roles, so the kit's drawing wears the page's greys. */
#define CELINE_PLUGIN_SHARED_ROLE_VALUES(X) CELINE_LEAN_SHARED_ROLE_VALUES (X)
