# Handoff: cabinet-model review, problems and improvements

A code review of the physical model as it stands in the working tree — HEAD `4fb668e` plus the
uncommitted enclosure work (`source/dsp/Enclosure.{h,cpp}`, still untracked, and the files it
touched) — and the work it implies. Nothing in this file is applied: it is a plan for whoever
picks it up.

**Scope of the review.** Every file in `source/physics` and `source/dsp` read end to end, plus
the plugin glue around them (`PluginProcessor`, `ModelControls`, `LayoutState`, `IrExport`,
`SharedLayout`) and the DSP tests. The UI (`source/ui`) was read only where it touches the
model.

**What was not done.** The `Tests` target was **not** rebuilt: `ninja` is not installed on the
review machine and CMake is configured with the Ninja generator, so `cmake --build` cannot run
either. `cmake-build-debug/Tests` is from 25 November and predates both the enclosure and the
current test set, so it cannot stand in. Every number quoted below was computed independently
of the project (a standalone script enumerating the enclosure's modes and the motor's static
terms), not measured through the plugin. Re-run `ctest` before and after the first change.

Line numbers are those of the working tree as reviewed, and will drift as soon as the enclosure
work is committed and edited.

---

## Part 1 — Problems that change the sound

Ordered by how much of the cabinet each one is responsible for.

### 1.1 The motor breaks reciprocity

`source/dsp/Motor.h:299` computes the back-EMF from the **linear** force factor

```cpp
const auto backEmf = c.bl * s.velocity;
```

while the force at `source/dsp/Motor.h:318` uses the position-dependent one,

```cpp
const auto blEffective = c.bl * (1.0f - 0.35f * juce::jmin (1.1f, squared));
```

A driver that loses Bl as the coil leaves the gap loses its force **and** its electrical
damping together — that is the reciprocity the whole lumped model rests on. As written, at
large excursion the model keeps full damping (Bl²/Re is the dominant loss term for every
driver in the table: 34 of 41 N·s/m for the Vintage 30, 40 of 41 for the B15) and drops only
the force. The consequence is that compression sets in too early and too hard, and the level
at which a speaker "opens up" is wrong.

**Fix.** Compute `blEffective` before the circuit and use it for `backEmf` and for `force`.
One line moves; the electrical damping then weakens with excursion as it should.

**Verify.** `tests/dsp/SpeakerDriveTests.cpp` pins the compression curve; after the change the
level at which the output stops following the drive will move, so the expectations will need
re-measuring rather than weakening. A useful new assertion: the second harmonic of a large
sine should be non-zero once asymmetry exists (see 1.2), and the *total* level compression
should still be monotone.

### 1.2 `Le(x)` has the wrong parity, so the cone creeps one way and nothing else

`source/dsp/Motor.h:291`

```cpp
const auto inductance = juce::jmax (0.3f, 1.0f + leSlope * normalised);
```

makes inductance a **monotonic odd** function of displacement, and the reluctance force at
`source/dsp/Motor.h:324` therefore always pushes the same way: the cone creeps into the box by
a fixed amount and stays there. For the Vintage 30 at rated power that offset is ~0.07 mm,
about 6 % of xmax — small, but it is a permanent DC displacement with no mechanism to bring the
coil back.

A real over-hung coil's `Le(x)` is **even** (maximum on centre). Its reluctance force is then
`F ≈ −½I²·|dL/dx|`, i.e. a *negative stiffness*, not an offset — a known destabiliser at high
level and part of why real drivers show more compression than a linear Le model predicts. The
DC offset that loudspeakers really do exhibit comes from **asymmetry** in Bl(x) and Kms(x),
neither of which is modelled: both curves here are symmetric, so the model cannot produce the
second-harmonic distortion or the offset drift that a real driver produces and that Klippel's
measurements show.

**Fix.** `L(x) = Le₀·(1 − k·x²)` plus an asymmetry term (`+ a·x + b·x²` on Bl(x) and Kms(x)),
and keep the reluctance force as the true `½I² dL/dx`. This is the change that makes the drive
control sound like a speaker being pushed rather than like a compressor.

### 1.3 The port tube is essentially lossless away from tuning

`source/dsp/Enclosure.h:160` — `endReflection = 0.97f` is the **only** loss in the tube. The
mouth's one-pole (`endLowPass`, from the mouth's radius) lets the top out above ~1 kHz
(c/(2πa) ≈ 1.1 kHz for a 10 cm port), but between the tuning frequency and 1 kHz the round trip
loses 3 % per pass.

At the half-wave resonance of a 34 cm port — about 500 Hz — the round trip is ~2 ms, so
τ ≈ 66 ms and Q ≈ 100. That is a hoot, and it is exactly the midrange colour real port designs
fight with big, long, flared tubes. Everything the bass cabinets do between 200 Hz and 1 kHz
passes through this.

**Fix.** Give the tube a wall attenuation that grows with frequency (viscous and thermal
boundary layers, α ∝ √f is the usual first approximation), a radiation resistance at the outer
mouth instead of a fixed reflection coefficient, and an end loss that rises with the inner
mouth's velocity (port compression and chuffing — see 2.3). The `Port` struct already carries
`lossState` and `endLowPass` for this; it needs two more coefficients.

**Verify.** `tests/dsp/EnclosureTests.cpp` holds the tuning to within 6 % of `portTuningHz`;
add a Q check at the port's half-wave resonance (it should come out in the single figures, not
the tens), and a level sweep showing the port compressing.

### 1.4 The room microphone has no 1/r

`source/dsp/Room.cpp:218`

```cpp
mic.direct.targetGain = directivity.radiation * patternFor (incidence);
```

There is no distance in it. The reflections *are* normalised against the direct path
(`source/dsp/Room.cpp:284`, `(directDistance / distance) * …`), so the direct-to-reflected
*ratio* is physical — but moving the room microphone from 1.2 m to 3 m leaves the room's
absolute level exactly where it was and only changes the balance. The room mic's distance
behaves like a blend control, not like a distance. `Room::levelCalibration = 16.66`
(`source/dsp/Room.h:93`) is the hand-measured constant that absorbs this.

**Fix.** `mic.direct.targetGain = (referenceDistance / directDistance) * directivity…`, with
`referenceDistance` the default room mic distance (so the calibration constant stays valid at
the defaults) or, better, re-measure `levelCalibration` afterwards and say so in its comment as
the comment already does for its previous three values.

**Verify.** A test that moving room mic A from 1 m to 3 m drops the room's RMS by ~9 dB while
the close microphone is untouched (`tests/dsp/RoomMicrophoneTests.cpp` already has the harness).

### 1.5 The interior stops at ~550–950 Hz, not the 1.5 kHz the constant says

`Enclosure::maxModes = 12` (`source/dsp/Enclosure.h:54`) and `highestModeHz = 1500`
(`source/dsp/Enclosure.cpp:34`) disagree in effect, because `modeCount` is capped at 12 after
sorting by frequency. Enumerated for every preset:

| Cabinet | Interior (L) | Modes kept | Highest kept |
|---|---|---|---|
| US Trad 4x12 | 172.5 | 12 | 667 Hz |
| US SV 8x10 | 273.1 | 12 | 550 Hz |
| ZLA VS 2x12 | 125.6 | 12 | 740 Hz |
| Lemon 1x12 | 54.1 | 12 | 949 Hz |
| MB 1x15 | 139.9 | 12 | 721 Hz |

Above that the box is a pure compliance and there is no lining, so the "boxiness" the model is
proud of is one narrow band around 230–500 Hz rather than the dense, damped colour a real box
has. `CLAUDE.md` ("What is not modelled") says the modes stop at 1.5 kHz; they stop well below
it. Either raise the cap or fix the sentence.

**Checked and dismissed:** the usual concern when truncating a cavity's modal sum is that the
omitted modes carry compliance and leave a static error. Enumerating all modes to convergence
for every preset gives a residual of **< 0.01 % of 1/C**, because the cone placements are
symmetric and the odd modes cancel in `meanOnSize`. No residual-compliance correction is
needed at this mode count; if the cap moves to 24–32, re-check.

### 1.6 The box's pressure is averaged across a size's cones

`source/dsp/Enclosure.h:171` uses `meanOnSize` (built at `source/dsp/Enclosure.cpp:227`), so
the pressure a size's cones feel is the mode's shape averaged over them. For a 4x12 the (1,0,0)
mode has + on the left pair and − on the right, and its mean is zero: it pushes the baffle and
the ports but exerts **nothing** on the motors.

That is internally inconsistent — the same standing wave is audible in the wood and inaudible
between the cones — and it removes the real behaviour where the cones rock in opposition through
the box's air. The doc comment frames this as "symmetrically placed cones excite only the
symmetric modes", which is true of *excitation*; the averaging also symmetrises *sensing*,
which is not the same thing.

**Fix.** Either give each cone its own `Motor` (the motor is one biquad bank and an integrator;
it is not the model's dominant cost — see `CLAUDE.md`, "What it costs"), or keep the shared
motion and add each mode's per-cone contribution as a force term on a per-cone displacement
correction. The first is simpler and unlocks 1.9.

### 1.7 Two delay paths are stepped where everything else ramps

- `mic.walls.setCapsuleDepth (depth, sampleRate)` — `source/dsp/PhysicalCabinet.cpp:650` into
  `source/dsp/CabinetWalls.cpp:26`, which assigns `delaySamples` directly.
- `mic.rear.delaySamples = …` — `source/dsp/PhysicalCabinet.cpp:676`.
- and `mic.walls.setHeardGain (…)` at `source/dsp/PhysicalCabinet.cpp:666`, a gain with no ramp.

Both are re-derived every 32 samples while the distance knob moves. A 1 cm drag steps the wall
delay by ~1.4 samples and the rear delay by ~1.4; a delay line read at a stepped position is a
click each time. Every neighbouring path already does this properly — `ZoneTap`, `EdgeTap`,
`PortTap`, `MicEcho`, `EarlyTap` all carry a `target` ramped by `Dsp::Ramps::delay` or `gain`.
These three are the exceptions and look like oversights.

**Fix.** Give `CabinetWalls` and `RearPath` `target` members and ramp them in `addTo` /
`capture`, exactly as `MicEcho::process` does.

### 1.8 Cone breakup is axisymmetric only

`Motor::Zones::radialShape` is `J0`-only, so a capsule at 0° and at 90° off the cone axis hears
*identical* breakup. Real cones ring circumferentially as well as radially, and that azimuthal
structure is exactly what makes "rotate the mic ten degrees round the dust cap" change the
tone.

For this plugin that is the largest remaining gap close up: the entire premise is dragging a
microphone across a cone, and one of the two directions the user can drag in only changes
distance and the arc geometry, never the cone's own behaviour. It is also a plausible part of
why `RESEARCH.md` ("The cone close up") still reports the model 4–5 dB hot against the DynaCab
IRs between 2.5 and 5 kHz, and its 300–600 Hz notch too wide.

**Fix.** Add two or three azimuthal modes with `cos(mφ)` shapes, opposite phase on opposite
flanks, projected onto the zones as arcs of constant `φ` rather than whole rings. The zone
machinery (interleaved velocity/displacement rings, the Rayleigh summation by parts) already
supports per-zone signals; the zones would need to become "zone × half" (six signals instead of
three).

**Verify.** A new test: sweep the capsule's azimuth at ±45° and require the response at
2.5–5 kHz to differ by more than a decibel between the two, while the on-axis response is
unchanged.

### 1.9 The multi-cone level is normalised away (deliberate, but it credits the wrong physics)

`source/dsp/PhysicalCabinet.cpp:885` — `levelCompensation = 1 / (totalGain * makeupScale)`
where `totalGain` sums over **all** cones; and the room is fed
`radiated / totalCones`. So a 4x12 is not 6 dB louder than a 1x12, and the room does not grow
with the cabinet. `CabinetSpec::levelTrimDb` then re-measures each preset onto the same number.

This is the right call for a cabinet *menu* — a switcher that changes level by 10 dB is
unusable — but it is not the physics, and it is why the room's level has to be calibrated by
hand. If a second cabinet, a stack, or "two 4x12s" ever appears, this has to be revisited:
keep the per-microphone makeup (a preamp follows the microphone) and drop the per-cabinet
normalisation, then re-measure the trims.

### 1.10 The excursion readout decays per block

`source/dsp/PhysicalCabinet.cpp:1225` — `excursion.store (jmax (peak, previous * 0.82f))`. The
fall time of the page's meter therefore depends on the host's buffer size (a 32-sample block
decays 6× faster in seconds than a 512-sample one). Cosmetic, but it makes a screenshot of the
meter meaningless. Use a per-sample leak or an explicit time constant.

---

## Part 2 — Code problems, smaller

1. **`Room::build` runs on the audio thread** and calls `std::pow` up to 24× plus `std::exp`
   per reflection (`source/dsp/Room.cpp:284` and the `corner` below it). The absorption power
   is `(1-alpha)^order` with `order ∈ 1..4`: four constants, computed once in `build`, not 24
   transcendentals per rebuild. It is not an allocation, but it is 1.5 k `pow`/s while a
   control is being dragged.
2. **`Dsp::readLagrange` reads one sample newer than `newest`** when a delay is below 2
   (`source/dsp/DelayRead.h:42` uses `base + 2`). The call sites guard with `jmax(1.0f, …)`;
   a four-point Lagrange wants `≥ 2`. Harmless in practice (real delays are 10+ samples) but
   the guard is wrong.
3. **`Enclosure::retune` keeps `(l,m,n)` and re-derives the frequency without re-checking
   `highestModeHz` or the integrator's `ω·dt`** (`source/dsp/Enclosure.cpp:88`). Shrinking a
   box ×3 while it plays puts modes at 4.5 kHz — still stable at 48 kHz, not at the 8 kHz that
   `prepare` allows. Clamp there, or clamp `mode.omegaSquared` against the rate.
4. **Dead code.** `Capsule::diffuseFactor()` (`source/dsp/Capsule.h:36`, the room computes it
   from `Physics::diffuseSensitivityOf` instead), `Physics::bass10` (`source/physics/Drivers.h:235`),
   `Motor::readCone` (`source/dsp/Motor.h:119`), `Enclosure::modeHz` (`tests` only).
5. **Stale or duplicated docs.** `source/dsp/PhysicalCabinet.h:391` still describes "one ring
   for every port, because every port carries the same air" — there is one ring per port now.
   `source/physics/Drivers.h:206–213` repeats the B102 paragraph verbatim. An orphaned comment
   block sits above `makeupScale` in `source/dsp/PhysicalCabinet.cpp` (the "preamp's makeup"
   paragraph is separated from its constant by the echo's).
6. **`internalLitres` hard-codes an 18 mm panel** (`source/physics/CabinetLayout.h:39`), so a
   builder cabinet in 12 mm birch has 2–3 L more air than its dimensions say. Pass the
   material's thickness, or take it from `Physics::materials[material]`.
7. **`Room::sourceHeightM` is a fixed 0.38 m** (`source/dsp/Room.h:126`). On a 1.219 m 8x10 the
   acoustic centre is ~0.6 m, so every reflection path and the room microphones' aim are off for
   tall bass cabinets. Derive it from the layout's height.
8. **`IrExport::render` blocks the message thread** for up to 6 s of 48 kHz audio with no
   progress UI (`source/plugin/IrExport.cpp`), and re-renders a whole `PhysicalCabinet` on every
   export. Move it to a background thread, or at least show a spinner.
9. **`Room::levelCalibration` is a hand-measured invariant** with a comment that says to
   re-measure it after any physics change. Nothing enforces that. Add a test that measures the
   room's RMS against the close microphone at the defaults and fails when the ratio drifts.
10. **`CabinetSpec` proportions.** The preset heights, depths and internal volumes are worth a
    second pass against the makers' sheets while the enclosure is being touched — several
    `DERIVED` comments describe a subtraction (chassis, reverb tank) whose intermediate figure
    reads as the final one.

---

## Part 3 — Improving the cab model

Ranked by what each one buys, with the perceptual reason it is worth the work. This is the list
the request was really about.

| # | Change | What it buys | Where it lands |
|---|---|---|---|
| 1 | **Azimuthal cone modes** (see 1.8): two or three `cos(mφ)` modes, opposite phase on opposite flanks, zones split into halves | mic azimuth becomes audible; attacks the 2.5–5 kHz overshoot and the too-wide 300–600 Hz notch against the DynaCab IRs | `Motor::Zones`, `rebuildMicGeometry` |
| 2 | **Cone as a real surface**: 8–12 coaxial rings at true cone radius and depth, a separate surround ring (low velocity, its own second-order rolloff) and a domed dust cap, instead of three flat annuli | the close-mic comb is currently quantised to three setbacks (0.8/0.5/0.15 of the cone's depth); this decides *where* the peaks land, not just that there are some | `Motor`, `rebuildMicGeometry` |
| 3 | **Port losses** (see 1.3): wall attenuation ∝√f, mouth radiation resistance, level-dependent end loss, turbulence noise | kills the ~500 Hz hoot, adds the chuff and compression every bass cab has | `Enclosure::Port` |
| 4 | **Bl(x) reciprocity, asymmetric Bl/Kms, even Le(x), creep** (see 1.1, 1.2) | correct compression, second-harmonic distortion, DC offset | `Motor::step` |
| 5 | **Boundary reinforcement in the room**: real pressure doubling (+3 dB half-space → +6 dB corner) for wall and corner placement, per-surface absorption α(f), scattering coefficient | "corner versus free" is the biggest single placement cue a player hears and today it is only reflections | `Room::build`, `Physics::Rooms` |
| 6 | **Per-chamber enclosures**: the SVT-810's four sealed chambers, a combo's chassis as its own volume, a chamber grouping in the builder | the low-frequency alignment already agrees by accident (`V/n`), but the box modes and the cone-to-cone coupling do not | `Enclosure::derive`, `CabinetLayout` |
| 7 | **Lining/wadding** as a porous wall impedance, and raise `maxModes` to 24–32 (or move the interior to an FDTD/waveguide model) | dense, damped boxiness instead of one bump; a real "lined versus bare" control | `Enclosure` |
| 8 | **Structure-borne panel excitation**: drive `CabinetWalls` from the chassis force `Bl·I − mms·a`, three to five modes per panel, the back and the top, radiated to the room as well as to the close mic | the knock and the audible birch-versus-MDF difference are mechanical, not airborne; today a wall can only speak where the box pressure is large, which is the bottom octave | `CabinetWalls`, `Motor` (chassis force) |
| 9 | **Amplifier output impedance**: `V_terminal = V_src − I·Z_out` | damping factor changes the low-end alignment and the feel more than any single decibel; it is what valve amps do, and it is nearly free | `PhysicalCabinet::process` |
| 10 | **Baffle detail**: first-order (line-source) rolloff per edge, cabinet round-overs, the grille frame, and the counter-sunk speaker recess as a ~1 kHz cavity | the 1–2 kHz "in a box" colour and the actual shape of the baffle step | `EdgeTap`, `rebuildMicGeometry` |
| 11 | **Per-cone variation** (Fs, Sd, Bl spread ±2–3 % across a quad) | four real V30s are never coherent; smooths the 4x12's comb the way measured IRs are smooth | `rebuildMotors` |
| 12 | **Two-stage thermal model** (coil in seconds, magnet and top plate in minutes) with recovery | long-set power compression and the way a cabinet comes back after a loud passage; today it is one 5 s pole (`source/dsp/Motor.h:312`) | `Motor` |

Lower value, worth having eventually: an air-loading (radiation impedance) term on the cone so
the bottom octave sees its radiation mass; frequency-dependent microphone polar patterns (every
capsule here uses one `polar` for all frequencies, where real cardioids go omni at 20 Hz and
tighter at 10 kHz); and using `2J1(x)/x` for the capsule's own off-axis piston response instead
of the one-pole approximation at `source/dsp/PhysicalCabinet.cpp` (`zone.targetLp`). That
function already exists as `discAverage` in an anonymous namespace in `source/dsp/Enclosure.cpp`,
so it would have to move into `DspMath.h` (or `Physics`) to be shared — which is where it
belongs anyway.

### Suggested order

1. Items 1.1, 1.2 (one file, one test file, biggest honesty-per-line).
2. Items 1.7, 2.1–2.4 (cheap cleanups, no sound change, do them while the file is open).
3. Item 1.3 and its test — the bass cabinets improve immediately.
4. Item 1.5 then 1.6: raise the mode count, then decide whether each cone gets its own motor.
5. Item 1.8 (azimuthal modes) — the biggest single realism win for close miking.
6. Item 1.4 plus 5 in Part 3 — the room, together.
7. The rest as the mood takes you.

### Verification to build alongside

- **Golden curves.** `tests/dsp/EnclosureTests.cpp` already measures 1/24-octave roughness
  against its own third-octave average. Extend that idea into a small set of stored target
  curves (Fractal's DynaCab IRs of a Rectifier 4x12 with an SM57, an R-121 and a C414, six
  distances × six positions — the comparison `RESEARCH.md` describes) and assert a
  spectral-distance budget per position. That turns the current "the model has that shape" into
  something that fails when it stops having it. Beware the licensing of any stored curve: store
  derived bands, not samples.
- **A distortion budget.** THD and IMD against level, per speaker, so 1.1, 1.2, 3 and 9 can be
  verified rather than judged. `tests/dsp/SpeakerDriveTests.cpp` is the natural home.
- **An azimuth sweep**, once 1.8 exists (see above).
- **A room-level ratio test**, replacing the hand-measured `levelCalibration` (see 2.9).
- **Re-run `benchmarks/Benchmarks.cpp`** after anything in `PhysicalCabinet::process` — the
  cost table in `CLAUDE.md` says so, and items 1.6 and 1.8 both add per-sample work.

### Constraints to respect

- **Realtime**: nothing in `process` may allocate, lock, or call a transcendental in the sample
  loop. `tests/RealtimeTests.cpp` counts allocations with the controls being moved; keep it
  green. `Room::build` and `Enclosure::retune` run on the audio thread from `settle`, so they
  count.
- **Level**: `CabinetSpec::levelTrimDb` are measurements, not settings. Anything that moves a
  cabinet's level moves its trim — subtract the printed offset from the "every cabinet comes out
  at the same level" case and round to a tenth, as `CLAUDE.md` describes.
- **The no-backwards-compatibility rule**: `CLAUDE.md` says legacy paths are removed rather than
  kept. Changing `Le(x)`'s shape, or the zone count, or the port model, does not need a
  compatibility shim; it does need the docs and the trims updated in the same commit.
- **The tables are the interface.** `Physics` is `constexpr` on purpose so the picture and the
  sound cannot drift (see `Physics.h`). New parameters belong in the tables, not in the DSP.
