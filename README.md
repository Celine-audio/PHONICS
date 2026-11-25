<p align="center">
  <img src="docs/icons/phonics.svg" alt="" width="56" height="56">
</p>

<h1 align="center">PHONICS</h1>

<p align="center">
  A guitar and bass cabinet that is solved, not sampled.<br>
  Speaker, microphone and room as a physical model. No impulse responses.
</p>

<p align="center">
  <img alt="Version 1.0.0" src="https://img.shields.io/badge/version-1.0.0-9761dc?style=flat-square">
  <img alt="Licence AGPL-3.0" src="https://img.shields.io/badge/licence-AGPL--3.0-262626?style=flat-square">
  <img alt="Windows, macOS, Linux" src="https://img.shields.io/badge/Windows%20·%20macOS%20·%20Linux-262626?style=flat-square">
  <img alt="VST3, AU, LV2, CLAP" src="https://img.shields.io/badge/VST3%20·%20AU%20·%20LV2%20·%20CLAP-262626?style=flat-square">
</p>

<p align="center">
  <img src="docs/screenshots/interface.png" alt="The PHONICS window: microphone and room on the left, the cabinet on the right" width="1000">
</p>

## What's inside

<table>
  <tr>
    <td width="33%" valign="top">
      <img src="docs/icons/cabinet.svg" alt="" width="28"><br>
      <b>9 cabinets</b><br>
      1x12 to 8x10, level-matched. Six 12" speakers, four panel woods, open or closed back.
    </td>
    <td width="33%" valign="top">
      <img src="docs/icons/microphone.svg" alt="" width="28"><br>
      <b>9 microphones</b><br>
      Dynamic, ribbon and condenser capsules. Drag the mic across the cone; distance in centimetres.
    </td>
    <td width="33%" valign="top">
      <img src="docs/icons/room.svg" alt="" width="28"><br>
      <b>A real room</b><br>
      Early reflections and a diffuse tail, heard through a room mic. Corner, wall or free.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <img src="docs/icons/builder.svg" alt="" width="28"><br>
      <b>Build your own</b><br>
      Set the box size, then drag 8", 10", 12" and 15" speakers onto the baffle. Mix sizes freely.
    </td>
    <td valign="top">
      <img src="docs/icons/model.svg" alt="" width="28"><br>
      <b>Solved, not captured</b><br>
      Coil, cone, box, port and breakup modes run in real time. Loud notes compress like a speaker.
    </td>
    <td valign="top">
      <img src="docs/icons/cpu.svg" alt="" width="28"><br>
      <b>Light on CPU</b><br>
      A 4x12 with the room on uses under 2% of one core at 48 kHz.
    </td>
  </tr>
</table>

## The cab builder

<p align="center">
  <img src="docs/screenshots/builder.png" alt="A custom 70 by 62 centimetre cabinet holding a 12, a 10 and an 8 inch speaker" width="1000">
</p>

## Install

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/VST.png">
    <img alt="VST Compatible" src="docs/logos/VST_2.png" height="56">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/AU-onwhite.svg">
    <img alt="Audio Units" src="docs/logos/AU.svg" height="56">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/lv2_white.svg">
    <img alt="LV2" src="docs/logos/lv2_black.svg" height="40">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/CLAP-white.png">
    <img alt="CLAP" src="docs/logos/CLAP.svg" height="52">
  </picture>
</p>

> [!NOTE]
> Not code-signed yet. On macOS (11 or newer), clear the quarantine flag after copying:
>
> ```bash
> xattr -d com.apple.quarantine <file>
> ```

## Build

CMake 3.25+ and a C++23 compiler.

```bash
git clone --recursive https://github.com/Celine-audio/PHONICS.git
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

## Licence

<img alt="GNU AGPL v3" src="docs/logos/AGPLv3.svg" height="40">

Free and open source under the [GNU AGPL v3](COPYING), inherited from [JUCE](https://juce.com). Full notices in [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES). Provided as is, without warranty.

<sub>
Build system from <a href="https://github.com/sudara/pamplejuce">Pamplejuce</a> (MIT) · CLAP via <a href="https://github.com/free-audio/clap-juce-extensions">clap-juce-extensions</a> · icons from <a href="https://fontawesome.com">Font Awesome Free</a> (<a href="https://creativecommons.org/licenses/by/4.0/">CC BY 4.0</a>) · typefaces Jura, JetBrains Mono, Inter and Nico Moji (SIL OFL 1.1) · VST® is a registered trademark of Steinberg Media Technologies GmbH · PHONICS contains no AI; AI assistants were used alongside the authors during development.
</sub>

<p align="center"><sub>© 2026 Céline Audio</sub></p>
