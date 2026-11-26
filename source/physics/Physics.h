#pragma once

#include "Alignment.h"
#include "Amplifiers.h"
#include "CabinetLayout.h"
#include "Cabinets.h"
#include "Constants.h"
#include "Diffraction.h"
#include "Drivers.h"
#include "Materials.h"
#include "Microphones.h"
#include "Rooms.h"

/**
    The physics the rest of this plugin is built on: what a speaker actually is, and what
    a microphone actually is, as numbers rather than as a captured impulse response.

    **The point of the plugin is that none of this is a profile.** A cabinet loader knows a
    speaker only as a curve it was once measured as; this knows it as a motor with a
    magnet, a coil and a mass on a spring, sitting in a box of air with a hole in it,
    radiating into a room that reflects. Move the microphone a centimetre and the answer
    changes because the geometry changed, not because a different measurement was chosen.

    The four layers, and where each one lives:

    - **Driver** -- Thiele/Small lumped parameters (`DriverSpec`) integrate the coil's
      electrical circuit against the cone's mass-spring-damper, so the low end, the
      impedance-driven damping and the excursion limit all come out of the same handful
      of numbers a driver's datasheet quotes.
    - **Cone** -- above a few hundred hertz the cone stops behaving as a piston and
      breaks up. `DriverSpec::breakupHz` and the mode ladder in PhysicalCabinet model
      that as a bank of resonances instead of a filter someone drew by ear.
    - **Cabinet** -- the enclosed air is a compliance, and (for ported boxes) the port is
      a mass on that compliance: a Helmholtz resonator, tuned by `tuningHz`. Baffle
      dimensions decide where the cones sit, so where the microphone starts to hear
      individual cones rather than one cabinet, and the note the panels ring at. The
      baffle step -- radiation turning from all-round into half-space -- is not modelled.
    - **Microphone** -- `MicSpec` is a capsule, not a curve. Its polar pattern comes from
      how much of it is pressure and how much is pressure *gradient*; the gradient part
      is also what makes it loud-mouthed up close (the proximity effect) and what makes a
      ribbon do it far more than a small-diaphragm condenser. Its body is an obstacle the
      sound diffracts around, which is the ripple every real microphone has in its top
      two octaves.

    Everything is constexpr, so the tables in these headers are also what the interface draws: the
    picture of the cabinet and the sound coming out of it are the same numbers, and
    cannot drift apart.
*/

/*  Everything above, in one include. Each header is one subject; include the one you
    need where that is all a file uses. */


