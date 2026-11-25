# CLAUDE.md

Guidance for Claude Code working in this repository.

## What this is

**PHONICS** — a speaker, a microphone and a room, run as a physical model; built on
Céline Audio's house plugin template (derived from [Pamplejuce](https://github.com/sudara/pamplejuce)),
carrying the house look, About window, licensing and CI.

It began as the second tab of GALLERY, the house's four-slot impulse-response loader, and
was split out into a plugin of its own with a fresh history. GALLERY's source is not
vendored here, so where the code cites it it is stating a house decision, not pointing at
something to go and read. The same goes for SPACE and AURA, the other two siblings.

**There is no impulse response anywhere in this plugin and no captured curve**, which is
the one property worth protecting: the moment a measurement is pasted into this path it
becomes a profiler with extra steps, and the reason to have it is gone.

**Where a *place or size* and the house disagree, the house wins.** The toolbar is the
kit's 45px band, the horizontal sliders are AURA's dimensions, and the output trim sits in
AURA's column on the right. These plugins are used one after the other on the same signal;
a control that is the same control should not be in a different place, or a different
size, in each.

**The look is PHONICS's own, not the house's** — the user's decision. Neutral greys,
square corners, Inter labels, JetBrains Mono numbers, the accent only for what is selected
or being touched, and that look reaches the kit's own windows (About, Theme), every popup,
field and tooltip. It is carried by three things: PHONICS's values for the kit's shared
colour roles (`CELINE_PLUGIN_SHARED_ROLE_VALUES` in `source/PluginThemeRoles.h`), its
faces and corner radius (`source/PluginHouseOverrides.h`, read by the kit's
`HouseOverrides.h`), and `source/ui/PluginLookAndFeel`.

`RESEARCH.md` is the bibliography the model was built from — loudspeaker physics,
microphone emulation, room reflections. Read the relevant part before changing a formula.

## Build commands

CLion's default directories are used so CLI and IDE builds share one cache.

```bash
cmake -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

```bash
cmake --build cmake-build-debug
```

```bash
./cmake-build-debug/Tests
```

```bash
./cmake-build-release/Benchmarks
```

**Until the kit's identity hook is committed and `modules/CelineUI` is pinned to it,
build against the shared checkout:** `cmake -B cmake-build-ui -G Ninja
-DCMAKE_BUILD_TYPE=Debug -DCELINE_UI_DIR="../CelineUI"`. Against the old pin PHONICS still
compiles, but wears the house colours and Jura in the kit's windows.

Release builds go in `cmake-build-release`. `ctest --test-dir cmake-build-debug`
runs tests and benchmarks together.

The command line needs `ninja` on `PATH` (`brew install ninja`). The cache may name
CLion's bundled copy, but JUCE configures the VST3 manifest helper as a separate CMake
run that only finds Ninja on `PATH`, so without it that step fails from a plain terminal.

**A Debug build also makes a Standalone app**, for working on the interface without a
host: `cmake-build-debug/PHONICS_artefacts/Debug/Standalone/PHONICS.app`. It is a
development tool and never ships -- `PHONICS_STANDALONE` defaults on for Debug and off
for every other build type, CI's Release included. Pass `-DPHONICS_STANDALONE=ON/OFF`
to override; the option is cached, so a build folder keeps the answer it was first given.

## Where code goes

| | |
|---|---|
| The modelled cabinet, mic and room | `source/dsp/PhysicalCabinet` — the conductor: settings, the walk to them, the fade, the cone taps |
| One speaker size's coil, cone, box and port | `source/dsp/Motor` |
| The box's walls ringing | `source/dsp/CabinetWalls` |
| The capsule's filters and body diffraction | `source/dsp/Capsule` |
| Early reflections and the diffuse tail | `source/dsp/Room` |
| What the controls decide, as one value | `source/dsp/CabinetSettings.h` — and which changes are structural |
| Filters, delay reads, shared arithmetic | `source/dsp/Biquad`, `source/dsp/DelayRead.h`, `source/dsp/DspMath.h` |
| What that chain is made of | `source/physics/` — one header per subject; `Physics.h` includes them all |
| Parameters | `source/Parameters.h` (ID) and `source/Parameters.cpp` (declaration) — **both**, they are separate lists |
| The plugin around the model | `source/PluginProcessor` — wiring, the mic snap, state |
| Parameters read as model settings | `source/plugin/ModelControls` |
| The built cabinet between threads, and in a session | `source/plugin/SharedLayout.h`, `source/plugin/LayoutState` |
| Bypass | `source/plugin/BypassCrossfade` |
| A cabinet as data | `Physics::CabinetLayout` in `physics/CabinetLayout.h`; `layoutFor` turns a preset into one, `constrain` holds one to the builder's rules |
| The page | `source/ui/PhysicsPanel` — mic and room on the left, the cabinet on the right |
| The four close-mic slots: on/off, model chooser, level, polarity | `source/ui/MicStrip` |
| CLOSE view: the baffle, the mics dragged over it, the side profile | `source/ui/CloseView` |
| ROOM view: the room, the cabinet dragged and turned, the animation | `source/ui/RoomView` |
| PHONICS's look for menus, fields, buttons and the kit's windows | `source/ui/PluginLookAndFeel`, `source/PluginHouseOverrides.h` |
| The cab builder | `source/ui/CabBuilder` |
| Small controls, fonts | `source/ui/Controls`, `source/ui/Style` |
| The window | `source/PluginEditor` — toolbar and a canvas scaled as a whole; layout and wiring only |
| This plugin's own colours | `source/PluginThemeRoles.h` (the roles) and `source/PluginTheme.h` (the accessors) |
| Product facts | `source/ProductInfo.h` — tagline, repo URL, copyright |

## Structure

- `source/` — processor, editor, parameters, product facts, theme fragments. The kit
  includes `ProductInfo.h`, `PluginThemeRoles.h`, `PluginTheme.h` and
  `ui/PluginLookAndFeel.h` by those paths, so they stay where they are.
- `source/physics/` — the measured world, as constexpr tables and pure functions:
  `Constants.h`, `Drivers.h`, `Materials.h`, `Microphones.h`, `Cabinets.h` (the presets),
  `CabinetLayout.h` (a cabinet as data), `Rooms.h`, `Alignment.h`. No state, no audio.
- `source/dsp/` — the model. `PhysicalCabinet` owns time (settings, settling, the fade)
  and the per-cone taps; `Motor`, `CabinetWalls`, `Capsule` and `Room` are the parts of
  the chain; `Biquad`, `DelayRead.h` and `DspMath.h` are what they are built from. Every
  part has `build` (coefficients, from settings), `reset` (state only) and `snap` (land
  on the targets after a rebuild at silence).
- `source/plugin/` — what the processor is made of: `ModelControls`, `SharedLayout`,
  `LayoutState`, `BypassCrossfade`.
- `source/ui/` — `PhysicsPanel` (the page), `RoomView`, `CabBuilder`, `Controls`, `Style`,
  and `PluginLookAndFeel`, the seam the house kit is extended through (the kit itself is in
  `modules/CelineUI`; see "The house kit")
- `tests/` — Catch2. `tests/dsp/` for the model on its own; the rest for the plugin as a
  host sees it; `benchmarks/` — Catch2 benchmarks
- `assets/` — embedded as BinaryData by `cmake/Assets.cmake`, everything in the folder
- `JUCE/`, `cmake/`, `modules/clap-juce-extensions`, `modules/CelineUI` — submodules

`SharedCode` is an INTERFACE library linking the source into both the plugin and the
test targets, which is what keeps them from violating the ODR.

## Bypass

**The host's bypass is the plugin's own** (`PluginProcessor::getBypassParameter`).
Without it the host makes a second bypass, which neither moves the toolbar button nor
fades — two switches that could disagree about whether the plugin is on.

It is a 30 ms crossfade between the finished output and a copy of the input, AURA's
figure, and **the model keeps running while bypassed**. That costs a bypassed plugin what
a running one costs, and it looks like something to optimise; it is not. A model not fed
while bypassed keeps the room it had when bypass was pressed and plays it on the way back.
The trim is taken away with the signal it is part of rather than ramped to unity.

## The model

An impulse response is a photograph: somebody put a microphone in front of a cabinet, and what
came back is what you hear, for ever. This plugin is the instrument instead. Its
input is the voltage a power amplifier puts across a voice coil, and everything after
that is solved — cone, box, port, microphone, room — so moving the microphone half a
centimetre is a different sound rather than the same file with a filter on it. **There
is no impulse response anywhere in it and no captured curve**, which is the one property
worth protecting: the moment a measurement is pasted into this path it becomes a
profiler with extra steps, and the reason to have it is gone.

### The chain, once

`source/dsp/PhysicalCabinet.cpp`, in the order the samples go through it:

1. **The coil's circuit** — `Le` and `Re` against the back-EMF the moving coil
   generates, so impedance rises with frequency and the drive the cone sees depends on
   how fast it is already moving.
2. **The mechanical system** — force `Bl·i` against moving mass, suspension compliance and
   the air in the box. **`Bl(x)` and `Kms(x)` are curves rather than numbers**
   (`physics/Drivers.h`), which is what makes a loud low note compress and a quiet one not:
   the coil leaves the gap and the suspension stiffens as the cone travels.
3. **Cone acceleration**, which is what radiates pressure: `p = ρ0·Sd·a / 2πr`. Velocity
   and displacement are integrated out of it for the excursion meter and the stiffness
   curve, and nothing else needs them.
4. **The box**, vented or sealed. A port is a Helmholtz resonator with its own tuning and
   its own losses; on the 1x15, the 2x15 and the 10s it is most of what the low end
   *is*.
5. **Five cone breakup modes** as high-Q resonances on top of the piston — a cone is not
   rigid, and without them every cabinet has the same upper midrange.
6. **The box's walls**, ringing. The chamber's pressure pushes on the baffle and on the
   side, and each wall is a plate with its own fundamental — the clamped-plate formula in
   `MaterialSpec::firstModeHz`, from the material's E, density and thickness against this
   cabinet's own dimensions. `CabinetWalls::build` turns that into a band-pass per wall and
   sets their level from the box's compliance rather than by ear, so a 4x12
   in birch rings at 375 Hz and the same 4x12 in MDF rings lower and quieter. A back that
   is off is a **resistance across the compliance** (the cone stops being loaded) plus a
   **rear path**: the cone's own pressure, read from the ring a millisecond and a half
   later, low-passed, inverted and scaled by how open the hole is. Close-miked that is a
   decibel or two, which is what it is in a room too.
7. **Per driver**: `1/r`, the capsule's polar response at that angle, a delay of `r/c`,
   and a low-pass set by how far off-axis the cone is being heard (a 12" is directional
   at 4 kHz and the cone next to the microphone is not on its axis).
8. **The capsule**: proximity rise, the pattern's own low cut, diaphragm resonance, the
   top-end roll-off and the body's diffraction, as a short FIR normalised to unity at DC
   so a microphone changes the sound and not the level.
9. **The room**, below.

**All the cones of one size are the same driver driven by the same voltage**, so they
have the same motion and differ only in where they are. Each size present is therefore
integrated **once** (`Motor`, one per size, each with its own ring) and
every cone of that size is a fractional read, a gain and a filter on its ring. That is
the decision the CPU figure rests on, and it is why a 4x12 is not four times a 1x12. A
built cabinet that mixes sizes runs a motor per size; one of a single size costs exactly
what it always did.

The chamber is shared, so every cone sees the box divided by the **total** number of
cones, whatever their sizes; the walls hear the motors' box pressures weighted by their
cone counts, and so does the open back. The output is normalised against the size with
the most cones (`referenceMotor`, the twelve on a tie).

### What the page draws

Two halves, because miking and building are separate jobs: **MIC & ROOM** on the left,
**CABINET** on the right. No section letters or step numbers: the titles are the names. The window is a canvas of the design's own size, 1500 by
667, scaled as a whole (`PluginEditor::resized`), so every position in `source/ui` is a
pixel of the design and nothing re-lays itself out.

The left half has **two views**, switched by CLOSE | ROOM beside its title and moved
between with a 0.3 s zoom (`PhysicsPanel::setMode`; both views draw through
`Ui::PresentationScope`, clipped to the pane). The mode is page state, not a parameter.

- **CLOSE** (`CloseView`) is the baffle, large, cones at their positions, with every
  close mic that is on as a numbered capsule dragged over it; beside it a side profile
  shows each mic at its distance and angle, and the selected mic's readouts.
- **ROOM** (`RoomView`) is the room in isometric, fitted to its own eight corners. The
  cabinet stands where `Physics::placeCabinet` puts it, turned by its yaw; it is dragged
  across the floor (through `Physics::placementAt`, the inverse) and turned by the round
  handle on its axis. The room mic is drawn at `Room::roomMicrophonePosition`, the
  function the model itself places it with, so the picture cannot disagree with the
  sound. Close mics are drawn but not editable here. While this view is showing, a
  `VBlankAttachment` animates wavefronts leaving the cabinet's front and pulses along the
  six first-order reflection paths; it is released whenever the view is hidden.

Above both, `MicStrip` holds the four close-mic slots; clicking one selects it, and the
dials under the pane follow the mode — in CLOSE they edit the selected mic, in ROOM the
room and the cabinet's place in it.

The look is the plugin's own (`PluginThemeRoles.h`): neutral greys, square corners, the
house accent only for what is selected or being touched, Inter (embedded, `assets/inter`)
for labels and the kit's JetBrains Mono for every number.

**The names are families, not badges** (`MicSpec::name` next to `inspiredBy`): *Dynamic 1
· SM57*. Each slot's chooser is a menu grouped DYNAMIC, RIBBON, CONDENSER (from
`MicSpec::kind`); the speaker picker says which
speaker each model's numbers were taken from.

### The cab builder

A cabinet the model runs is a `Physics::CabinetLayout`: a box (width, height, depth, the
air in it, port tuning, grille, how open the back is, a level trim) and up to eight
speakers, each a size (8", 10", 12", 15") at a position on the baffle. **Every preset is
a layout** — `layoutFor` converts one exactly, so a preset and the same box built by hand
are the same model, and a test holds them to bit-identical output.

`physCustom` chooses between the preset `physCabinet` names and the built one. The built
one is not a parameter — eight positions and a size each is nothing a host can automate —
it lives in the processor (`setCustomLayout`, which `Physics::constrain`s it to the builder's
limits), reaches the audio thread through a spin lock the audio thread only ever
*tries* (a failed try keeps last block's copy), and is written into the session as a
`CABINET` child by `getStateInformation` (`LayoutState`), into the copy rather than the live tree. A
session without one opens with the builder on its preset.

Editing a preset makes it yours: the first edit calls `startCustomFromPreset`, then the
edit lands on the box you were looking at. CUSTOM brings back a cabinet you built, or
starts from the preset if the builder holds nothing of your own. A changed dimension
replaces the preset's measured volume with `internalLitres` of the new box (18 mm walls).

Which speaker a size is: the twelve takes `physSpeaker` (six models); the 8", 10" and 15"
have one model each. **The 8" is placeholder figures** (`Physics::guitar8`), typical of an
8" guitar speaker and flagged as such in the table — replace them with a measured
driver's before anybody relies on its tone.

**ENCLOSURE is shown and locked.** A port you build yourself and a slanted front are not
in the model; the row says what the box is (a ported preset reads PORTED) and that those
are the choices coming. The model stays honest: nothing on the page changes the sound
unless the model has it.

### The room is a room microphone

Nobody close-mics a room, so the room is not fed from the close microphone's position: it
is a **second microphone 1.2 to 2.5 metres out**, tied to the room-size control, and its
share is the ROOM knob. It stands on the **cabinet's axis**, in front of it however the
cabinet is turned, kept 0.3 m inside the walls, and it hears the primary close mic's
capsule (mic 1), before that mic's own level and polarity. What it hears is

- **image-source early reflections** — up to 24 taps inside 120 ms, each with the wall's
  absorption, the extra path length, the room microphone's polar response at that angle
  (so a cardioid in a corner is not an omni in a corner), and the **cabinet's own
  directivity**: the direction each ray left the cabinet in is folded back from its image,
  and a ray that left towards the back is a third quieter and duller. That is what turning
  the cabinet to a wall changes. Note the room mic is on the axis: turn the cabinet to a
  near wall and that wall's reflection reaches a cardioid room mic from behind; then
- **a diffuse tail** — eight delay lines in a Hadamard feedback matrix, line lengths
  mutually prime and ramped rather than jumped when the size changes, damping that takes
  the top off as the tail decays, and a DC blocker so the feedback cannot walk. Its
  reverberation time is Sabine's, from the room's volume and the absorption the damping
  control implies, which is what makes the readout in the panel the truth rather than a
  label.

**Where the cabinet stands** is `physCabX`, `physCabY` (fractions of the free floor, so
it stays inside any room size, 0.15 m off every wall) and `physCabAngle` (−90° to 90°),
all continuous. Corner, Wall and Free are presets that set those three
(`PluginProcessor::applyPlacementPreset`); `physRoomPlacement` survives only as the
preset's index, and a session saved before placement existed takes its position from it
(`setStateInformation`).

SPACE was considered as a placeholder here and deliberately not used. It is an IR reverb:
putting it in this path would have put a captured room inside the one plugin whose entire
claim is that nothing is captured. A feedback network costs a fraction of a convolution
and is a room rather than a recording of one.

### Level, and why the microphone does not change it

The model is scaled so **0 dBFS at 1 kHz comes out at about −11 dBFS at 7 cm**, and the
preamp's gain is then compensated by `1 / (0.05 · Σ |polar| / r)` — the same law the model
itself uses for the direct sound. Without it, moving the microphone from 7 cm to 22 cm
would simply be ten decibels quieter and every comparison made with the control would be
a comparison of loudness. With it, distance is a tone control, which is what it is on a
real cabinet. A per-cabinet `levelTrimDb` (measured, in `physics/Cabinets.h`) sits on top, so
switching from a 1x12 to a 4x12 is not a jump.

**Distance is measured from the cone, not from the cloth** (`ParamID::physDistance`,
3–32 cm, default 7). The readout says what a tape measure would say; the engine subtracts
`CabinetSpec::grilleDepthM` where it needs the air between the baffle and the capsule,
and uses the full distance for the proximity effect, because the proximity effect is a
property of the gap between the cone and the capsule rather than of the gap between the
cloth and the capsule.

### Changing the model, and the plugin around it

**There is no dry fallback.** If the model is somehow silent the output is silent, and a
block longer than the host promised comes out silent rather than as the input: a model
that quietly substituted the input would be lying about what it is.

**A different cabinet, capsule, speaker, material, back or placement is a different
model**, not a different number in this one: `PhysicalCabinet::setSettings` fades the
output to silence over 10 ms, rebuilds and resets at the bottom, and fades back. A change
taken back before the fade lands turns the fade round instead of finishing it. Everything
else — distance, position, angle, drive, the room's size, damping and mix — is walked to
32 samples at a time (`settle`) and never stepped.

**Non-finite input is refused at the door** (`PhysicalCabinet::process`). The model is
feedback from end to end, so one NaN let in would be every sample out for good.

### Several close microphones

Up to four (`CabinetSettings::maxMics`). Mic 1 is the primary: always on, the room hears
it, and its parameters are the original single-mic IDs so old sessions load. Mics 2–4 add
an on switch; every mic has model, distance, X, Y, angle, level and polarity
(`ParamID::mic[slot]`). Each mic is a `CloseMic` in the engine — its own cone taps, rear
path, walls read and capsule — over the **shared** motors, box and room, so a mic costs
its taps and capsule, not another cabinet. A mic that is off and has faded out is not run
at all. Changing the model of a mic that is on is structural (the whole model fades);
everything else is walked. With only mic 1 on, the output is bit-identical to the
single-mic model, which keeps mic 1's output expression shape exactly (see "The hot loop").

**Changing cabinet snaps the microphones back onto the cones** — mic *n* onto cone
*n* mod the cone count (`PluginProcessor::timerCallback`, message thread, once per
change and never on the first tick, which is what keeps a restored session from having its
microphones moved). Switching between a preset and the built cabinet counts as a change.
Inside the builder, moving a speaker that a mic which is on is over moves that mic with it
(`setCustomLayout`). The offsets are
centimetres from the baffle's centre, and a 1x12's centre is not a 4x12's — without the
snap, changing cabinet would leave the capsule pointed at a join between two cones.
`setStateInformation` raises `cabinetRestored`, so a host that restores a session after
the first tick does not have the restored cabinet read as somebody choosing one.

The offset parameters reach ±40 cm across and ±60 cm up, the widest and the tallest
baffles in the table. The 8x10's outer cones are at ±47 cm; a range that stopped short of
them left two cones out of reach and made the snap land somewhere that is not a cone.

### What it costs

Measured on the release build, 48 kHz, 512-sample blocks, from
`./cmake-build-release/Benchmarks`, after the motor became one per speaker size:

| | mean | share of one core |
|---|---|---|
| 1x12 | 173 µs | 1.6% |
| 4x12 | 193 µs | 1.8% |
| 6x10 | 207 µs | 1.9% |
| 8x10 | 223 µs | 2.1% |

A later session (2026-11-25, its own neighbours only) measured one mic on a 4x12 at about
73 µs and four mics at about 140 µs: each extra close mic costs roughly a third of the
whole one-mic model.

An earlier session, while this was still a tab of GALLERY, measured its four convolved
cabinets at 501 µs against 166 µs for the 1x12, so the model is
**about three times cheaper than the convolution it replaces** — the opposite of what one
expects from a physical model, and entirely down to integrating the motor once. Nearly all
of the remaining cost is the per-sample chain — the coil, the five breakup modes, the
capsule's filters and the room — not the cones.

**These are one session's numbers, and that is the only way they mean anything.** The
clock state moves absolute timings on this machine by more than a factor of two between
sessions, so a change is worth comparing against a re-run of its own neighbours, never
against the numbers in this table.

**Interpolation is a quarter of the model's cost**, and it is the price of the knobs not
clicking: every tap reads its delay line between two samples and ramps its gain, delay
and filter towards the value the controls ask for. Twenty-four four-point Lagrange reads
a sample, one per early reflection, were more than half of the whole model; the room's
taps now read linearly (`Dsp::readLinear`), which is continuous but duller, and a
reflection is already dull. The cone taps, where the top octave is the point, keep the
four-point read. That traded 219 µs for 166 µs on a 1x12.

Re-run those numbers after touching anything in `PhysicalCabinet::process`. There is
an allocation case for the model in `tests/RealtimeTests.cpp` (zero allocations, with the
controls being moved) and a state round trip in `tests/PluginBasics.cpp`; the sound itself
is pinned by `tests/dsp/PhysicalCabinetTests.cpp`, its geometry and bookkeeping — the
port's polarity, every cone in the sum, the room following its size control, the image
lattice, the alignment readout — by `tests/dsp/PhysicalGeometryTests.cpp`, and the page by
`tests/PhysicsPageTests.cpp`.

**The cabinets' `levelTrimDb` are measurements, not settings.** "Every cabinet comes out
at the same level" plays pink noise through each with the capsule on its first cone and
prints every cabinet's offset from the 4x12. A change to the model that moves a cabinet's
level moves its trim: subtract the printed offset and round to a tenth.

### What is not modelled

Acoustic coupling between cones sharing a box, the baffle step, the power amplifier's
saturation, a port you build yourself, and a slanted front. Each is real; each is a study of its own; leaving them out is a decision
rather than an oversight, and it is written down here so the next person does not think
they were forgotten. (The cabinet's own wood resonances were in this list until the panels were
added; the two walls are modelled now, the rest of the box is not.)

## Theming

Every colour is editable at runtime, from **Theme…** in the settings menu, and a theme
can be written to and read from a `.celthm` file to be shared.

The shape of it, in four files:

- **`CelineUI/ThemeRoles.h`** — the list, as an X-macro. One entry carries four things that
  have to agree: the identifier the code uses, the label the editor shows, the group it
  is edited under, and the value the design ships with. The enum, the info table, the
  file's keys and the editor's rows are all generated from it. A plugin's own colours go
  in **`source/PluginThemeRoles.h`** and its accessors in **`PluginTheme.h`**, which
  `Theme.h` includes inside the namespace so a plugin's colour reads exactly like
  `Theme::chrome()`. PHONICS's are the `ph*` greys the page is drawn in, and the same file
  gives PHONICS's own shipped values for the kit's shared roles
  (`CELINE_PLUGIN_SHARED_ROLE_VALUES`), which is how the kit's windows wear its look.
- **`CelineUI/ThemePalette.h/.cpp`** — the colours in force, the `.celthm` reader and writer,
  and a `ChangeBroadcaster` so a change reaches every open window. One per process, in a
  function-local static: a palette at namespace scope could be read by a look and feel
  constructed before it.
- **`CelineUI/Theme.h`** — the accessors, each a lookup, each documented with what it is *for*.
- **`CelineUI/ThemePanel.h/.cpp`** — the editor. Live: a colour changed there reaches the
  window behind it on the next repaint, so there is no Apply to forget.

**Renaming a role breaks every theme anybody has saved**, because the identifier is the
key in the file. Adding one is free — an unknown key is ignored and a missing one keeps
its shipped value, which is what lets a theme written by a plugin with more colours than
this one still load.

**Each plugin keeps its own theme**, in `<PRODUCT_NAME>.celthm` under the company
folder — one file per plugin, so every instance of it on the machine wears the same
colours whatever host or format it is loaded as. A cab loader and a circuit designer are
not obliged to look alike.

They stay cross-compatible: a theme exported from one loads into another, and the
ignore-unknown-keys rule is what makes that work — the colours the other plugin does not
have are skipped, and the ones it has that the file omits keep their shipped values.

**Editing a colour writes nothing.** It changes what is on screen and marks the palette
unsaved; `Palette::store()` is the only thing that touches the file, and the theme
editor's **Save** button is the only thing that calls it. A colour picker sends a change
per mouse move, so anything automatic here is a file per mouse move.

**A plugin format is its own loaded module, with its own copy of everything static**, so
the VST3 and the AU open in one session are two palettes that never meet. They are
brought into step by `Palette::refreshFromDisk()`, called when a window opens and when
the theme editor opens — the two moments it can matter. Nothing polls, and nothing runs
in the background. Unsaved colours are left alone, so opening a second window cannot
take away what you are in the middle of choosing.

Two things a theme change has to do, and both are easy to leave out:
`PluginLookAndFeel::applyPalette()` re-reads everything JUCE is *told* rather than asks
for, and `sendLookAndFeelChange()` gives every child a chance to do the same. The window
does both in its `changeListenerCallback`.

## The house kit

The shared interface — the theming engine and its editor, `LookAndFeelBase`, `Fonts`,
`EmbeddedAssets`, `IconButton`, `AboutPanel`, `ParameterControl` — is not in this
repository. It is **CelineUI** (github.com/Celine-audio/CelineUI), a submodule at
`modules/CelineUI` shared by AURA, GALLERY, PHONICS and Céline, and it is included by repository:
`#include <CelineUI/Theme.h>`. Its README lists what each plugin has to provide —
`source/ProductInfo.h`, `source/PluginThemeRoles.h`, `source/PluginTheme.h`,
`source/ui/PluginLookAndFeel.h`, and the fonts and marks in `assets/` — and the rules
the kit relies on.

- **Don't edit the kit inside `modules/CelineUI`.** A submodule checks out a commit,
  not a branch, and a change made there belongs to another repository. Edit the
  shared checkout beside the plugins (`../CelineUI`) and build against it with
  `-DCELINE_UI_DIR=../CelineUI`; a kit change is a change to every plugin, so try it
  in all of them before committing it.
- **Commit the kit first, then move this plugin's submodule to that commit.** CI builds
  exactly the commit pinned here, and a pin to a kit commit that isn't pushed breaks
  every CI run and every fresh clone. `git config push.recurseSubmodules check`
  refuses that push.
- The kit's own tests, `ThemeTests` and `ThemeReachTests`, live in CelineUI and run in
  this plugin's suite; `CMakeLists.txt` adds them.

## House conventions

**Assets are looked up by filename, never by the BinaryData identifier.** JUCE derives
those identifiers by *stripping* characters rather than replacing them, so
`arrow-pointer-solid-full.svg` becomes `arrowpointersolidfull_svg`. Getting it wrong is
silent — the lookup returns null and nothing draws. Use `Celine::Assets::drawable("name.svg")`.
An asset that may legitimately be absent passes `IfMissing::returnNull`, or it will
assert on every launch in Debug.

**Colours come from `Theme`, never from a hex literal at the call site**, and every one
of them is a lookup rather than a constant: what they answer is whatever theme is in
force. Two consequences, both of which are silent when broken:

- **Read them at paint time.** A colour taken once in a constructor and handed to
  `setColour` is a snapshot, and a snapshot does not follow a theme change. Where a JUCE
  widget insists on being *told* its colours, gather them into an `applyColours()` and
  call it from both the constructor and an override of `lookAndFeelChanged()` — which is
  what the window calls on every child when the theme moves.
- **A new colour goes in `CelineUI/ThemeRoles.h`** (or the plugin's own `PluginThemeRoles.h`),
  which is the one list the enum, the `.celthm` key, the editor's label and the shipped
  value are all generated from. `Theme.h` is where it is given a name and a reason.

Note that `Theme::teal()` is a lavender despite its name, inherited from the kit.

**A component's `setSize` goes last in its constructor.** It fires `resized()`, and
`resized()` measures artwork and children that must exist by then. Called early, it
silently places everything at zero size — and a window that later opens at a different
size hides the bug completely.

## Code quality

Resolve every compile warning. Warnings are errors here.

LSP/clangd reports false positives against JUCE's module system ("undeclared
identifier", "file not found"). Ignore those unless the build actually fails.

## Threading

Two threads:

- **Audio** — `processBlock`. Never allocate, lock, or block. `parameterChanged` counts:
  host automation calls it on this thread, so it may only set a flag. Even
  `juce::AsyncUpdater` is too much — posting a message takes a lock and can allocate.
- **Message** — UI, parameter listeners, timers.

Between them: `std::atomic` or JUCE's parameter types for scalars; a lock-free queue
for anything larger; `juce::Timer` on the message thread to poll state for the UI.
Never call UI code from the audio thread.

## Realtime safety

In `processBlock` and anything it calls: allocate in `prepareToPlay`, not here. No
container growth, no `push_back`, no string building. Prefer fixed-size storage. If a
host hands you a bigger block than it promised, do less work — never grow a buffer.

## The hot loop

Nearly all of the audio thread is `PhysicalCabinet::process`, surveyed in "What it
costs". A change to `DelayRead.h` or to `Dsp::Biquad` reaches every sample of it; if
either is rewritten, re-run `./cmake-build-release/Benchmarks` and compare against a
re-run of the code before the change, not against the table.

**Moving code in the sample loop can change its rounding without changing its maths.**
Clang contracts `a * b + c` into one fused multiply-add when it is a single expression,
even at `-O0`; split the product and the sum across a function boundary and the result
differs in the last bit, which a feedback model then carries forever. That is why
`CabinetWalls::addTo` takes the running sum rather than returning its share. To prove a
reorganisation changes nothing, hash the model's output over a sweep of settings before
and after (`Debug`, so `-Ofast` is not reordering it) and compare the hashes.

## Verifying UI work

Render it rather than describing it. A throwaway test using
`createComponentSnapshot`, written to `/tmp` and read back, settles questions about
layout that reasoning does not. Delete the file afterwards. For a refactor that should
change nothing, snapshot before and after and compare the hashes — that turns "it
looks the same" into proof.

`tests/PhysicsPageTests.cpp` does this permanently: it renders the window, checks most of
it is page rather than background showing through a collapsed layout, counts the
accent-coloured capsule, and saves the picture to the temp folder as `phonics-page.png`
so the layout can be looked at.

## Adding dependencies

JUCE modules go in `modules/` as submodules, then `add_subdirectory` and link to
`SharedCode`. Everything else goes through CPM, already configured:

```cmake
CPMAddPackage("gh:nlohmann/json@3.11.3")
```

## Code style

`.clang-format`: Allman braces, 4-space indent, no column limit.
