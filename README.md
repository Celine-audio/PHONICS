<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/icons/logo.svg">
    <img alt="Céline" src="docs/readme/logo-light.svg" width="200">
  </picture>
  <br><br>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/icons/phonics.svg">
    <img alt="PHONICS" src="docs/readme/phonics-light.svg" width="300">
  </picture>
</p>

<p align="center">
  <b>Physical guitar and bass cabinet simulator.</b><br>
  Speaker, microphone, and room solved in real time, with no impulse responses.
</p>

<p align="center">
  <a href="https://github.com/Celine-audio/PHONICS/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Celine-audio/PHONICS?color=7647c0&label=release"></a>
  <img alt="VST3, AU, CLAP, LV2" src="https://img.shields.io/badge/VST3%20·%20AU%20·%20CLAP%20·%20LV2-37364a">
  <img alt="macOS, Windows, Linux" src="https://img.shields.io/badge/macOS%20·%20Windows%20·%20Linux-37364a">
  <a href="COPYING"><img alt="AGPLv3" src="https://img.shields.io/badge/licence-AGPLv3-37364a"></a>
</p>

<p align="center">
  <a href="https://github.com/Celine-audio/PHONICS/releases/latest"><b>Download</b></a> ·
  <a href="https://celine-audio.github.io/CelineWebsite/">Website</a>
</p>

<p align="center">
  <img alt="PHONICS's editor in close view: 3D slanted 4x12 cabinet with three microphones on the left, mic sheet underneath, front and side cab builder on the right, and frequency response and speaker impedance along the bottom." src="docs/screenshots/interface.png" width="900">
</p>

<p align="center">
  <img alt="PHONICS's editor in room view with a custom 70 by 62 centimetre cabinet holding a 12, a 10, and an 8 inch speaker, stereo room microphones, and room parameters." src="docs/screenshots/builder.png" width="900">
</p>

## How it works

<table>
  <tr>
    <td align="center" width="33%">
      <img src="docs/readme/cabinet.svg" width="40" alt=""><br>
      <b>1 · Choose a cabinet</b><br>
      <sub>Pick from 17 guitar and bass presets (1×12 to 8×10) or build your own baffle.</sub>
    </td>
    <td align="center" width="33%">
      <img src="docs/readme/microphone.svg" width="40" alt=""><br>
      <b>2 · Place the mics</b><br>
      <sub>Position up to four close microphones on the cones and two room mics in the room.</sub>
    </td>
    <td align="center" width="33%">
      <img src="docs/readme/model.svg" width="40" alt=""><br>
      <b>3 · Shape &amp; play</b><br>
      <sub>Set power-amp damping, cone drive, and room acoustics.</sub>
    </td>
  </tr>
</table>

## Features

<table>
  <tr><td width="48" align="center"><img src="docs/readme/cabinet.svg" width="24" height="24" alt=""></td><td><b>17 cabinets, 7 panel boards</b></td><td>Guitar and bass cabs from 1×12 to 8×10, sealed or ported, straight or slanted, open or closed back, in birch, MDF, spruce, pine, or poplar.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/microphone.svg" width="24" height="24" alt=""></td><td><b>12 microphones</b></td><td>Dynamic, ribbon, and condenser capsules with proximity effect and off-axis response. Place up to four close mics on the baffle.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/room.svg" width="24" height="24" alt=""></td><td><b>A real room</b></td><td>Early reflections and a diffuse tail heard through stereo room mics. Freely place and angle the cabinet within the room.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/builder.svg" width="24" height="24" alt=""></td><td><b>Custom cab builder</b></td><td>Set enclosure dimensions and place 8", 10", 12", and 15" drivers and ports freely on the baffle.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/amp.svg" width="24" height="24" alt=""></td><td><b>Amp &amp; impedance</b></td><td>Models voice-coil inductance, cone excursion, breakup modes, and power-amp output impedance against the speaker's impedance curve.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/stems.svg" width="24" height="24" alt=""></td><td><b>Stems &amp; IR export</b></td><td>Route the main mix alongside six mono stem buses (Close 1 to 4, Room A and B), or export the cabinet as a WAV impulse response.</td></tr>
</table>

## Install

| | Formats |
|---|---|
| **macOS** 11+ | VST3 · AU · CLAP · LV2 |
| **Windows** | VST3 · CLAP · LV2 |
| **Linux** | VST3 · CLAP · LV2 |

On macOS, open the `.dmg` and drag each format onto the corresponding folder. On Windows, run the
`-Setup.exe` installer. The `.zip` files contain the individual files for installing by hand.

> [!NOTE]
> The builds are not code-signed, so Gatekeeper and SmartScreen will warn on first run.
> On macOS, clear each file you install with:
> ```bash
> xattr -d com.apple.quarantine <file_path>
> ```

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/VST.png">
    <img alt="VST Compatible. VST is a registered trademark of Steinberg Media Technologies GmbH" src="docs/logos/VST_2.png" height="78">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/AU-onwhite.svg">
    <img alt="Audio Units" src="docs/logos/AU.svg" height="78">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/CLAP-white.png">
    <img alt="CLAP" src="docs/logos/CLAP.svg" height="70">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/lv2_white.svg">
    <img alt="LV2" src="docs/logos/lv2_black.svg" height="52">
  </picture>
</p>

## Build

Needs **CMake 3.25+** and a **C++23** compiler. The submodules are required (JUCE, the
shared interface, the shared CMake modules and the CLAP wrapper):

```bash
git clone --recursive https://github.com/Celine-audio/PHONICS.git
cmake -B Builds -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

If you cloned without `--recursive`, run `git submodule update --init --recursive`.
Add `-G Ninja` if available. On macOS, `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` builds a
universal binary.

Built on [JUCE](https://juce.com) 9, with the build system derived from
[Pamplejuce](https://github.com/sudara/pamplejuce) and CLAP from
[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions).

## Licence

<img alt="Licensed under the GNU AGPL v3" src="docs/logos/AGPLv3.svg" height="48" align="right">

PHONICS is free software under the [GNU AGPL v3](COPYING), inherited from JUCE's free licence.
The full notices are in [`LICENSE`](LICENSE) and [`THIRD-PARTY-NOTICES`](THIRD-PARTY-NOTICES),
and in the plugin under **Settings → About**.

Using it costs nothing and obliges nothing. The audio you record and the impulse responses
you export are yours. You may fork and modify it, provided you do so under the AGPLv3.

Provided as-is, without warranty of any kind. PHONICS aims to model speaker, microphone, and room
acoustics faithfully but makes no guarantee about the accuracy of its simulations.

**AI disclosure.** PHONICS contains no AI. AI assistants were used alongside the authors
during development. PHONICS remains the authors' work.

<details>
<summary><b>Credits</b></summary>

- Build system derived from [Pamplejuce](https://github.com/sudara/pamplejuce), © 2022 Sudara Williams, MIT
- Icons from [Font Awesome Free](https://fontawesome.com), © Fonticons, Inc., under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- Typeface [Inter](https://github.com/rsms/inter), © 2016 The Inter Project Authors, under the SIL OFL 1.1
- Typefaces [Jura](https://github.com/ossobuffo/jura),
  [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) and
  [Nico Moji](https://fonts.google.com/specimen/Nico+Moji), under the SIL OFL 1.1
- VST® is a registered trademark of Steinberg Media Technologies GmbH

</details>
