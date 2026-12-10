// PHONICS's own colour accessors, included inside namespace Celine::Theme by
// CelineUI/Theme.h. The roles behind them are declared in PluginThemeRoles.h.
//
// No include guard and no includes of its own: this is a fragment, included at one
// point inside a namespace.

/** Behind everything: the toolbar and the margin round the page. */
inline juce::Colour phWindow() { return colour (Role::phWindow); }

/** The page the two halves sit on. */
inline juce::Colour phPage() { return colour (Role::phPage); }

/** The recessed panes: the room and the builder. */
inline juce::Colour phWell() { return colour (Role::phWell); }

/** A dial's cell, a readout block, a row of the driver table. */
inline juce::Colour phTile() { return colour (Role::phTile); }

/** A button or field that is not selected, and the page's border. */
inline juce::Colour phControl() { return colour (Role::phControl); }

/** A dial's unfilled arc. */
inline juce::Colour phTrack() { return colour (Role::phTrack); }

/** The rule between the two halves. */
inline juce::Colour phRule() { return colour (Role::phRule); }

/** Titles, values, outlines. */
inline juce::Colour phInk() { return colour (Role::phInk); }

/** A value that is secondary, an unselected button's text. */
inline juce::Colour phDim() { return colour (Role::phDim); }

/** A label. */
inline juce::Colour phLabel() { return colour (Role::phLabel); }

/** A label that should be read last: column heads, group prefixes. */
inline juce::Colour phFaint() { return colour (Role::phFaint); }

/** A note to be read last: the line beside each half's title. */
inline juce::Colour phIndex() { return colour (Role::phIndex); }

/** The bar a value field fills up to its value -- from the left, or from zero where the
    range runs either side of it. */
inline juce::Colour phFill() { return colour (Role::phFill); }
