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
field and tooltip. It is **LEAN**, and lives in the kit (`CelineUI/Lean`, namespace
`Celine::Lean`, linked as `CelineUILean`), shared with AURA: the typography and spacing
(`Style`), the controls (`Controls`), the look and feel, the windows, the update check and its
prompts, the `ph*` greys, the corner radius and faces. `source/ui/Lean.h` brings it into `Ui`
with one line, so the page's code writes `Ui::NumberBox`; `PluginThemeRoles.h`,
`PluginTheme.h`, `PluginHouseOverrides.h` and `ui/PluginLookAndFeel.h` each say "LEAN" in a line
or two. A change to the look is a change to the kit (see "The house kit"), and reaches AURA
with it.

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

PHONICS's look in the kit's own windows needs a kit with the identity hook
(`CelineUI/HouseOverrides.h`, from commit `07518e3`). Against an older kit PHONICS still
compiles, but wears the house colours and Jura in the About and theme windows.

Release builds go in `cmake-build-release`. `ctest --test-dir cmake-build-debug`
runs tests and benchmarks together.

The command line needs `ninja` on `PATH` (`brew install ninja`). The cache may name
CLion's bundled copy, but JUCE configures the VST3 manifest helper as a separate CMake
run that only finds Ninja on `PATH`, so without it that step fails from a plain terminal.

## Where code goes

| | |
|---|---|
| The modelled cabinet, mic and room | `source/dsp/PhysicalCabinet` — the conductor: settings, the walk to them, the fade, the cone taps |
| One speaker size's coil and cone | `source/dsp/Motor` |
| The air inside the box: its spring, its standing waves, the ports as tubes, the open back | `source/dsp/Enclosure` |
| The box's walls ringing | `source/dsp/CabinetWalls` |
| The capsule's filters and body diffraction | `source/dsp/Capsule` |
| Early reflections and the diffuse tail | `source/dsp/Room` |
| The way round the cabinet: the shortest path past the box, its shadow, a radiator's beam | `source/physics/Diffraction.h` |
| What the controls decide, as one value | `source/dsp/CabinetSettings.h` — and which changes are structural |
| Filters, delay reads, shared arithmetic | `source/dsp/Biquad`, `source/dsp/DelayRead.h`, `source/dsp/DspMath.h` |
| What that chain is made of | `source/physics/` — one header per subject; `Physics.h` includes them all |
| Parameters | `source/Parameters.h` (ID) and `source/Parameters.cpp` (declaration) — **both**, they are separate lists |
| The plugin around the model | `source/PluginProcessor` — wiring, the mic snap, state |
| Parameters read as model settings | `source/plugin/ModelControls` |
| The built cabinet between threads, and in a session | `source/plugin/SharedLayout.h`, `source/plugin/LayoutState` |
| Bypass | `source/plugin/BypassCrossfade` |
| The cabinet written out as an impulse response | `source/plugin/IrExport`, `source/ui/ExportPanel` (the toolbar's EXPORT IR) |
| A cabinet as data | `Physics::CabinetLayout` in `physics/CabinetLayout.h`; `layoutFor` turns a preset into one, `constrain` holds one to the builder's rules |
| The page: the zoom, the breadcrumb, which inspector is on it, the cabinet's column | `source/ui/PhysicsPanel` — the stage over the inspector on the left, the cabinet on the right |
| The stage: the room, the cabinet, the microphones, the drags, the orbit | `source/ui/Stage` |
| The stage's camera: the two places, the move between them, the projection | `source/ui/StageCamera` |
| What the stage draws: the cabinet, the microphone diagrams, stands, the room's surfaces and absorbers | `source/ui/StageArt` |
| CLOSE's inspector: one row per microphone, columns under SIGNAL, POSITION and TECHNICAL | `source/ui/MicSheet` |
| ROOM's inspector: the room, the cabinet's place, the room microphones | `source/ui/RoomList` |
| The microphone families, short names and patterns, as the page words them | `source/ui/MicCatalog` |
| PHONICS's look for menus, fields, buttons and the windows | LEAN, in the kit (`CelineUI/Lean`); `source/ui/PluginLookAndFeel.h` to override it |
| The cab builder: the front and side elevations, where speakers and front ports are moved | `source/ui/CabBuilder` |
| The cabinet column's grid, shared so its sections line up | `source/ui/CabinetColumn.h` |
| ENCLOSURE: size, front (straight or slanted), back, panels | `source/ui/EnclosurePanel` |
| The speakers as a sheet: size, model, position, add and remove | `source/ui/DriverList` |
| The ports as a sheet: shape, size, length, position, panel, add and remove | `source/ui/PortList` |
| TECHNICAL: the figures the cabinet comes out to, and the excursion meter | `source/ui/TechnicalPanel` |
| The cab IR's frequency response at the page's foot, rendered on a thread of its own | `source/ui/IrView` |
| The speaker's impedance and the amp's controls at the page's foot | `source/ui/ImpedancePanel`, the shared axis in `source/ui/FrequencyPlot.h` |
| The amps, their output impedance, the speaker's impedance shape, and a speaker's impedance in its box | `source/physics/Amplifiers.h` |
| Where each driver's and microphone's numbers come from | `source/physics/Drivers.h`, `source/physics/Microphones.h`, `RESEARCH.md` ("Data sources") |
| Small controls, fonts, the page's spacing (`Ui::Space`), the windows, the update check | LEAN, in the kit: `CelineUI/Lean/Controls`, `Style`, `Windows`, `UpdatePrompts` |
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
  and the per-cone taps; `Motor`, `Enclosure`, `CabinetWalls`, `Capsule` and `Room` are the
  parts of the chain; `Biquad`, `DelayRead.h` and `DspMath.h` are what they are built from. Every
  part has `build` (coefficients, from settings), `reset` (state only) and `snap` (land
  on the targets after a rebuild at silence).
- `source/plugin/` — what the processor is made of: `ModelControls`, `SharedLayout`,
  `LayoutState`, `BypassCrossfade`.
- `source/ui/` — `PhysicsPanel` (the page), `Stage`, `StageCamera` and `StageArt` (the room,
  the cabinet and the microphones as one scene, its camera, and how its parts are drawn),
  `MicSheet` and `RoomList` (the inspectors), `MicCatalog`, `CabBuilder`, `Lean.h` (the kit's
  LEAN look, brought into `Ui`), and `PluginLookAndFeel`, the seam the house kit is extended
  through (the kit itself is in `modules/CelineUI`; see "The house kit")
- `tests/` — Catch2. `tests/dsp/` for the model on its own; the rest for the plugin as a
  host sees it; `benchmarks/` — Catch2 benchmarks
- `assets/` — embedded as BinaryData by `cmake/Assets.cmake`, everything in the folder
- `JUCE/`, `cmake/`, `modules/clap-juce-extensions`, `modules/CelineUI` — submodules

`SharedCode` is an INTERFACE library linking the source into both the plugin and the
test targets, which is what keeps them from violating the ODR.

## Outputs

**The mix on the main bus, and every microphone on its own.** The main output is mono or stereo,
its input the same. After it come six mono buses -- Close 1 to 4, Room A, Room B
(`PluginProcessor::stemBusNames`) -- off until a host that can route them turns them on; each is
mono or off. The engine writes them straight into the host's channels as it makes the mix
(`PhysicalCabinet::process`, its `Stems`), each the very terms the mix is summed from -- the
microphone's level, polarity, the preamp's makeup and the model's fade all in it -- so the close
outputs and Room A sum to the left channel and with Room B to the right; Room B is silent in Mono,
where there is no B. Asking for them changes nothing in the mix, bit for bit. The output trim
reaches them too, and bypass fades them to silence, since there is no dry signal for a
microphone's own output to cross to. `tests/MultiOutputTests.cpp` holds all of this.

**A mono output is one room microphone.** The left channel is the close microphones and room
microphone A; a pair would put B where nobody hears it. So while the main output is mono
(`isMonoOutput`, read in `prepareToPlay`), the model's room is held to one microphone
(`runningSettings`) whatever the parameter says, and the page holds MODE at MONO, greyed, with the
reason in its tooltip. Back in stereo, the parameter's choice returns.

## Exporting an IR

**EXPORT IR**, in the toolbar, opens a small panel in a call-out, as AURA's export does: WHAT
(the cab alone, mono -- every close microphone summed, no room -- or the cab and the room, stereo),
then EXPORT… and a file chooser for a 32-bit float WAV, **always at 48 kHz** (`IrExport::rate`)
whatever the session runs at and **always normalised** to -1 dBFS, since a convolver sets the level
(`ExportPanel`, `PluginEditor::chooseFileAndExport`). The panel's row is `Ui::Segments`, which
reports a click and leaves the choosing to its owner: the panel sets its own selection in
`onSelect`, and once did not, so its choice could be clicked and nothing changed. EXPORT… opens the file chooser on the
next message, after the call-out has gone. `tests/IrExportTests.cpp` clicks the row and the button.

There is no curve to write: the IR is the model's own answer to an impulse, rendered offline on a
fresh copy built from the settings in force (the output trim and the speaker drive set levels,
which the normalising takes out) (`IrExport::render`, `PluginProcessor::exportImpulseResponse`). The impulse is small, so the
speaker stays in its linear range -- an IR is the answer to a quiet note, and cannot carry the
compression a loud one gets, the one thing the model has and a file does not. A cab IR is a
quarter of a second; a room IR runs as long as the room takes to fall 60 dB and half as long
again. Each is cut where it has fallen 100 dB and faded over its last 5 ms. `tests/IrExportTests.cpp`
convolves a quiet signal with an exported IR and holds it to the plugin's own output within 1%,
the one gain between them fitted.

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

1. **The coil's circuit** — the amplifier's output impedance, `Re` and `Le` against the back-EMF
   the moving coil generates, so impedance rises with frequency and the drive the cone sees depends
   on how fast it is already moving (see "The amplifier"). The inductance is **lossy** (an L2R2
   model: a third of `Le` plain, the rest shunted by the eddy currents in the pole), so the
   impedance rises more slowly than a pure inductance's and the top is not choked off by the coil.
   The inductance moves with the coil, `Le (1 + 0.22 u - 0.08 u^2)` with `u` the travel in xmax
   (`Motor::leSlope`, `leCurve`: up going into the iron, down coming out of the gap either way),
   and pulls the coil towards where it is higher by the reluctance force, `i^2/2 dL/dx`. The
   resistance follows the coil's temperature -- see "The speaker drive".
2. **The mechanical system** — force `Bl·i` against moving mass, suspension compliance and
   the pressure of the air behind the cone (`Enclosure::pressureOn`, item 4). **`Bl(x)` and `Kms(x)` are curves rather than numbers**
   (`Motor.h`), which is what makes a loud low note compress and a quiet one not: the coil leaves
   the gap and the suspension stiffens as the cone travels. Both lean: Bl's top is a tenth of xmax
   off the rest position (`blOffset`) and the suspension stiffens faster one way (`kmsLean`), which
   is the second harmonic and the drift a loud speaker has (ESTIMATES, Klippel's usual shapes). **The
   force factor is one number both ways**: the back-EMF is `Bl(x)·v`, so a coil leaving the gap loses
   its push and its electrical damping together, the reciprocity the lumped model rests on. It used
   to take the back-EMF from the linear Bl, which kept the damping while losing the force, and
   compressed too early and too hard.
3. **Cone acceleration**, which is what radiates pressure: `p = ρ0·Sd·a / 2πr`. Velocity
   and displacement are integrated out of it for the excursion meter and the stiffness
   curve, and nothing else needs them.
4. **The box: the air inside it, and its ports** (`Enclosure`), shared by every motor. Each sample
   the motors push against the interior's pressure at their cones and the interior moves on with
   what they all put into it.
   - **The spring and the standing waves.** Below its first standing wave the air in a box is a
     spring, which is what tunes a sealed box -- the compliance, `V / (rho c^2)`. Above it the box
     rings: the sound off the back of each cone crosses the box, reflects off the walls and comes
     back to push on the cones. The interior is the box's rigid-walled modes over its inside
     dimensions (the board's thickness off each side), the lowest 32 under 1.5 kHz (which reach about
     1 kHz on a 4x12, 830 Hz on an 8x10 and 1.45 kHz on a 1x12; it was twelve, which stopped at
     550 to 950 Hz and left one band of boxiness rather than a box's colour), each an
     oscillator driven by everything that moves air into the box, weighted by its shape where it
     does: each cone's back averaged over the cone's face (`2 J1(ka) / ka`), each port's inner
     mouth. The pressure they make at a size's cones is the force on its back, so the cones feel
     the box's resonances and each other through it; identical cones placed symmetrically excite
     only the symmetric modes, as they do. A closed 4x12 is 33 cm deep inside, and its depth's
     half-wave at 526 Hz is a dip and a peak in the cone's output, where Fractal's Rectifier IRs
     have their notch. The modes ring with a Q of 30 (hard wood, no lining, damped mostly by the
     cones: an estimate). A retune keeps the same modes and moves them -- a mode swapped for
     another while it rang was a crackle when a dimension was dragged; a build chooses them afresh.
   - **The ports are tubes**: a waveguide each, the tube's length and its end corrections, open at
     the outer mouth and driven by the interior's
     pressure at the inner one -- a front port's a tube's length behind the baffle, a back one's in
     front of the back panel. At the bottom that is the air in the tube against the box's spring,
     the Helmholtz tuning; **the tuning is never a number of its own**, it is what the ports'
     geometry comes out to (`Physics::portTuningHz`), and the tubes land within 3% of it ("a ported
     box tunes where the builder says"). Two things had to come off the tube for that: the line's
     own sample and half its open end's low-pass delay, and the modes' share of the air just inside
     the mouth, which is already in the end correction. Higher up a port is a pipe with its own
     half-wave resonances, and a ported box leaks some of its midrange -- the box's modes included --
     out of it. **Both mouths lose their top**: the outer one is flanged by its panel and lets out
     what is above ka of 0.7 (`|R| = 1 - (ka)^2`), the inner one stands in the box and lets its top
     into it above ka of one; a 30 cm port's half-wave rings with a Q of 11, where the outer mouth
     alone left it at 24 (a lossless tube's would be a hundred). The tube's walls lose next to
     nothing (`2.95e-5 sqrt(f) / a` nepers a metre: under 1% a pass), so they are left out. **A port
     pushed hard compresses and chuffs**: air leaving the mouth fast comes away as a jet, a
     resistance of `K rho |v| / 2` (K 1.5, `Enclosure::jetLossPerSpeed`), which takes `K|v|/2c` off
     what the mouth reflects -- the port gives less at its tuning, where its air is fastest -- and
     past 10 m/s the jet turns turbulent and adds a rush of noise in proportion to the flow and to
     how far past it is (`chuffOnsetSpeed`, `chuffShare`). All ESTIMATES. A quiet note, and so an
     exported IR, never reaches either. Each port radiates from its own mouth into a ring of its own (`portRings`), and each
     microphone hears a front port at its own distance and angle and a back one round the box
     (`Physics::pathRoundBox`, below).
   - **An open back is a hole the cone breathes through** (`Physics::openBackHole`, `Enclosure::Hole`):
     the share of the back that is open, its air a mass (the board and Ingard's end correction
     inside, shrinking to nothing as the hole becomes the whole back) and its mouth radiating (the
     outside air's mass, 0.71 of its radius, across the plane wave's resistance `rho c / A`, which
     below ka of one is a piston's `(ka)^2 / 2` of it), solved implicitly every sample -- too short
     and wide to be a tube. Against the box's spring it is a Helmholtz resonance of its own, about
     190 Hz on an AC30, 125 Hz on a 4x12 with its back 40% off: **below it the hole shorts the
     spring and the cone is nearly free**, so an open combo's resonance is its speaker's (an AC30's
     at 70 Hz, where the known curve has it, with no fitting); at it the hole's air holds the cone
     back as a port's does; above it the box loads the cone as a closed one. The box's modes are a
     closed box's, and the hole draws on them where it is, as a port does, pulling the depth's
     down and damping them by what it radiates. What leaves it is the back of the cones, a source of
     its own at the middle of the back panel. A close microphone hears it round the box, by the
     shorter of the ways round its sides and over its top (`Physics::pathRoundBox`), from the edge
     it comes round and through a low-pass for the box's shadow and the hole's beam; the room hears
     it as the cabinet's back (see "The room is a room microphone"), so an open back is a dipole
     there, nulled at the sides and loudest behind. Close up it gives 4.3 dB more at 50 Hz and
     1.8 less at 125 Hz; in the room, in front, 3 dB less at 50 Hz ("the material is audible and
     the open back is not a switch"). It was a resistance across the spring,
     which kept most of the spring, and quarter-wave modes as though the whole back were gone, the
     spring kept as well: open and closed differed by a decibel. **With the back off, the ports do
     nothing**: a port is the air in the tube
     against the air the box holds, and an open box holds none. The page greys the port sheet and
     keeps the ports for when the back goes on again; a test holds an open box with ports and
     without them to the same output, sample for sample.
5. **Eight cone breakup modes** as resonances added to the piston — a cone is not rigid, and
   without them every cabinet has the same upper midrange. The first is at `breakupHz`, the
   rest at 1.32 to 3.62 times it, closer together as they go up, as a conical shell's are, each
   with a Q of five or six; together they lift the presence region by the driver's `presenceDb`,
   and between neighbours, one past its peak and the next not yet at its own, they partly cancel:
   the run of peaks and dips a real cone's curve has. Two more features are each speaker's own:
   **the surround's dip** (`surroundDipHz`, `surroundDipDb`: the rim moving against the cone,
   heard from the outer ring) and **the dust cap's notch** (`capNotchHz`, `capNotchDb`: the cap and
   the cone round it cancelling, heard from the cap -- the cliff at the top of a guitar speaker's
   curve). The Vintage 30's are read off Fractal's V30 IRs (the dip near 1.45 kHz all three show)
   and Celestion's curve (the notch at 6 kHz); the others' are estimates from their breakup and
   roll-off. Past `hfRolloffHz` the top falls at 24 dB an octave. The V30 alone lands on
   Celestion's published curve within about a decibel and a half from 2 to 8 kHz. **Each mode has
   a shape across the cone** (`Motor::Zones::radialShape`): a free-edged disc's radial mode,
   J0 with its nodal circles, averaged over the cap and the two rings, with its area-weighted mean
   taken out -- so summed over the cone it is nothing, and the far field, the published curve, is
   untouched, while close up one ring moves out as the next moves in. Half of it is added on top
   of the zones' share of the mode (`modeSpread`, an estimate). **Three more go round the cone**
   (`Motor::numAzimuthal`, at 1.15, 1.75 and 2.45 times the first breakup): one nodal diameter,
   `cos(phi)` across it, one flank moving out as the other moves in -- modes a perfectly even cone
   would not ring and a real one does. Their size grows from the cap to the rim
   (`Zones::azimuthalShape`), and which way each speaker's lie is its own
   (`Physics::coneSpread::nodalDegrees`). Summed over the cone they are nothing in any direction,
   so the published curve and the room never hear them; a capsule over one flank hears that
   flank's, and on the cap or on the line they turn about it hears none. Two capsules on opposite
   flanks of a Vintage 30, 8.5 cm off the cap, differ by up to 5 dB in a sixth of an octave of the
   presence region ("a capsule over one flank of a cone hears that flank's modes"). The level is
   an ESTIMATE. **And sixteen narrow ones, the cone's fine structure** (`Motor::numFine`, from 0.42
   to 4.4 times the first breakup, a Q of twelve, each its own sign and its own shape across the
   cap and the rings): a paper cone is not the even shell the eight assume, and its grain, glue,
   cap seat and surround each ring on their own. Four sit under the first breakup and are shaped
   little across the cone, the rest among the breakup modes and shaped more. Without them the
   model was half as rough, a twelfth of an octave at a time, as a real cabinet close up; with
   them, against Fractal's DynaCab captures of a Rectifier 4x12 and a Class A 2x12 (SM57, cap to
   edge, at the grille and 13 cm off), it is 2.3 dB against their 2.3 on average ("Reference: as
   rough as a real cabinet close up", hidden, since it reads the captures from beside the
   project: `./cmake-build-debug/Tests "[.reference]"`). Their level is set by that comparison
   (`fineLevel`, an ESTIMATE); `docs/roughness-progress.svg` draws the three positions.
6. **The box's walls**, ringing. The interior's pressure pushes on the baffle (the spring and the
   modes along the depth) and on the side (the spring and those with no half-wave up it), and each wall is a plate with its own fundamental — the clamped-plate formula in
   `MaterialSpec::firstModeHz`, from the material's E, density and thickness against this
   cabinet's own dimensions. `CabinetWalls::build` turns that into a resonant second-order
   **high-pass** per wall -- a plate's acceleration under a pressure: stiffness controlled and
   rising with ω² below its mode, ringing at it, mass controlled above -- and sets their level
   from the box's compliance rather than by ear, so a 4x12 in birch rings at 375 Hz and the
   same 4x12 in MDF rings lower and quieter. A capsule hears the walls as the board they are --
   one over its distance to the baffle softened by the front's size (`setHeardGain`), not as a
   point under it -- and **subtracted**: the chamber's pressure rises as the cone moves in, so a
   wall below its mode moves against the cone's front and takes from it, and above its mode adds.
   They used to be added, and heard at the capsule's own distance, and on a 1x12 rang seven
   decibels over the cone at their mode. It was a band-pass, which falls only 6 dB an octave
   below the mode; against a cone falling twelve, the walls rose to twenty or forty decibels
   over the cone in the bottom octave and were most of what a close microphone heard there. With
   the back off, the walls hear the pressure the hole leaves in the box (item 4).
7. **Per cone, as a surface** (`ConeTap`): the Rayleigh integral over the cone, in three zones
   (`Motor::Zones`) -- the cap, an inner ring and an outer ring, out to 30%, 70% and the whole of
   its radius, each a flat annulus set back from the rim by its share of the cone's depth (an
   eighth of its size). Each zone has its own motion: the whole cone's -- piston and breakup
   together -- with the outer ring following the coil to the first breakup mode and the inner
   one to four times it, the cap carrying what they no longer do (the coil drives the cone at its
   centre, and above breakup the motion dies away in the paper before it reaches the rim), plus
   each mode's radial shape (item 5). Area for area the three add up to the whole cone, so the
   far field is the speaker's curve. The motor writes each zone's velocity and its integral, and the
   same of the modes that go round the cone at the zone's share of them (item 5), four floats a
   sample, into a ring of its own (scaled as its pressure ring is, `rho Sd v / 2 pi`). A
   zone heard from the capsule is the angle theta(R) of the circle at each distance R that lies on
   it, and the integral of theta times the acceleration over R is a sum of velocity reads at the
   edges of `zoneBins` stretches of R, weighted by how theta changes there -- on the axis, a disc
   is exactly two reads, at its centre's distance and its rim's. That one integral is the near
   field (close to a cone its pressure follows the velocity rather than the acceleration above a
   few hundred hertz, which is why a close microphone is not the published curve), the beaming
   and a cone heard from across the baffle, with no filter or 1/r guessed for any of it.

   **The capsule hears each stretch on its own terms** -- the microphone's half of the same sum:
   - its **pattern**, `(1 - g) + g cos(theta)`, at the mean incidence of the stretch's arc (the
     arc's two halves either side of the line through the capsule's foot cancel sideways, so the
     mean is closed-form);
   - the gradient part's **near field**: a pressure gradient close to a source carries a second
     term, `c / R` times the pressure's integral along the capsule's axis, read from the zone's
     integral ring with its own weights. That *is* the proximity effect -- by each arc's real
     distance and angle, so it grows as the capsule nears the cone's surface, shrinks as it is
     turned away, and is a figure-8's largest. Close to a cone the wave is nearly flat, so the
     lift is smaller than a point source's; on the axis it comes out exactly as a single point
     `sqrt(h^2 + a^2)` away would, which is what the mic sheet's PROX figure reads;
   - the **diaphragm heard off its axis**: a one-pole per zone at `c / (2 pi a sin theta)`, the
     opening `a` halfway between the capsule's radius and the body's (an estimate), so an SM57
     turned 45 degrees is a couple of decibels darker at 6 to 10 kHz, as Shure's polar plots have it;
   - the **modes that go round the cone**, by each arc's `cos(phi)` round the cone from the
     speaker's own orientation (Simpson over the arc, both halves): their own pressure and near-field
     weights, on the ring's second pair.

   **Above breakup, the rings move half in step and half patch by patch** (`Motor::Zones::incoherenceCorner`,
   `coherentShare`). A paper cone above its first breakup carries bending waves, and patches a few
   centimetres apart move on their own; their sound adds in power, not in step. The far field -- the
   published curve -- is unchanged by that, which means each patch moves harder than a ring moving as
   one would, and a capsule close to the cone hears the patch under it at that strength. Summed in
   power the pressure is `rho a / 2 pi * sqrt(A * integral of dA / R^2)` over a zone of area A, whatever
   the patches' size, and `A / R` -- the zone moving as one -- from far off. Each ring's motion above
   breakup (`ZoneRead::high`, `highPressure`, high-passed in the motor) is therefore split: half its
   amplitude in the Rayleigh integral as before, the rest one read at the distance its power comes
   from (`ZoneTap::highGain`, `highDelay`); the cap, a stiff dome, moves as one. Before, the rings
   moved as one all the way up, so close to the cone the far side of a ring cancelled its near side
   and an SM57 at the grille off the cap lost 10 to 15 dB of its 3 to 6 kHz against real cabinets
   (Fractal's DynaCabs); the share was chosen against them, the top's error, position by position over
   the Rectifier, the Class A and the SVT at the grille and 13 cm off, going from 7.3 dB RMS to 5.2
   (`[.reference]`, "top off by"). The Class A at 13 cm off was right before and is now a few decibels
   too bright off the cap: the one case it worsens. An ESTIMATE, half.

   **No two speakers are the same** (`Physics::coneSpread`, one entry per place in the cabinet):
   each has its sensitivity (half a decibel of spread), three peaks or dips of a decibel or two over a
   third of an octave in its breakup region, each at its own share of the breakup (`features`), and
   its modes round the cone lying its own way.
   Heard per cone, after its zones (`ConeTap::individual`, `sensitivity`), taken about its size's
   mean so the cabinet as a whole is still the published curve, and not at all for a size with one
   cone -- that speaker *is* the curve. It is why a 4x12's cones are not four copies, and why an
   engineer goes looking for the best one (ESTIMATES).

   **It is what keeps a microphone off the cap from going boomy, and an angled one honest.** The
   bottom is the whole surface, which a few centimetres hardly change, and only the top moves: as a
   point source at the cone's centre it was +8 to +11 dB of bottom ten centimetres off. Against
   Fractal's DynaCab IRs of a Rectifier 4x12 and a Class A 2x12 (SM57, R-121 and C414, 0 to 24 cm
   from the grille, cap to cone edge -- RESEARCH.md, "The cone close up"), the bass against the mids
   comes within 1.4 dB on average and the presence within 1.3, where before the capsule was per
   stretch they were 4.3 and 0.5 out, and the ribbon's close-up bass ran the wrong way with
   distance. The top above 7 kHz off the cap still falls faster than theirs. Turning an SM57 on the
   cap 45 degrees takes about 2 dB of top and 2 dB of level, and a little of its proximity bass;
   before, it took nothing from the top and added bass. The zones' weights are walked as every
   other tap is; they sum to zero, and walked together they stay that way.
8. **The capsule**: the pattern's own low cut, diaphragm resonance, the top-end roll-off and
   the body's diffraction, as a short FIR normalised to unity at a kilohertz so a microphone
   changes the sound and not the level. Its proximity shelf is gone (item 7); the section stays,
   flat, so the filter bank keeps its shape.
9. **The baffle's edges** (`EdgeTap`, per cone): where a cone's sound reaches an edge of the
   baffle, the edge sends it on inverted and at half its strength (Vanderkooy's discrete edge
   source), shared between the four edges by how much of the cone's view each takes up. Close up
   that is a few delayed copies rippling the response; from far off the four together take half
   the bottom away, the baffle step, which the room's feed has as a shelf below `115 / width` Hz.
10. **The echo between the microphone and the cone** (`MicEcho`): the microphone's front face is a
   hard disc a couple of centimetres off the cone; part of what reaches it goes back, the cone and
   the baffle send it back again, and the capsule hears it once more every `2 h / c`. A disc reflects
   as `k a^2 / 4h` of it until it is large against the wave, so the echo is a comb in the presence and
   the top, strongest close up and with a big body, moving as the microphone moves; turned away, the
   face sends the wave to the side, and the echo goes as the square of its facing. Its strength,
   0.6 of the face's whole reflection, is an estimate.
11. **The room**, below.

**All the cones of one size are the same driver driven by the same voltage**, so they
have the same motion and differ only in where they are. Each size present is therefore
integrated **once** (`Motor`, one per size, each with its own ring) and
every cone of that size is a fractional read, a gain and a filter on its ring. That is
the decision the CPU figure rests on, and it is why a 4x12 is not four times a 1x12. A
built cabinet that mixes sizes runs a motor per size; one of a single size costs exactly
what it always did.

The box is shared (`Enclosure`): every cone pushes against the one interior, whatever its size,
and each size feels the interior's pressure averaged over its own cones. The output is normalised
against the size with the most cones (`referenceMotor`, the twelve on a tie).

### What the page draws

Two halves, because miking and building are separate jobs: **MIC & ROOM** on the left,
**CABINET** on the right. No section letters or step numbers: the titles are the names.
The window is a canvas of the design's own size, 1530 by 875 under the kit's 45 px toolbar,
scaled as a whole (`PluginEditor::resized`), so every position in `source/ui` is a pixel of
the design and nothing re-lays itself out. The page is 1510 by 810, 12 px in from the
window's edges: the two halves over its top 676, and the impulse response along its foot. It was 1500 by 860 and read as too tall, with the cabinet's column spread thin:
the width went to that column, and **the height is now what the column needs** -- its four
sections a margin apart (`static_assert` in `PhysicsPanel.cpp`) -- so the right half has no
empty band and the stage is shorter. At 1600 wide it still had slack to the sides of the stage
and the builder's views and in ROOM PARAMETERS' groups, so 90 px came out of those: the left half
went from 812 to 752 (the place and room-mic groups to 156, MEASURED to 160, SPEAKER to 116) and
the builder from 300 to 270. The cabinet's column stayed at 440: the port sheet's columns are
already as narrow as their numbers.

**It opens big.** There is a great deal on the page, so the window's first size
(`PluginEditor::defaultWindowSize`) is 85% of the screen's free area at the design's aspect,
between the design's size and 1.4 times it; once the user sizes it, the session keeps their size.

**Labels are Inter Medium** (`Ui::medium`, `assets/inter/Inter-Medium.ttf`, the same 4.001 release
as the Bold beside it, from github.com/rsms/inter, OFL): at the page's type size the Bold read
heavier than the design meant. Bold is left for a selected segment and a menu's headings, and
ExtraBold for the two section titles.

**The type is `Ui::typeScale` (1.4) times the size each call names.** The sizes in `source/ui`
were set for a first, smaller type; every face goes through `Ui::bold`, `Ui::heavy` and `Ui::mono`
(and `spaced`, whose letter-spacing grows with it), so one number raises the page's type and keeps
its proportions. Raising it was paid for in width, not height: the left half took 90 px from the
builder, whose two views are sized by its height and barely shrank, and ROOM PARAMETERS' groups
were re-measured for the larger labels and numbers (a `static_assert` holds them to the
inspector's width; every group shares one label column, `RoomList::labelColumn`, so a place's X
field starts under the heading's X and over the fields below it, SPEAKER alone having a column only
as wide as "DRIVE"). A column's name in a heading's band is drawn by `Sheet::drawHint`, on the
heading's own capitals, so the two read as one line. Text that sits in a fixed width measures itself rather than assuming a size
(the output fader's label and readout). Change the scale, and render the page and the two
inspector crops to see what no longer fits.

**The spacing is `Ui::Space`** (`CelineUI/Lean/Style.h`): outer 12, gutter 8, inner 8, cell 4,
row 22, section header 18. Nothing on the page places itself with a spacing literal of its
own, so a margin on the left half is the margin on the right, and an inspector's padding is
the page's padding. A spacing that is not in that list is added to it first.

**Along the page's foot, the cab's response and the speaker's impedance**, each under its half,
both 122 px tall on one frequency axis (`FrequencyPlot.h`).

- **FREQUENCY RESPONSE** (`IrView`, under the left half): the cab IR that EXPORT IR writes
  (`IrExport::render`, close microphones only, no room), a twelfth of an octave smoothed, 20 Hz to
  20 kHz, 42 dB under its peak. It is rendered on a thread of its own whenever what it depends on
  changes -- the room's controls are taken out of the comparison, so moving the room renders
  nothing -- and a drag faster than it renders is drawn at the last settings it finished. Plain, as
  information is. Every microphone off draws NO MICROPHONE ON. `PhysicsPageTests` holds it to the
  exported IR's response exactly. (It also drew the impulse, under the right half, until the
  impedance took that place.)
- **SPEAKER IMPEDANCE** (`ImpedancePanel`, under the right half): on the left, one speaker's
  impedance in ohms as the model has it in this box (`Physics::speakerImpedance`: Re, the lossy coil,
  and the motional part with the box's air, the ports or the open back behind the cone), its
  resonance in the box the peak; dashed over it, the amplifier's output impedance
  (`Physics::amplifierImpedance`), so where the two are alike -- where the amp lets the speaker's
  curve through -- can be seen. A line of plain text names the speaker's nominal impedance and the
  peak. On the right, one column of controls, named AMP in the heading's band: MODEL (a
  menu of `Physics::amplifiers`, or CUSTOM), Z OUT, RESONANCE and PRESENCE (see "The amplifier"). The
  speaker's curve has no controls: it is the speaker's own (see "The speaker's shape"). The
  curve is computed on the message thread from the tables, not by running the model.

The left half is a stage over an inspector, both 752 wide: the inspector is 148 px, the
height of the mic sheet and of ROOM PARAMETERS, and the stage takes the rest (470 px). The right half takes the left half as its model.
The preset chooser is at the right end of the CABINET title row, a field's height, the way the
breadcrumb sits in the left half's (a saved layout, or CUSTOM for the one you built; what the
preset is, just before it). Under the title, from the stage's top to the page's foot, the builder
(270 wide) and a column beside it (440 wide, `CabinetColumn`), top to bottom:

- **ENCLOSURE** (`EnclosurePanel`): SIZE as W, H and D, three equal fields with their names in the
  heading over them; FRONT, STRAIGHT or SLANTED and its angle; BACK, CLOSED or OPEN and how much
  of it is open (`CabinetLayout::openBack`, an AC30's is half -- it is the hole the model breathes
  through and the hole the stage draws); PANELS, a menu of the boards (wood and thickness).
- **DRIVERS** (`DriverList`): eight slots, a row per speaker with its SPEAKER (size and model as
  one field, `12" VINTAGE`, its menu every speaker grouped under its size), X and Y as fields and
  a × to take it out, then "+ ADD SPEAKER" in the first free slot and the rest drawn
  as empty slots, so nothing below moves when a speaker is added.
- **PORTS** (`PortList`): four slots in the same manner -- shape, width (a round port's bore), a
  slot's height, length, X, Y, FRONT or BACK -- and "+ ADD PORT"; the heading says SEALED or
  what the box is tuned to.
- **TECHNICAL** (`TechnicalPanel`) on the page's bottom edge: the figures, two to a line, and
  CONE EXCURSION at the foot.

The four share one grid: a row's label or number is in the first 84 px and its first field starts
there in all of them, so the size fields, the speakers' models and the ports' widths begin on one
vertical. Every width is a whole pixel -- W, H and D were placed on fractions once, and rounded to
uneven gaps. The height the column has over its contents is shared out evenly between its
sections (`sectionGap` in `PhysicsPanel.cpp`), which the page's height makes exactly its margin.

**The builder is two elevations at one scale**, the way a cabinet is drawn: FRONT, the baffle
with its speakers and ports, and SIDE, the box in profile -- the slant's fold, each speaker's
cone and magnet behind the baffle, each port's tube at its length from its panel, and the back
dashed when it is off. Both draw the board as thick as it is, a faint band inside the outline.
They sit side by side or one over the other, whichever draws the cabinet
bigger in the builder's space (`stackedViews`), and the choice, the scale and the front's place
are held for the length of a resize so nothing moves under the pointer. The side view's handle
on its back edge sets the depth.

The left half is **one stage and one inspector**. The stage (`Stage`) is the room, the
cabinet standing in it and the microphones, drawn as one 3D scene with a camera. The camera
has two places, CLOSE and ROOM, chosen by the breadcrumb at the right end of the title row,
**ROOM | CABINET** (`PhysicsPanel::setMode`; the mode is page state, not a parameter). The
breadcrumb and the section titles are centred on their capitals (`Ui::textOnCaps`), not on
their line boxes, so two sizes of type in the one row sit level; the separator is a hairline
the height of the capitals. `Ui::capHeight` measures an H's ink, not its glyph box: a glyph's
box runs from ascent to descent, and centring on that sits capitals low. Double-clicking the cabinet in ROOM goes in to CLOSE, and
double-clicking CLOSE anywhere but on a microphone goes back out. The stage asks for either
change through `onModeRequested` and does not make it itself.

**The camera is orthographic, from any direction** (`Scene::Camera`: an azimuth round the
vertical and an elevation). Its default, 45° round and 35.26° up, stretched by √1.5, is
exactly the isometric drawing the stage always had. A screen point is a line through the room
along the view; drags are taken back into the room by meeting that line with a plane
(`Projection::onPlane`), and which surfaces show is decided from their normals against the
direction to the viewer (`Projection::faces`), never from an assumed view.

- **ROOM** is the camera fitted to the room's own eight corners (`StageCamera`'s room
  camera), with the cabinet drawn at its placed position, turned by its yaw. The cabinet is
  dragged across the floor (through `Physics::placementAt`, the inverse of `placeCabinet`)
  and turned by the round handle on its axis; it leans back by its tilt. The room
  microphones are dragged across the floor as fractions. The walls whose inside faces the
  camera and the floor are drawn (`StageArt::drawRoomSurfaces`), with foam absorbers on the
  walls: **the damping control is drawn as how much of the walls is covered**, hung at a
  regular pitch and put up in an order that spreads them, so a little damping is a few panels
  evenly spaced. They are egg-crate foam close in tone to the wall, because panels drawn as
  framed rectangles read as windows.
- **CLOSE** keeps a fixed sphere round the cabinet and the space in front of its cloth where
  microphones stand (`Scene::orbit`), centred on the cabinet nudged a little forward. Framing
  a fixed space rather than what is drawn is what keeps the cabinet in one place and at one
  size whatever the microphones do, and lets the camera turn without zooming. The cabinet is
  drawn level and at a yaw of zero whatever its pose in the room, so the microphones stand on
  a baffle square to them. **A right-drag turns the camera round the cabinet** (any azimuth,
  −30° to 89° of elevation); a right-click without a drag, or coming back to CLOSE, puts it
  back to the isometric view. The walls and floor fade out as the camera closes in. Each close
  microphone is dragged across the baffle and snapped to a cone's centre within 1.5 cm,
  because "dead centre of the cap" is a position people ask for by name. **While a microphone
  is held, the wheel moves it in and out** (a centimetre a notch, up towards the cone), and
  **the right button aims it like a joystick** -- across the screen for the angle, up and down
  for the elevation -- whether pressed on the microphone or added during a left-button drag; a
  right-drag anywhere else turns the camera. A hold is one gesture over the microphone's place,
  distance and both angles. Close microphones are editable only here.

A move between the two is a 0.45 s zoom (`Stage::transitionSeconds`). The camera is eased
with a smoothstep and interpolated by `Scene::lerp`, the scale in its logarithm and the focus
and the yaw in a straight line, so the cabinet turns as the camera arrives. Nothing is
dragged while the camera is moving, because a grab taken then would not be where it lands.

Under the stage is one inspector: `MicSheet` in CLOSE (one row per close microphone; the
selected row is a band a step lighter behind its cells with a short accent bar at its left
edge, so nothing is drawn over a cell or a word) and `RoomList` in ROOM. Neither paints a ground
of its own: the page paints the inspector's ground, which does not change, and the two fade
over it -- the one leaving over the first half of the zoom, the one arriving over the second,
never both at once. Both are `designHeight` tall, and
`PhysicsPanel` takes that height from `MicSheet` with a `static_assert` that `RoomList` agrees. The two never share the page
(`PhysicsPanel::updateSidePanels`). A panel that faded its own ground over a lighter one behind
it showed as a bright flash; fading only type and fields over a constant ground cannot. Neither
panel takes clicks while the move is going, because a control that is about to leave is not
one to press.

**A control keeps no press or hover it cannot see the end of.** Each one clears its pressed
and hovered state when it is hidden, and when the pointer leaves it with no button held
(`visibilityChanged`, `mouseExit`); a drag that leaves a number box is still the user's, and
ends at its release. None of them takes keyboard focus. The reason is the zoom: it hides the
control under the pointer, and that control's mouse-up never arrives, so a press it kept
would stay held. A new control on the page follows the same rules.

**A number box is used as Ableton's are.** It is filled from the left up to its value -- from
zero where the range runs either side of it, so a driver's or a microphone's X grows away from
the middle -- in `phFill()`, drawn over the field's ground and under the number, at half
strength when dimmed and lifted under the pointer. It is dragged up or down, shift for fine;
**a right-click types a value**, **a double-click or alt-click puts back the default**. A typed
value is opened over the field with the bare number selected; Return or a click anywhere else
keeps it, Escape leaves the value alone. It is read as a number whatever unit follows it
("-4.5", "+3 dB", "78cm"), rounded to the decimals the box shows and clamped to its range, as one
gesture; text with no number in it is ignored. The click away is heard by `Ui::ClickAway`, a
global mouse listener that lives as long as the typing does: since no control takes the keyboard
focus, a text editor's own focus-lost never comes. Anything else that types into a `juce::Label`
(`NumberField`) closes the same way. Tooltips say what a setting does, never how to drag it.
The kit's `tests/Lean/NumberBoxTests.cpp` holds the typing. AURA's `Ui::ParameterBox` works the same way, and
`phFill` is the same role in both, so a theme moves it in either.

**Editable and information are drawn differently, everywhere on the page.** A value you can
change is a field, a box with a rule round it (`NumberBox`, `Chooser`, `Segments`). A figure
the model or the room measures is plain text with no box: TECHNICAL in the mic sheet, MEASURED in
ROOM, TECHNICAL in the cabinet's column, and the tuning beside PORTS. Nothing plain can be changed by
clicking it, so it is not drawn as though it could be.

**ROOM PARAMETERS** is five groups in a row, each a heading over a rule: SPACE (mix, size,
damping), SPEAKER (drive), CABINET (POSITION, ANGLE, TILT, PLACE), ROOM MICS (MIC A, MIC B, MODE,
PATTERN) and MEASURED (the room's size, RT60, reflections and the distance of microphone A).
**A place on the floor is one row, X then Y**, with the column names in the group's heading over
the fields: the cabinet's POSITION, and each room microphone's, A over B. Every group is at most
four rows, which is what lets it share the height of the mic sheet; no group is centred or
stretched. PLACE shows the preset's name -- CORNER, WALL or CENTER -- or FREE when the cabinet
has been moved off all three.

The stage writes no parameter itself. Each edit is reported through a callback, and
`PhysicsPanel` sets the parameter, bracketed as a gesture where it is a drag. Everything the
stage draws is taken from the model's own functions: the room is `Physics::roomFor`, the
cabinet is `Physics::placeCabinet`, the close microphones are the settings' offsets and
distances, and each room microphone is `Room::roomMicrophone`, which is the function the model
places it with, so the picture cannot disagree with the sound.

The look is the plugin's own (`PluginThemeRoles.h`): neutral greys, square corners, the
house accent only for what is selected or being touched, Inter (embedded, `assets/inter`)
for labels and the kit's JetBrains Mono for every number.

**The names are families, not badges** (`MicSpec::name` next to `inspiredBy`): *Dynamic 1
· SM57*. Each slot's chooser is a menu grouped DYNAMIC, RIBBON, CONDENSER (from
`MicSpec::kind`); the driver list's model menu says which speaker each model's numbers were
taken from.

### What the stage draws

`StageArt` draws the parts of the scene and nothing else: the cabinet, the microphones, the room
microphones' stands, and the room's surfaces. Each takes a `Scene::Projection`, so the same code
serves CLOSE, ROOM, every scale between and every direction the camera is turned to.

**The cabinet** is a box of six faces, each drawn when its normal faces the camera, shaded by a
light fixed in the room (so turning the camera turns the shading with the cabinet), with piping
round each face, corner protectors drawn flat on each face, an arched strap handle between two
plates on the top (a ribbon with a floor of a couple of pixels, so it never thins to nothing
seen along its length, its ends tucked under two small solid brackets so it goes into them
rather than stopping short; drawn behind the box when the top is turned away), and on the back
either a plain panel (a jack plate there said nothing and sat where a back port goes) or,
**with the back off, an opening** as big as the cabinet's
openness, through which the inside of the box, the speakers' backs -- basket, struts, magnet --
and the front ports' tubes are seen; the hole's cut edges show the board's thickness, and the
inner walls stand that far in. The inner walls are drawn first, behind them: the sightline
comes in through the hole, and nothing inside a box can be hidden by its own walls. A back port is
drawn on a closed back only; with the back off it does nothing and its panel is mostly gone.
A slanted front is drawn as two faces folded at the middle, the upper speakers in its plane.
**The front
is a frame with the cloth flush across its opening and the cones set back behind it by the
grille's depth**, the gap the model counts a microphone's distance across; the recess's inner
walls are drawn and everything in the opening is clipped to it, so the cones shift behind the
frame as the camera turns. It leans back about the bottom edge of its back
(`StageArt::cabinetPoint`). The fine detail is left out when the cabinet's longest drawn edge is
under 150 px, where it would read as dirt.

**A microphone is a solid, drawn simply** -- the product owner asked for something closer to
Teenage Engineering or Ableton than to a photograph, but with depth. It is three cylinders along
its axis: a grille head, a body and a cable end, each drawn as the outline a round body makes in
the projection (its two end ellipses and the straight sides between them), shaded across its
width, with the end turned to the camera as a cap. So it is a bar from the side, a disc end-on,
and never flattens to a line; the parts are drawn back to front. The family sets the
proportions and the head (a dynamic's slim body and dark ball, a condenser's fat body and light
basket, a ribbon's broad head with slots). The microphone being edited wears a thin accent ring
where its head meets its body, and an accent badge; nothing is filled in the accent. **Where it
points is always drawn**: a line from the capsule along its axis to the cloth, and a ring and a
cross lying in the cloth's plane where it lands. A microphone turned off the square also shows
its footprint, a faint line straight back to the cloth.

`tests/StageRenderTests.cpp` saves the stage to `/tmp` and writes a 3x crop round each close
microphone, because the heads are a few pixels across at the page's size and only a crop shows
whether they read.

### The cab builder

A cabinet the model runs is a `Physics::CabinetLayout`: a box (width, height, depth, the
air in it, grille, how open the back is, how far its front is slanted), up to
eight speakers, each a size (8", 10", 12", 15") at a position on the baffle, and up to four
ports (`LayoutPort`: round or a slot, its size and length, where its mouth is, front or back).
The tuning is derived from the ports by `constrain` and stored only as what they come out to.
**Every preset is a layout** — `layoutFor` converts one exactly, so a preset and the same box
built by hand are the same model, and a test holds them to bit-identical output. A ported
preset is given round ports of a stated bore and place (`CabinetSpec::portCount`,
`portDiameterM`, `portsRear`, `portPositions`) whose length `layoutFor` solves for the preset's
tuning (`portLengthFor`).

### The presets

**Each preset is a real cabinet**, from what its maker publishes -- seventeen, guitar then bass,
in `physics/Cabinets.h`: the Orange PPC112, Fender '65 Deluxe Reverb, Vox AC30, Fender '65 Twin
Reverb, Zilla's vertical angled 2x12 and Fatboy, Mesa's Rectifier Traditional and Standard
(oversized) 4x12s straight and slanted, Marshall's DBS 7115, 7215 and 7410, the Markbass Standard
151HR, and Ampeg's SVT-410HLF, 610HLF and 810E. Each is named as a family (US Trad, UK Combo,
Brit DBS...) with the real one in `inspiredBy`, as the microphones are; the menu shows the size
and the family in two lined-up columns and the real cabinet at the right, under GUITAR and BASS.
The Vintage 30 is the UK-made one (Ipswich), as Mesa fits; its published figures are the same on
Celestion's page and on Mesa's. Every figure in the table says whether it is PUBLISHED, DERIVED or an ESTIMATE, and
RESEARCH.md ("Cabinets") lists the sources, as does `docs/data-sources-report.html`.

**A preset comes with its speakers, its board and its back.** Choosing one on the page
(`PluginProcessor::applyCabinetPreset`) sets the cabinet, the size's speaker model (`physSpeaker`
for a twelve, `physSpeaker10` for a ten, from the spec's `driver`), the board (`material`) and the
back (`backOff`: the combos come open). A host moving `physCabinet` on its own changes only the
box. `Physics::Preset` names the table's indices for code and tests.

What could not be found is an estimate and says so: the Marshall DBS drivers were custom and
unnamed (the Legend B15 and B102 stand in), as are Ampeg's and Markbass's B&C fifteen (the 810E
takes Eminence's Legend B810, the 32 ohm ten Eminence sells as an 8x10's replacement, which its
wiring and Ampeg's 5 kHz and 2 in coils say it is; the 410HLF and 610HLF the darker BP102); no maker publishes a slant's angle (12°, except
Zilla's, derived from its published top depth), a port's bore, or most tunings; the 7115's size is
the DBS 1x15 of the earlier handbook. Horns and tweeters are not modelled.

**A slanted front** leans the baffle back above its middle by `slantDegrees` (up to 20). A
speaker's or a port's y stays its height on the front, as the builder draws it; above the middle
it is set back by `y · tan(slant)` (`Physics::slantSetbackM`) and faces up by the slant, which the
model's geometry takes per cone -- distance, incidence and beaming -- and the room takes as the
cabinet leaning back by the slant over the share of its cones on it. The wedge comes out of the
volume (`internalLitres`). Straight, the setback is an exact zero and the arithmetic is the one it
always was; a microphone's distance is still measured from the straight front's cone plane.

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

Which speaker a size is: the twelve takes `physSpeaker` (seven models), the ten `physSpeaker10`
(three); the 8" and the 15" have one model each. Every one is a real speaker. **The model belongs to the size, not to a cone**: every cone of a size is
the one driver the model integrates once, so picking a model in the driver list's speaker menu
changes every speaker of that size; picking
one of another size makes that row that size, where it fits, and that size's model the one picked. An edit in the driver list that the
builder would not allow -- a size or a position that overlaps another cone or leaves the baffle
-- or onto a front port -- is refused (`CabBuilder::fits`), and adding a speaker puts one of the
last row's size in the first place it fits; a cabinet keeps at least one speaker. A port is held
to `Physics::portFits`: on its panel, clear of the other ports there and, in the front, of every
cone; `constrain` drops one that is not rather than guess where it was meant to go. A first port
is tuned to the speaker's resonance, its bore widened from four inches as far as eight when a
four-inch tube cannot reach that high. Front ports are dragged on the builder; back ones are drawn
dashed there and moved in the list.

**Every driver and microphone says where its numbers come from**, in the table itself:
PUBLISHED (the maker's datasheet or page, as printed), DERIVED, CURVE (read off the maker's
response curve) or ESTIMATE. The Jensens (C8R, C12N, C12K) and the Eminences (Legend B102,
BP102, B810, B15) are full published Thiele-Small sets; Celestion publishes only Fs, Re and sensitivity
(the Vintage 30, Greenback, Creamback, G12K-100 and the Blue), so the rest of those are estimates
and say so. The
sources and what was found are in RESEARCH.md, "Data sources". A figure changed from an estimate to
a published one moves the levels, which "how loud each cabinet comes out" prints.

The caption under the baffle sits at the builder's foot, bottom-aligned on the page's margin, and
the baffle keeps a gutter clear of it, so a speaker on the bottom edge is never drawn over the
words.

**The tuning is a fact, not a control.** It is what the ports come out to, shown beside the PORTS
heading and as FB in TECHNICAL; there is no tuning knob, because there is no such knob on a box.
The model stays honest: nothing on the page changes the sound unless the model has it.

### The room is a room microphone

Nobody close-mics a room, so the room is not fed from the close microphone's position. It is
fed the **cabinet's radiated pressure**, summed over the motors in proportion to their cones
and faded with the model, so a room microphone moved across the floor is a different room
rather than the same signal with a delay on it. The room is listened to by one or two **room
microphones**, chosen by `physRoomMicMode` (0 Mono, 1 Pair).

- **Placement.** Each stands on the floor at 1.2 m (`Physics::roomMicHeightM`), kept 0.3 m
  (`roomMicMarginM`) inside the walls, and aimed at the cabinet's source, which is the point
  over the cabinet's centre at the middle of its cones (`CabinetLayout::soundHeightM`,
  `Room::sourcePosition`): 0.38 m on a 4x12, twice that on an 8x10. It was a fixed 0.38 m, which
  had every reflection and the microphones' aim wrong for a tall bass cabinet. Its place is a pair of
  fractions of the usable floor, so it stays in the room whatever size the room control makes
  it: `physRoomMicX` and `physRoomMicY` for microphone A, `physRoomMic2X` and `physRoomMic2Y`
  for B. `Physics::roomMicPosition` turns the fractions into metres and `roomMicFractions` is
  its inverse for a drag. Both the model and the picture place a microphone with
  `Room::roomMicrophone`.
- **Pattern.** `physRoomMicPattern` is Omni, Cardioid or Figure-8 (`Physics::roomMicPolar`),
  shared by both microphones. The pattern is judged against each microphone's own aim, not
  against the room's axes.
- **The cabinet is two sources and an obstacle.** The **front** is the cones and the front ports,
  leaving a centimetre off the middle of the baffle at the cones' height; the **back** is what
  leaves through an open back or a back port, off the middle of the back panel -- the hole's centre,
  or the back ports' (`Room::Shape::rearOpen`, fed separately: `Room::process (front, back)`). Each
  beams by its own radius (`Physics::beamCornerHz`: a piston 3 dB down where `k a sin(theta)` is 1.6
  -- a cone's for the front, the hole's or the back ports' for the back, which faces the other way),
  and the box between them is in the way: a path the box blocks goes the shorter way round its sides
  or over its top, as a string pulled taut (`Physics::pathRoundBox`, `physics/Diffraction.h`), is
  that much later and quieter, arrives from the edge it came round, and keeps only what is long
  against the detour (`Physics::diffractionCornerHz`, a one-pole at `c / 2 detour`). Each path's
  three corners, the air's, the beam's and the shadow's, are one one-pole (`seriesCornerHz`). So
  behind a closed 4x12 the room is about 9 dB darker, top against bottom, than in front ("behind the
  cabinet, it is heard dark"), and an open back's dipole comes out of the geometry: where the two
  ways are alike, at the side, the bottom cancels by 11 dB; in front the back is half a metre late
  and takes little; behind, the back is the nearer and comes first ("an open back is a dipole").
  It was one point, with a cabinet directivity of 0.35 of the level and 0.3 of the top behind, and
  the back heard by the room a fixed 1.5 ms after the front from every direction.
- **What each hears.** From each source, its **direct sound**: the source's radiation toward it,
  with its own delay, its own pattern against its aim from where the sound arrives, and the top the
  beam, the box and the air take off,
  **falling as one over its distance** against `Room::referenceDistanceM` (2 m, where microphone A
  stands at the defaults), as every reflection does over its own path: a room microphone moved
  from one metre to four hears 11 dB less of the cabinet and its first reflections, and the same
  tail, which fills the room. It used to hear the direct sound at one level wherever it stood, the
  reflections only judged against it, so its distance was a blend control rather than a distance.
  Then up to **24 image-source early reflections** inside 120 ms -- each image in its own tap
  for good, never re-sorted, so two reflections passing each other as something moves do not
  swap taps (they did, and every swap was a zip and a tick) -- each with the wall's
  absorption -- the top first: each wall a one-pole at the tail's own damping corner,
  `16000 - 12500 damping` -- the extra path length, the pattern at that angle (so a cardioid in a
  corner is not an omni in a corner), the source's beam in the direction the ray left (folded back
  from its image), and the box, if it is in the way of the ray leaving or of the ray coming back to
  the microphone. That is what turning the cabinet to a wall changes.
- **Mono and Pair.** Mono is microphone A in both channels. A pair is A in the left and B in
  the right, and the two share one diffuse tail. B is always built, and walks in and out as a
  fade, so switching between one and a pair is never a rebuild or a click. Its taps are not
  read while it is off.
- **The diffuse tail** is shared by the room: eight delay lines in a Hadamard feedback matrix,
  line lengths mutually prime and ramped rather than jumped when the size changes, damping that
  takes the top off as the tail decays, and a DC blocker so the feedback cannot walk. Its level
  follows the pattern's diffuse sensitivity (`Physics::diffuseSensitivityOf`), so a cardioid
  takes in less of a diffuse field than an omni. Its reverberation time is Sabine's, from the
  room's volume and the absorption the damping control implies, which is what makes the readout
  in the panel the truth rather than a label. **It is fed the cabinet's power, not its front**: what
  a source sends into the whole room is its sound on its axis less what its beam keeps from the
  rest, a one-pole at `k a` of the square root of two (a 12" cone's at 640 Hz), which is why the
  room behind a guitar cabinet is dark. The back is fed to it `s / (c sqrt 3)` after the front, `s`
  the way round the box, which is the power a dipole that far apart puts into a room, averaged
  over every direction.
- **Level.** The room's share is the ROOM knob (`physRoomMix`). Its level against the close
  sound is `Room::levelCalibration`, 18.17 (25.19 dB: re-measured as the cabinet changed, see
  `Room.h`), which began as the measured ratio between the
  cabinet's radiated pressure per metre and the close capsule's gain at 7 cm. On paper that
  gain is 1 / 0.07 = 14.3. The constant is measured, not derived, and it was taken at the
  defaults (a 4x12, one room microphone, cardioid, room 35%, room size 0.45, pink noise, after
  settling), so the room keeps the level it had when it was fed the capsule. Change the room's
  physics and it has to be measured again against the old room, as the room-level test does.

**Where the cabinet stands** is `physCabX`, `physCabY` (fractions of the free floor, so
it stays inside any room size, 0.15 m off every wall) and `physCabAngle` (−90° to 90°),
all continuous. Corner, Wall and Center are presets that set those three
(`PluginProcessor::applyPlacementPreset`), not a parameter; a cabinet moved off them stands free,
and PLACE names the preset it stands at, or FREE.

**The cabinet can lean back** (`physCabTilt`, 0° to 45°, continuous), pivoting on the bottom
edge of its back as on a tilt-back stand. Its footprint does not change; its aim does: the
facing vector the source directivity is measured against is lifted by the tilt, so a cabinet
leaned back gives the floor less and the ceiling more. At zero the vertical term is an exact
zero, so a level cabinet's room is bit-identical to what it was before tilt existed.

SPACE was considered as a placeholder here and deliberately not used. It is an IR reverb:
putting it in this path would have put a captured room inside the one plugin whose entire
claim is that nothing is captured. A feedback network costs a fraction of a convolution
and is a room rather than a recording of one.

### The speaker drive

**DRIVE, under SPEAKER, is how hard the speaker is pushed, with the level held** (`physDrive`,
-18 to +30 dB, named "Speaker Drive"; it was the amp's drive, and a level). The coil is fed the
input times `voltsAtFullScale` times the drive, as it always was, and the output is divided by the
same smoothed gain (`makeup` in `PhysicalCabinet::process`), exactly one at nought. A quiet note
therefore comes out at one level at every setting (held to 0.2 dB by "Speaker drive: a quiet note
comes out at the same level at any drive"), and what changes is what the speaker does with the
extra current:

- **The cone runs out of travel**: Klippel's `Bl(x)` and `Kms(x)`, both leaning one way -- the
  bottom compresses and flubs, with the second harmonic and the drift a real one has. The back-EMF
  falls with Bl, so the coil loses its damping as it loses its push.
- **The coil's inductance moves with it** (`leSlope`, `leCurve`), and pulls it towards where it is
  higher (the reluctance force): the even harmonics and the creep a hard-driven speaker has.
- **The cone runs out of flex**: the breakup modes' acceleration is soft-limited at what the coil
  gives the cone at its rated power (`breakupLimit`) -- the upper-mid grit of a cooked paper cone.
- **The coil heats, and the magnet after it**: the power left in its resistance holds the coil at
  150 K over the magnet at its rated power, over five seconds, held under 250 K, and the magnet and
  its plates at 40 K over the room, over four minutes (`magnetKelvinAtRating`, `magnetSeconds`; a
  double, since a step a sample on a pole that long is under a float's resolution). Copper's 0.39%
  a kelvin raises the resistance by both, and the same voltage drives less current -- the sag of a
  cranked cabinet, and the slow come-back after a loud set.

All four are scaled by the speaker's `ratedPowerW`, so a 15 W Blue is cooked at a drive a 100 W
G12K takes cleanly. The top of the range is high because a mix's level is not an amplifier's:
-18 dBFS of guitar at nought is a watt or two in a coil, and a 60 W twelve reaches its rating
around +24. Measured at +30 with -18 dBFS of noise, a Vintage 30 sags about 1.6 dB over eight
seconds and a Blue about 2.3; a -6 dBFS tone at 1 kHz is 0.15% distortion at nought, 0.6% at +12
and 2.4% at +24.
The heating, the inductance and the limits are ESTIMATES, the usual figures for a guitar speaker,
and say so where they are set (`Motor::build`, `Motor.h`).

### The amplifier

**The amplifier is its output impedance** (`Physics::AmplifierShape`, set at the page's foot under
SPEAKER IMPEDANCE), three shares of the speaker's nominal impedance, each a parameter:
**Z OUT** (`physAmpImpedance`, 0 to 300%), flat; **RESONANCE** (`physAmpResonance`, 0 to 200%),
added below 120 Hz, as an amp's resonance control takes its feedback away at the bottom; and
**PRESENCE** (`physAmpPresence`, 0 to 200%), added above 2.5 kHz, as a presence control does at the
top. All default to 0. The coil is fed through it (`Motor::setAmplifier`): the flat part, and this
sample's share of the low-passed and the high-passed current, are in series with the coil in the
circuit's implicit solve, and what the two filters carry from the last sample is on the source's
side, so any setting is stable. The current follows the speaker's own impedance curve. **The
source rises with the impedance, band by band**: a resonance or presence control takes the amp's
feedback away in its band, which raises its gain there as much as its output impedance, so the
source is `(Re + Zout(f)) / Re` of the input at every frequency. Into a resistor of the speaker's
`Re` the amp is then flat whatever the controls say, and only where the speaker's impedance rises
over it does their shape come through: RESONANCE at 150% over Z OUT 50% lifts a 4x12's 100 Hz by
3.2 dB, PRESENCE at 150% its 5 kHz by 1.6 dB, the midrange within a quarter of a decibel ("resonance
raises the bottom and presence the top, and neither the middle"). Raising the impedance alone, the
first try, did the opposite: more impedance in a band is less current there.
**AMP** chooses one of the amps a cabinet is most often heard on (`Physics::amplifiers`: OFF,
which is solid state; US CLEAN, a Twin; US TWEED, a 5E3; US HI-GAIN, a Rectifier with its
resonance up; UK CLASSIC, a Super Lead with its presence up; UK CLASS A, an AC30), which sets the
three (`PluginProcessor::applyAmplifierPreset`); moved by hand it reads CUSTOM. Their figures are
ESTIMATES: nobody publishes a damping factor, and each is what its circuit implies. At 0 it is a solid-state amp with plenty of feedback, a perfect
voltage source, which is what the model always was; about 100% is a valve amp with a little
feedback, and 300% a pentode with none (an AC30, a Plexi). The source is raised by
`(Re + Zout) / Re`, so a note in the midrange, where the speaker's impedance is about its
resistance, keeps its level: it is not a second drive. What it changes is where the impedance is
not `Re` -- the speaker's resonance in its box, and the top, where the coil's inductance rises:
against solid state, a valve amp at 100% gives a 4x12 of Vintage 30s 4.9 dB more at 100 Hz and
3.2 dB more at 5 kHz, the midrange within half a decibel ("a valve amp's output impedance lets the
speaker's own curve through"). The resonance's extra current is extra excursion, so a valve amp's
low end also compresses and sags sooner with the drive, as a real one's does. The nominal
impedance is the 4, 8, 16 or 32 ohms `Re` implies (`Physics::nominalOhms`); the plot's axis is an
eighth of it to sixteen times, so a 32 ohm ten's 445 ohm resonance is drawn whole. Several speakers wired to
one amp share it in proportion, so each coil sees the same share of its own impedance. Walked, not
a rebuild: the motion carries on.

### The speaker's shape

**The speaker's impedance curve is the speaker's own, and is not a setting.** The model keeps the
mechanism -- `Physics::SpeakerShape`, three ratios of the table's resonance, its height and the
coil's inductance, which the motor runs on (`Motor::setSpeakerShape`) and the plot draws with
(`Physics::speakerImpedance`) -- but `CabinetSettings::speakerShape()` always gives the stock shape,
the speaker as published, so every motor constant is the table's, bit for bit. There were FREQ, PEAK
and COIL controls and a CURVE menu of fits to known cabinets; they were taken out so PHONICS stays
faithful to what the speakers provide. The amp driving them is still set by the AMP column.

### Level, and why the microphone does not change it

The model is scaled so **0 dBFS at 1 kHz comes out at about −11 dBFS at 7 cm**, and the
preamp's gain is then compensated by `1 / (0.0515 · Σ |polar| · ∫dS/R / Sd)`, the far-field
low-frequency level of every zone of every cone (`makeupScale`) — the same law the model itself
uses for the direct sound. The proximity lift is on top of it, as it is on a real preamp. The
constant was re-measured when the cone became a surface and again when the capsule took each
stretch on its own terms, so the default take kept its level (−37.34 dB on the pink-noise scan
"how loud each cabinet comes out" plays). Without it, moving the microphone from 7 cm to 22 cm
would simply be ten decibels quieter and every comparison made with the control would be
a comparison of loudness. With it, distance is a tone control, which is what it is on a
real cabinet. **There is no level per cabinet**: a cabinet is as loud as its speakers and box make
it, so a cabinet built or edited is never held to a number measured on another one. (Each preset
carried a measured trim until 2026-11-27, which evened the cabinets out and stood between an edit
and what it did; the default 4x12 kept its level as the model's own scale, `updateOutputScale`.)

**Distance is measured from the cone, not from the cloth** (`ParamID::physDistance`,
3–32 cm, default 7). The readout says what a tape measure would say; the engine subtracts
`CabinetSpec::grilleDepthM` where it needs the air between the baffle and the capsule,
and the proximity effect comes from each arc of the cone at its own distance, which is the gap
between the cone and the capsule rather than between the cloth and the capsule.

### Changing the model, and the plugin around it

**There is no dry fallback.** If the model is somehow silent the output is silent, and a
block longer than the host promised comes out silent rather than as the input: a model
that quietly substituted the input would be lying about what it is.

**A different cabinet, capsule, speaker, material, back, room microphone mode or room
microphone pattern is a different model**, not a different number in this one: `PhysicalCabinet::setSettings` fades the
output to silence over 10 ms, rebuilds and resets at the bottom, and fades back. A change
taken back before the fade lands turns the fade round instead of finishing it. Everything
else — distance, position, angle, drive, the room's size, damping and mix, and the room
microphones' places — is walked to
32 samples at a time (`settle`) and never stepped.

**A built cabinet edited is the same cabinet with different numbers**, and is walked too: its
size, its air, a speaker's place, a port's size and length (the tuning re-derived as they go),
the slant, the openness (`settle`, then `retuneLayout`: the motors retuned keeping their
motion, `Motor::retune`, the walls, every microphone's geometry and the room re-derived). Only a
change in what it is made of -- a speaker more or less, a size changed, a port added, taken out,
reshaped or moved to the other panel (`Physics::sameMakeUp`) -- is a new model and fades, and
starting to build on a preset fades not at all. These used to fade every time, so dragging any of
the builder's numbers was a fade per block: a chopping crackle. "A control dragged does not
crackle" and "A built cabinet edited while it plays is walked" in `PhysicalControlTests` move
each control every block and hold the output's curvature to under four times a steady tone's; a
click is tens or hundreds of times.

**Non-finite input is refused at the door** (`PhysicalCabinet::process`). The model is
feedback from end to end, so one NaN let in would be every sample out for good.

### Several close microphones

Up to four (`CabinetSettings::maxMics`). Every mic has an on switch, mic 1 included
(`physMicOn1` to `physMicOn4`).
Every mic has model, distance, X, Y, two angles, level and polarity (`ParamID::mic[slot]`).
The angle (`physAngle`) turns the capsule left or right across the baffle, towards +x; the
elevation (`physAngleV`) tips it up or down. Its vertical incidence term is last in the
expression and an exact zero at 0°, so a microphone aimed level is bit-identical to before. And
`MicSheet` is one row per microphone, the columns under two header rows: the group headings
SIGNAL (switch, model, gain, polarity), POSITION (X, Y, distance, angle H, angle V) and TECHNICAL
(pattern, proximity, capsule), each spanning its columns, then the column names. Columns are sized
to their content and share out the width left over, so the toggles stay narrow. A pattern is a
small glyph of its polar curve beside its name, not a separate plot. Clicking a row's label, a
gutter or a TECHNICAL figure selects that microphone. A mic that is off is dimmed but still answers,
because a microphone is set up before it is switched on. Each mic is a `CloseMic` in the engine — its own cone taps, rear
path, walls read and capsule — over the **shared** motors, box and room, so a mic costs
its taps and capsule, not another cabinet. A mic that is off and has faded out is not run
at all. Changing the model of a mic that is on is structural (the whole model fades);
everything else is walked. With only mic 1 on, the output is bit-identical to the
single-mic model, which keeps mic 1's output expression shape exactly (see "The hot loop").

**Changing cabinet snaps the microphones back onto the cones** — mic *n* onto cone
*n* mod the cone count (`PluginProcessor::followCabinetChange`, message thread, once per
change and never on the first look, which is what keeps a restored session from having its
microphones moved). Switching between a preset and the built cabinet counts as a change. The
page calls it as it chooses the cabinet, so the microphones' move reaches the model with the
cabinet and lands in the same fade; the timer calls it for a host that changes the cabinet
itself. Left to the timer, the new cabinet played for 40 ms with the microphones where the old
cones were, the makeup raised for a cone that was not there, and came up five decibels loud as
they walked on ("Presets: choosing one does not jump in level").
Inside the builder, moving a speaker that a mic which is on is over moves that mic with it
(`setCustomLayout`). The offsets are
centimetres from the baffle's centre, and a 1x12's centre is not a 4x12's — without the
snap, changing cabinet would leave the capsule pointed at a join between two cones.
`setStateInformation` raises `cabinetRestored`, so a host that restores a session after
the first tick does not have the restored cabinet read as somebody choosing one.

The offset parameters reach ±40 cm across and ±60 cm up, the widest and the tallest
baffles the builder makes. The 8x10's outer cones are at ±45 cm; a range that stopped short of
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
whole one-mic model. When the cone became a surface (2026-11-26: eighteen reads a cone, six a
zone, rather than one) a run measured 98 µs and 213 µs for the same two -- against the earlier
session's figures rather than a re-run of their own neighbours, so read it as "about a fifth
more", no closer. The speaker drive's coil -- its inductance and resistance re-derived each sample, two
divisions and the heat -- added about 15 µs to each in the same session (113 µs and 226 µs).
The breakup modes' shapes and the capsule taking each stretch on its own terms (a second integral
read beside the first, a one-pole per zone, and per zone in the motor a fourth-order low-pass and
two integrals) took them to 130 µs and 282 µs, again in the same session. The cabinet's inside
(twelve modes and the ports' tubes), eight breakup modes with the surround and the cap, the baffle's
edges (four reads a cone) and the echo between microphone and cone took them to 162 µs and 318 µs.

The handoffs' round (2026-11-26, the same session before and after): the box's modes from twelve
to 32, the modes that go round the cone (a second pair of weights on every zone read), each cone's
own filter, the amplifier, the motor's leaning curves and the magnet's heat, and the ports' losses
took one mic on a 4x12 from 156 µs to 195 µs and four mics from 313 µs to 434 µs; the 1x12 from
136 to 161 µs, the 8x10 from 193 to 264 µs -- a quarter to two-fifths more, the most where the
cones and the modes are most. Four close mics on a 4x12 are still about 4% of a core.

The cone's fine structure (sixteen narrow resonances in the motor) and each speaker's three
features (2026-11-27, the same session with and without): one mic on a 4x12 from 199 to 233 µs,
four mics from 447 to 484, the 1x12 from 168 to 193, the 8x10 from 268 to 301 -- about 15%, nearly
all of it in the motor, which runs once a size. The rings heard patch by patch above breakup (one
more read a zone, a cone and a microphone, and two more floats a frame) took them, in the same
session, from 233 to 259 µs, 484 to 537, 193 to 209 and 301 to 333 -- about 10%.

A room with a pair of room microphones (`physRoomMicMode` set to Pair) costs about 30% more
than the same room in Mono. That is measured on 2026-11-25 and it is relative only: it is a
ratio between two runs in one session, not a figure to hold a later build to.

An earlier session, while this was still a tab of GALLERY, measured its four convolved
cabinets at 501 µs against 166 µs for the 1x12, so the model is
**about three times cheaper than the convolution it replaces** — the opposite of what one
expects from a physical model, and entirely down to integrating the motor once. Nearly all
of the remaining cost is the per-sample chain — the coil, the eight breakup modes, the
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
reflection is already dull. That traded 219 µs for 166 µs on a 1x12. The cone's zones read
their velocity linearly too, eighteen reads a cone, which is what the surface costs.

Re-run those numbers after touching anything in `PhysicalCabinet::process`. There is
an allocation case for the model in `tests/RealtimeTests.cpp` (zero allocations, with the
controls being moved) and a state round trip in `tests/PluginBasics.cpp`; the sound itself
is pinned by `tests/dsp/PhysicalCabinetTests.cpp`, its geometry and bookkeeping — the
port's polarity, every cone in the sum, the room following its size control, the image
lattice, the alignment readout — by `tests/dsp/PhysicalGeometryTests.cpp`, and the page by
`tests/PhysicsPageTests.cpp`.

**How loud each cabinet comes out** plays pink noise through each as it comes -- its own speaker,
board and back -- with the capsule on its first cone, and prints every cabinet's level against the
straight Traditional 4x12 (US Trad, the default). Nothing is corrected from it: it is there so a
change that moves the cabinets' levels is seen.

### What is not modelled

The power amplifier's saturation; the cones' coupling through the air in front of them (their
mutual radiation mass and resistance); **each cone's own share of the box's antisymmetric modes**
-- one motor drives every cone of a size, so the box's pressure on them is averaged over them, and
a mode with one sign on the left pair of a 4x12 and the other on the right rings the baffle and
the ports but cannot rock the cones against each other (it would take a motor per cone, or a
per-cone correction to the shared motion); each speaker's own resonance and stiffness (the spread
in `Physics::coneSpread` is in what each cone is heard to radiate, not in its motion, for the same
reason); the slant's effect on the box's standing waves (the modes are a straight box's); the box's
standing waves above its 32nd, and any lining; the panels past their first mode, the top and the
back, and the wood driven through the frame by the motor rather than through the air; the cone's motion above breakup as anything finer than half in step and half patch by patch (a
coherence that changes with frequency and with distance would close the Class A at 13 cm, which the
one share leaves a few decibels bright); the box's sound passing through the paper cone to the
microphone, which real cabinets' roughness under 2 kHz suggests and which the cone's four lowest fine
resonances stand in for; the floor
the cabinet stands on, which the room's image sources reflect but nothing couples to; the box as an
obstacle leaning back with the tilt (it shades as though upright), and in the way of a reflection
anywhere but its first leg and its last; the grille
cloth's own reflection; and the tube's own wall losses, worked out and found under 1% a pass.
Each is real; each is a study of its own; leaving them out is a decision
rather than an oversight, and it is written down here so the next person does not think
they were forgotten. (The cabinet's own wood resonances were in this list until the panels were
added; the two walls are modelled now, the rest of the box is not.)

## Releases

`.github/workflows/release.yml` builds on all three platforms and attaches one zip per
platform to the GitHub release, plus a **macOS disk image** and a **Windows installer**,
the way Céline and AURA do: the same workflows, the same files. Triggered by pushing a `v*` tag; `workflow_dispatch` produces the
same files without making a release.

Every archive holds VST3, CLAP and LV2, plus AU on macOS (universal). **The AAX is built
but shipped nowhere**: it needs Avid's PACE signature to load, and there is no licence to
sign it with. It stays in `FORMATS` so it keeps compiling; the zips exclude `AAX/`, and
the disk image and the installer never list it. Nothing is code signed, so Gatekeeper
and SmartScreen will warn.

- **The disk image** (`packaging/dmg/settings.py`, built by a pinned `dmgbuild` in
  `macos.yml`) is a drag-and-drop window: one row per format, the bundle on the left and
  a shortcut to the system-wide folder it installs into on the right. Finder takes the
  window size as the whole frame, title bar included, and shows the user's own tab, path
  and status bars in it, so the layout leaves room for all of them. `CLAP` and `LV2` do
  not exist on a Mac until something has installed into them, so on a fresh machine
  those two shortcuts lead nowhere.
- **The installer** (`packaging/installer.iss`, Inno Setup in `windows.yml`) puts the
  plugins in Common Files' `VST3`, `CLAP` and `LV2`, each format a component, all ticked.
  Its license page is `COPYING`. **Its `AppId` must never change**, and is PHONICS's own: it
  is how Windows knows a new version replaces an old one, and sharing Céline's would make
  each plugin's installer think it was upgrading the other.
- **The artwork** for both is drawn by `packaging/make-artwork.swift`, AURA's script (itself
  GALLERY's) so the house's installers share one identity: the product's wordmark alone in
  the header, the same tiles, arrows and type, and the wizard's icon, arrow and
  wordmark. It is drawn from the wordmark (`assets/icons/phonics.svg`), the app icon
  (`packaging/icon.png`), the Jura fonts and the theme's colours, and committed. Run
  `swift packaging/make-artwork.swift` from the root after changing any of those. The
  DMG's rows are written in both that script and `settings.py`, and must agree.

## Update checks

The house's, in the kit's core: `CelineUI/UpdateCheck.h` for the check and `UpdatePrompts.h` for
the two questions, which the editor holds (`updates`, with `Ui::skin` so they come up in LEAN's
prompt), polls from its timer and puts in the settings menu. The same in every plugin. It asks GitHub's `releases/latest` for the repository in
`ProductInfo::repositoryUrl` whether a newer PHONICS is out. **Off until the user says yes**:
the first time a window is on screen they are asked once (`Ui::showPrompt`), closing the
question is a no, and the settings menu has "Check for updates at launch". The answer is per
machine, in `<company folder>/PHONICS.settings`. **One request per process, at most**, on a
background thread with a 5 s timeout (on Linux through curl, `NEEDS_CURL`, and
`libcurl4-openssl-dev` in the Linux CI), never retried. **Only a strictly newer version
counts**, compared as numbers. Download opens the releases page. The tests never touch the
network: a test editor is never on screen, so it never starts the check.

## The windows

**Every window the plugin opens is LEAN's** (`CelineUI/Lean/Windows.h`): About, the theme
editor, and every question or message
(`Ui::showPrompt` -- the update question and notice, a failed export). Nothing opens
`NativeMessageBox` or the kit's `AboutPanel` / `ThemePanel` any more; those draw the kit's
look, not this one.

- **One frame, `Ui::WindowPage`**: the toolbar's masthead (mark, hairline, name), then a
  `phPage` page 10 px in, its section title in Inter Heavy spaced capitals with a plain-text
  aside at the right (only the theme editor's UNSAVED CHANGES; no tagline, no theme name), the content, and a footer row of buttons
  at the bottom right. A new window is a `WindowPage` that lays out its content and adds its
  buttons; `Ui::openWindow` puts it in a self-deleting, non-blocking window with a native
  title bar, its own `PluginLookAndFeel`, and a palette listener.
- **Buttons are `Ui::WindowButton`**: spaced capitals on a square field, the primary a step
  lighter (`phTrack`, ink text), the rest `phControl` with dimmed text. **Never the accent**:
  that stays for what is selected or touched. The first button added is the primary and the
  rightmost, and Return presses it. The export call-out uses the same buttons.
- **Closing a window is a choice.** A prompt's `onChoice` gets -1 when it is closed, exactly
  once; the theme editor asks Save / Discard / Cancel first when there are unsaved colours.
- **Capitals go through `Ui::upper`**, not `toUpperCase`, which left "CéLINE".
- The kit's `tests/Lean/WindowTests.cpp` renders each window to `window-*.png` in the temp
  folder and moves every theme role to check no shipped colour is left on screen;
  `tests/PopupTests.cpp` here renders the export call-out.

**The windows are LEAN's**, in the kit (`CelineUI/Lean/Windows.h/.cpp`), and so is everything
they stand on. A change to them is a kit change: make it in `../CelineUI`, try it in every LEAN
plugin, commit the kit, then move each plugin's pin.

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
- **`ThemePage`** in `CelineUI/Lean/Windows.cpp` — the editor (the kit's `ThemePanel` is no longer
  opened). Live: a colour changed there reaches the window behind it on the next repaint, so
  there is no Apply to forget.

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

## No backwards compatibility

PHONICS is in development. There is no migration of sessions saved by earlier builds: a parameter,
a table entry or a state property that stops being used is deleted, not kept "so an old session
loads", and tables are ordered as reads best rather than with new entries at the end.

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
accent-coloured capsule, and saves the pictures to the temp folder as `phonics-page-*.png`
(the close and room views, the zoom states and an inspector crop) so the layout can be
looked at. `tests/StageRenderTests.cpp` saves the stage on its own to `/tmp`, as
`phonics-stage-*.png`, with the 3x crops described under "What the stage draws".

## Adding dependencies

JUCE modules go in `modules/` as submodules, then `add_subdirectory` and link to
`SharedCode`. Everything else goes through CPM, already configured:

```cmake
CPMAddPackage("gh:nlohmann/json@3.11.3")
```

## Code style

`.clang-format`: Allman braces, 4-space indent, no column limit.
