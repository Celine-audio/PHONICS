# Loudspeaker Physics, Microphone Emulation, and Room Reflections

## Question

A curated, evidence-backed bibliography of papers, studies, and books covering three linked areas: how loudspeakers physically behave and are modeled, how microphones are physically characterized and emulated in software, and how room reflections are simulated and perceived.

## Executive Summary

1. **Loudspeaker physics is modeled in three stacked layers.** Lumped-parameter Thiele/Small models capture the linear electro-mechanical behavior; Klippel-type large-signal modeling captures nonlinearities (Bl(x), Kms(x), inductance); and FEM/BEM vibro-acoustic simulation captures cone breakup and directivity that lumped models cannot.
2. **Directivity is now a first-class science, not a datasheet footnote.** Full 3D radiation "balloon" measurement, databases of polar radiation, waveguide theory (Geddes), and even deep-learning inpainting of sparse polar data are active research areas.
3. **Microphone emulation has moved past static EQ curves.** Early mic modellers used one linear impulse response; current research uses dynamic convolution, transformer-based virtual-microphone estimation, many-to-many neural device conversion, and physical broadband models that include proximity effect and diffraction.
4. **Room reflection simulation still rests on the 1979 image source method (Allen & Berkley), but neural methods now surround it**: fast neural diffuse-RIR generators, physics-informed neural acoustic fields, and differentiable feedback delay networks.
5. **Perception research (Toole, Lokki, Bech) shows early reflections are not simply noise**: their direction, level, and delay measurably change perceived timbre and spatial impression, which is why emulating a room's early reflections separately from its reverberant tail matters.
6. **The whole chain is converging**: recent work virtualizes speaker, room, and microphone together as transfer-path models, so a "virtual mic in a virtual room listening to a virtual speaker" is an increasingly tractable research target.

## Methodology

- Searches covered web and academic sources (AES E-Library, JASA, IEEE Xplore, arXiv, Springer, DAFx/ISMA proceedings, university repositories).
- Angles: loudspeaker electro-mechanical modeling and directivity; microphone physics, calibration, and emulation; room impulse response synthesis and reflection perception.
- Priority given to primary sources (peer-reviewed journals, conference papers, standards, books) over forum and vendor content.
- Limitations: some classic papers sit behind the AES paywall and were identified via E-Library abstract pages; a few PDFs are author- or lab-hosted reprints whose pagination may differ from the official versions.

## Findings

### 1. Loudspeaker physics behavior

**Lumped-parameter and nonlinear modeling**

- [Thiele/Small papers anthology (compiled PDF)](https://by-rutgers.nl/PDFiles/Thiele%20-%20Small-parameters.pdf): A.N. Thiele (1971) and R.H. Small (1972-73) founded modern driver modeling with the small-signal lumped parameters (Fs, Qts, Vas, etc.) that every driver datasheet still uses.
- [Loudspeaker Nonlinearities: Causes, Parameters, Symptoms (Klippel)](https://klippel.cn/fileadmin/klippel/Files/Know_How/Literature/Papers/Loudspeaker%20Nonlinearities_Causes%2CParameters%2CSymptoms_06.pdf): the standard reference for large-signal behavior, defining the position-dependent parameters (force factor Bl(x), stiffness Kms(x), voice-coil inductance Le(x)) that cause distortion and compression at high excursion.
- [Regular signal distortion caused by design (Klippel & Werner)](https://www.klippel.de/fileadmin/klippel/Files/Know_How/Literature/Papers/Loudspeaker%20regular%20signal%20distortion%20caused%20by%20design_part%201_Klippel_Werner.pdf): how design choices (voice coil geometry, suspension) map to specific distortion symptoms.

**Directivity and radiation behavior**

- [Acoustic Waveguide Theory (Geddes, AES E-Library)](https://www.aes.org/publications/elibrary-page/?id=6998): the theoretical basis for controlled, constant directivity via waveguide horn loading.
- [Directivity paper (Geddes & Lee)](https://www.gedlee.com/Papers/directivity.pdf): the authors' treatment of why flat on-axis response plus smooth directivity (not just on-axis) predicts listener preference.
- [A Database of Loudspeaker Polar Radiation Measurements (AES)](https://www.aes.org/publications/elibrary-page/?id=17906): a reference dataset of full polar/balloon measurements for simulation work.
- [Acoustic inpainting of loudspeaker radiation balloons from sparse polar data using deep learning (JASA, 2021)](https://pubs.aip.org/asa/jasa/article/160/4/3428/3407264/Acoustic-inpainting-of-loudspeaker-radiation): reconstructing full 3D directivity from a few measured angles with neural networks.
- [Metrics for constant directivity (AES Convention Paper 9501, Princeton 3D3A Lab)](https://oar.princeton.edu/bitstream/88435/pr1bz9h/1/Metrics%20for%20constant%20directivity.pdf): proposed metrics that weight off-axis behavior the way listeners actually do.

**Vibro-acoustic simulation (cone breakup, materials)**

- [A multi-physical loudspeaker model including breakup membrane modes (ISMA 2016)](https://past.isma-isaac.be/downloads/isma2016/papers/isma2016_0579.pdf): coupled electro-mechanical-acoustic FEM that predicts cone breakup modes.
- [Coupled FEM-BEM-LPM framework for 3D vibro-acoustic modelling of a driver with model order reduction (DAGA 2026)](https://pub.dega-akustik.de/DAGA_2026/files/upload/paper/400.pdf): state of the art in combining finite, boundary element, and lumped-parameter models.
- [LoudPy: an open-source Python FEM tool for electro-vibroacoustic loudspeaker simulation (Forum Acusticum 2026)](https://dael.euracoustics.org/confs/fa2026/data/articles/000226.pdf): a reproducible open-source route if you want to run driver simulation yourself.
- [Identification of frequency-dependent cone material parameters using inverse FEM (U. Málaga thesis)](https://www.multiphysics.uma.es/wp-content/uploads/2026/07/MT_Document_Alexander_Ramirez_compressed.pdf): material parameter identification that feeds breakup simulations.

### 2. Microphone physics and emulation

**Physical behavior (what an emulator must reproduce)**

- [Proximity Effect Frequency Characteristics of Directional Microphones (AES E-Library)](https://www.aes.org/publications/elibrary-page/?id=9261): the classic treatment of the bass boost caused by directionality at short source distances.
- [Understanding the Transfer Functions of Directional Condenser Microphones in Response to Different Sound Sources (AES E-Library)](https://www.aes.org/publications/elibrary-page/?id=8380): shows that a microphone's response is not one curve but depends on the source (point source vs plane wave, distance, angle).
- [Listening broadband physical model for microphones (arXiv 2024)](https://arxiv.org/pdf/2401.02164.pdf): a physical broadband model of microphone behavior as a first step toward virtual mics.
- [Revisiting proximity effect using broadband signals (arXiv 2024)](https://arxiv.org/pdf/2401.14410v1): modern re-measurement of proximity effect with real program material rather than sine sweeps.
- [Microphone proximity effect and condenser capsule design (AES E-Library)](https://www.aes.org/publications/elibrary-page/?id=22546): links the effect to capsule geometry and port design.
- [Modeling and simulation of a condenser microphone (ScienceDirect)](https://www.sciencedirect.com/science/article/pii/S0924424707008977): full electro-acoustic FEM of a condenser capsule, useful ground truth for emulator design.

**Emulation techniques**

- [On the Virtualization of Audio Transducers (Sensors, 2023)](https://www.mdpi.com/1424-8220/23/11/5258): Politecnico di Milano survey and framework paper on virtualizing both microphones and loudspeakers, including how room and placement interact with the transducer. The best single entry point for the speaker + room + microphone emulation chain.
- [Transformer-Based Virtual Microphone Estimator (IEEE, 2024)](https://ieeexplore.ieee.org/document/10770487): neural estimation of what a target microphone would have captured from a reference mic signal.
- [Unified Microphone Conversion: Many-to-Many Device Mapping via Feature-wise Linear Modulation (arXiv 2024)](https://arxiv.org/abs/2410.18322v1): one neural model that converts between many microphone types rather than training separate pairs.
- [Evaluation of the Dynamic Convolution Principle for Simulating Nonlinear Audio Equipment (Martynyuk, IEM Wien, 2012)](https://smartaudio.org/DinamicConvolution-Final-LoRes.pdf): rigorous evaluation of level-dependent (dynamic) convolution, the technique behind hardware and transducer modellers that switch IRs by signal level.
- [Modeling the Impulse Response of Higher-Order Microphone Arrays using Differentiable Feedback Delay Networks (DAFx 2025)](https://www.dafx.de/paper-archive/2025/DAFx25_paper_12.pdf): differentiable DSP modeling of microphone array impulse responses, a building block for array and ambisonic mic emulation.
- [Artificial Neural Networks for Real-Time Digital Emulation of Guitar Speaker Cabinet IRs (KMUTNB journal)](https://ph01.tci-thaijo.org/index.php/kmutnb-journal/article/view/256926): real-time neural emulation of speaker cabinets, i.e. the speaker side of guitar amp/speaker emulation.

**Measurement and calibration standards (for characterizing mics accurately)**

- [IEC 61094 series overview (measurement microphones)](https://tnlab.org/en/bs-en-61094-electroacoustics-measurement-microphones-standard-series/): the standard family defining measurement microphone calibration (pressure, free-field comparison methods).
- [Practical implementation of free-field comparison calibration per IEC 61094-8 (DTU)](https://backend.orbit.dtu.dk/ws/portalfiles/portal/18214573/Internoise2012_FreeFieldComparison.pdf): how labs actually calibrate free-field microphone response.

### 3. Room reflections

**Perception: what reflections do to what we hear**

- [Loudspeakers and Rooms for Sound Reproduction: A Scientific Review (Toole, JAES 2006)](https://www.wghwoodworking.com/audio/loudspeakers_and_rooms_for_sound_reproduction.pdf): the foundational review of how room reflections, loudspeaker directivity, and seated response interact in small rooms; basis of his book [Sound Reproduction (Routledge)](https://www.routledge.com/Sound-Reproduction-The-Acoustics-and-Psychoacoustics-of-Loudspeakers-Rooms-and-Headphones/Toole-Olive-Welti/p/book/9781032761930).
- [A study on the benefit of lateral early reflections (Aalto)](https://research.cs.aalto.fi/acoustics/virtual-acoustics/research/sensory-evaluation-of-concert-hall-acoustics/81-paper-4.html): why side-wall early reflections are beneficial for spaciousness in halls.
- [Perceptual Consequences of Direction and Level of Early Reflections in a Chamber Music Hall (Gomes, Meyer-Kahlen, Lachenmayr, Lokki, 2022)](https://acris.aalto.fi/ws/portalfiles/portal/82500975/Gomes_et_al._2022_Perceptual_Consequences_of_Direction_and_Level_of_.pdf): controlled listening tests quantifying how reflection direction/level changes perceived timbre and space.
- [The effect of early reflections on perceived timbre, analyzed with an auditory model](https://www.academia.edu/56452350/The_effect_of_early_reflections_on_perceived_timbre_analyzed_with_an_auditory_model): auditory-model-based analysis of reflection-induced timbre coloration.
- [Sound rendering with early reflections extracted from a measured spatial room impulse response (I3DA 2021)](https://ieeexplore.ieee.org/document/9610900): methods to separate early reflections from a measured spatial RIR and re-render them parametrically.

**Simulation: from image sources to neural fields**

- [Image method for efficiently simulating small-room acoustics (Allen & Berkley, JASA 1979)](https://jontalle.web.engr.illinois.edu/Public/Allen/PDFs/AllenBerkley79.pdf): the single most-cited paper in room simulation; every shoebox RIR generator descends from it.
- [Spatial extrapolation of early RIRs using sparse equivalent sources and the image source method (Applied Acoustics, 2021)](https://www.sciencedirect.com/science/article/pii/S0003682X21001201): extending measured early reflections to a listening area.
- [Auralization: Fundamentals of Acoustics, Modelling, Simulation (Vorländer, Springer, 2nd ed. 2020)](https://link.springer.com/book/10.1007/978-3-030-51202-6): the standard textbook covering room reflection physics, RIR simulation, and rendering the result audibly.
- [Fast-RIR: Fast neural diffuse room impulse response generator (ICASSP 2022)](https://arxiv.org/abs/2110.04057v1): neural generation of full RIRs from room parameters in seconds.
- [Physics-informed direction-aware neural acoustic fields (arXiv 2025)](https://arxiv.org/pdf/2507.06826): neural field RIR interpolation with physical constraints.
- [Explicit context-driven neural acoustic modeling for high-fidelity RIR generation (arXiv 2025)](https://arxiv.org/abs/2509.15210v1): recent state of the art in controllable neural RIR synthesis.
- [Fully reversing the shoebox image source method: from impulse responses to room parameters (arXiv 2024)](https://arxiv.org/pdf/2405.03385): the inverse problem, recovering geometry from measured RIRs.

**Reverberation modeling (the tail after the early reflections)**

- [Circulant and Elliptic Feedback Delay Networks for Artificial Reverberation (Rocchesso & Smith, IEEE 1997)](https://ieeexplore.ieee.org/document/554269): the paper that generalized Schroeder's reverberators into the FDN formalism used in modern algorithmic reverb.
- [History of FDNs for artificial reverberation (J.O. Smith, Stanford CCRMA)](https://ccrma.stanford.edu/~jos/smithbook/History_FDNs_Artificial_Reverberation.html): concise history from Schroeder (1962) to FDNs.
- [Spatial Impulse Response Rendering I: Analysis and Synthesis (Merimaa & Pulkki, AES 2004)](https://www.aes.org/publications/elibrary-page/?id=13401): decomposing a measured spatial RIR into directional energy flows for re-synthesis over arbitrary loudspeaker layouts.
- [Allpass Feedback Delay Networks (arXiv 2020)](https://arxiv.org/abs/2007.07337v2): modern FDN design for reverberation with controllable density and color.

## How the Three Areas Connect

A microphone recording in a room is the convolution chain **source → speaker radiation balloon (directivity) → room transfer path (early reflections + diffuse tail) → microphone response (angle- and distance-dependent)**. Emulating "a recording" therefore requires all three models: the speaker's off-axis energy determines what the walls receive, the room reflections determine the energy the microphone receives off-axis, and the microphone's own polar pattern and proximity response filter all of it. The Sensors 2023 virtualization paper above is the most complete published treatment of this chain; the neural RIR and virtual-microphone papers supply interchangeable modules for each stage.

## Source Notes

| Source | Credibility | Last updated |
| --- | --- | --- |
| [Thiele/Small papers anthology (by-rutgers.nl reprint)](https://by-rutgers.nl/PDFiles/Thiele%20-%20Small-parameters.pdf) | 5/5 | 1971-1973 (reprint) |
| [Klippel: Loudspeaker Nonlinearities, Causes, Parameters, Symptoms](https://klippel.cn/fileadmin/klippel/Files/Know_How/Literature/Papers/Loudspeaker%20Nonlinearities_Causes%2CParameters%2CSymptoms_06.pdf) | 5/5 | 2006 |
| [Klippel & Werner: Signal distortion caused by design](https://www.klippel.de/fileadmin/klippel/Files/Know_How/Literature/Papers/Loudspeaker%20regular%20signal%20distortion%20caused%20by%20design_part%201_Klippel_Werner.pdf) | 5/5 | - |
| [Geddes: Acoustic Waveguide Theory (AES)](https://www.aes.org/publications/elibrary-page/?id=6998) | 4/5 | - |
| [Geddes & Lee: directivity paper (author-hosted)](https://www.gedlee.com/Papers/directivity.pdf) | 4/5 | - |
| [AES: Database of Loudspeaker Polar Radiation Measurements](https://www.aes.org/publications/elibrary-page/?id=17906) | 4/5 | - |
| [JASA: Acoustic inpainting of loudspeaker radiation balloons](https://pubs.aip.org/asa/jasa/article/160/4/3428/3407264/Acoustic-inpainting-of-loudspeaker-radiation) | 5/5 | 2021 |
| [Princeton 3D3A: Metrics for constant directivity (AES 9501)](https://oar.princeton.edu/bitstream/88435/pr1bz9h/1/Metrics%20for%20constant%20directivity.pdf) | 4/5 | - |
| [ISMA 2016: multi-physical loudspeaker model with breakup modes](https://past.isma-isaac.be/downloads/isma2016/papers/isma2016_0579.pdf) | 4/5 | 2016 |
| [DAGA 2026: coupled FEM-BEM-LPM driver modelling](https://pub.dega-akustik.de/DAGA_2026/files/upload/paper/400.pdf) | 4/5 | 2026 |
| [Forum Acusticum 2026: LoudPy open-source FEM loudspeaker tool](https://dael.euracoustics.org/confs/fa2026/data/articles/000226.pdf) | 4/5 | 2026 |
| [U. Málaga: inverse-FEM cone material identification (thesis)](https://www.multiphysics.uma.es/wp-content/uploads/2026/07/MT_Document_Alexander_Ramirez_compressed.pdf) | 3/5 | 2026 |
| [AES E-Library 9261: Proximity effect of directional microphones](https://www.aes.org/publications/elibrary-page/?id=9261) | 5/5 | - |
| [AES E-Library 8380: Transfer functions of directional condenser mics](https://www.aes.org/publications/elibrary-page/?id=8380) | 5/5 | - |
| [AES E-Library 22546: Proximity effect and capsule design](https://www.aes.org/publications/elibrary-page/?id=22546) | 5/5 | - |
| [arXiv: Listening broadband physical model for microphones](https://arxiv.org/pdf/2401.02164.pdf) | 4/5 | 2024 |
| [arXiv: Revisiting proximity effect using broadband signals](https://arxiv.org/pdf/2401.14410v1) | 4/5 | 2024 |
| [ScienceDirect: Modeling and simulation of a condenser microphone](https://www.sciencedirect.com/science/article/pii/S0924424707008977) | 4/5 | - |
| [Sensors (MDPI): On the Virtualization of Audio Transducers](https://www.mdpi.com/1424-8220/23/11/5258) | 4/5 | 2023-06-01 |
| [IEEE: Transformer-Based Virtual Microphone Estimator](https://ieeexplore.ieee.org/document/10770487) | 4/5 | 2024 |
| [arXiv: Unified Microphone Conversion (FiLM)](https://arxiv.org/abs/2410.18322v1) | 4/5 | 2024 |
| [Martynyuk (IEM Wien): Evaluation of the dynamic convolution principle (thesis)](https://smartaudio.org/DinamicConvolution-Final-LoRes.pdf) | 3/5 | 2012 |
| [DAFx 2025: Differentiable FDN modeling of mic-array IRs](https://www.dafx.de/paper-archive/2025/DAFx25_paper_12.pdf) | 4/5 | 2025 |
| [KMUTNB journal: Real-time neural emulation of speaker cabinet IRs](https://ph01.tci-thaijo.org/index.php/kmutnb-journal/article/view/256926) | 3/5 | - |
| [TNLab: IEC 61094 measurement microphone standards overview](https://tnlab.org/en/bs-en-61094-electroacoustics-measurement-microphones-standard-series/) | 3/5 | - |
| [DTU: IEC 61094-8 free-field comparison calibration](https://backend.orbit.dtu.dk/ws/portalfiles/portal/18214573/Internoise2012_FreeFieldComparison.pdf) | 4/5 | 2012 |
| [Toole (JAES): Loudspeakers and Rooms, a Scientific Review](https://www.wghwoodworking.com/audio/loudspeakers_and_rooms_for_sound_reproduction.pdf) | 5/5 | 2006 |
| [Routledge: Toole, Sound Reproduction (book)](https://www.routledge.com/Sound-Reproduction-The-Acoustics-and-Psychoacoustics-of-Loudspeakers-Rooms-and-Headphones/Toole-Olive-Welti/p/book/9781032761930) | 5/5 | - |
| [Aalto: study on the benefit of lateral early reflections](https://research.cs.aalto.fi/acoustics/virtual-acoustics/research/sensory-evaluation-of-concert-hall-acoustics/81-paper-4.html) | 4/5 | - |
| [Gomes et al. (Aalto): Perceptual consequences of early reflection direction and level](https://acris.aalto.fi/ws/portalfiles/portal/82500975/Gomes_et_al._2022_Perceptual_Consequences_of_Direction_and_Level_of_.pdf) | 4/5 | 2022 |
| [Academia.edu: early reflections and perceived timbre, auditory model analysis](https://www.academia.edu/56452350/The_effect_of_early_reflections_on_perceived_timbre_analyzed_with_an_auditory_model) | 3/5 | - |
| [IEEE (I3DA 2021): Early reflections extracted from a measured spatial RIR](https://ieeexplore.ieee.org/document/9610900) | 4/5 | 2021 |
| [Allen & Berkley (JASA): Image method for small-room acoustics](https://jontalle.web.engr.illinois.edu/Public/Allen/PDFs/AllenBerkley79.pdf) | 5/5 | 1979 |
| [Applied Acoustics: spatial extrapolation of early RIRs (equivalent sources + ISM)](https://www.sciencedirect.com/science/article/pii/S0003682X21001201) | 4/5 | 2021 |
| [Springer: Vorländer, Auralization (book, 2nd ed.)](https://link.springer.com/book/10.1007/978-3-030-51202-6) | 5/5 | 2020 |
| [arXiv/ICASSP: Fast-RIR neural diffuse RIR generator](https://arxiv.org/abs/2110.04057v1) | 4/5 | 2022 |
| [arXiv: Physics-informed direction-aware neural acoustic fields](https://arxiv.org/pdf/2507.06826) | 4/5 | 2025 |
| [arXiv: Explicit context-driven neural acoustic modeling for RIR generation](https://arxiv.org/abs/2509.15210v1) | 4/5 | 2025 |
| [arXiv: Fully reversing the shoebox image source method](https://arxiv.org/pdf/2405.03385) | 4/5 | 2024 |
| [IEEE: Rocchesso & Smith, Circulant and Elliptic FDNs](https://ieeexplore.ieee.org/document/554269) | 5/5 | 1997 |
| [CCRMA (J.O. Smith): History of FDNs for artificial reverberation](https://ccrma.stanford.edu/~jos/smithbook/History_FDNs_Artificial_Reverberation.html) | 4/5 | - |
| [AES: Merimaa & Pulkki, Spatial Impulse Response Rendering I](https://www.aes.org/publications/elibrary-page/?id=13401) | 5/5 | 2004 |
| [arXiv: Allpass Feedback Delay Networks](https://arxiv.org/abs/2007.07337v2) | 4/5 | 2020 |

Caveats: arXiv entries are preprints whose claims may still change before peer review. Vendor- and lab-hosted PDFs (Klippel, Geddes, Allen) are author reprints; official versions live in JAES/AES E-Library. The IEC 61094 overview page is a third-party summary, not the standard text itself.

## Data sources

The numbers the model is built from, where each came from, and what was not found. Read on
2026-11-25. Each entry in `source/physics/Drivers.h` and `source/physics/Microphones.h` says the same
in its own comment, figure by figure: PUBLISHED (as printed by the maker), DERIVED (from published
figures), CURVE (read off the maker's response curve) or ESTIMATE (not published; chosen to sit
with what is).

### Speakers

| Model in PHONICS | Speaker | What the maker publishes | Source |
| --- | --- | --- | --- |
| Vintage | Celestion Vintage 30, UK made (Ipswich), 8 ohm | Fs 75 Hz, Re 7.3 ohm, 100 dB, 70 Hz-5 kHz, 60 W, 50 oz ceramic magnet, response curve -- the same on Celestion's page and on Mesa's for the UK unit Mesa fits to its Rectifiers | [celestion.com/products/vintage-30](https://celestion.com/products/vintage-30) and its PDF; [store.mesaboogie.com, V30 UK made](https://store.mesaboogie.com/products/speaker-12-celestion-vintage-30-uk-made.html) |
| Greenback | Celestion G12M Greenback, 8 ohm | Fs 75 Hz, Re 6.7 ohm, 98 dB, 75 Hz-5 kHz | [celestion.com/product/g12m-greenback](https://celestion.com/product/g12m-greenback/) |
| Creamback | Celestion G12M-65 Creamback, 8 ohm | Fs 75 Hz, Re 6.7 ohm, 97 dB, 75 Hz-5 kHz | [celestion.com/product/g12m-65-creamback](https://celestion.com/product/g12m-65-creamback/) |
| Stage | Celestion G12K-100, 8 ohm | Fs 85 Hz, Re 7.0 ohm, 99 dB | celestion.com, G12K-100 page |
| American | Jensen C12N, 8 ohm | Full Thiele-Small set: Fs 113 Hz, Re 6.05 ohm, Le 0.9 mH, Qms 7.52, Qes 1.25, Qts 1.02, Mms 29.9 g, Cms 66 µm/N, Sd 490.9 cm², Vas 22.6 L, Bl 10.46 Tm, Xmax ±1 mm, 97.7 dB | [jensentone.com/vintage-ceramic/c12n](https://www.jensentone.com/vintage-ceramic/c12n) |
| Blue | Celestion Blue (the Alnico Blue, T.530, in the Vox AC30), 8 ohm | Fs 75 Hz, Re 6.4 ohm, 100 dB, 75 Hz-5 kHz, 15 W | [celestion.com/product/celestion-blue](https://celestion.com/product/celestion-blue/) |
| Blackface | Jensen C12K, 8 ohm (Fender '65 Deluxe and Twin Reverb reissues) | Full set: Fs 115 Hz, Re 6.75 ohm, Le 0.84 mH, Qms 16.4, Qes 0.90, Qts 0.82, Mms 33.4 g, Cms 57 µm/N, Sd 490.9 cm², Vas 19.6 L, Bl 13.7 Tm, Xmax ±1 mm, 99 dB | [jensentone.com/vintage-ceramic/c12k](https://www.jensentone.com/vintage-ceramic/c12k) |
| Deep 10 | Eminence Legend BP102, 8 ohm | Full set: Fs 35 Hz, Re 5.59 ohm, Le 0.83 mH, Qms 5.36, Qes 0.47, Qts 0.43, Vas 91.2 L, Cms 0.54 mm/N, Bl 10 Tm, Mms 38 g, Xmax 6.2 mm, Sd 334.5 cm², 91.8 dB, 40 Hz-2 kHz, response curve (a peak at 1.6 kHz, 17 dB down by 3 kHz). A retailer, not Eminence, calls it the SVT-810E's replacement; at 8 ohm and that dark it is not what an 810E is built from | Eminence datasheet `LEGEND_BP102-8.pdf` (toutlehautparleur.com); [eminence.com/products/legend_bp102](https://eminence.com/products/legend_bp102) |
| Classic 10 | Eminence Legend B810, 32 ohm | Full set: Fs 52 Hz, Re 27.5 ohm, Le 2.72 mH, Qms 13.91, Qes 0.68, Qts 0.65, Vas 66.4 L, Cms 0.39 mm/N, Bl 17.7 Tm, Mms 24 g, Xmax 4.7 mm, Sd 350.1 cm², 92.7 dB, 49 Hz-5.1 kHz, 150 W, 2 in coil, response curve. Sold as "a perfect replacement for your 8x10 cabinet": the SVT-810E is 4 ohm or two halves of 8, eight 32 ohm tens in parallel, 58 Hz-5 kHz and 2 in coils by Ampeg's manual | [eminence.com/products/legend_b810](https://eminence.com/products/legend_b810), read 2026-11-27 |
| Vintage 8 | Jensen C8R, 8 ohm | Full set: Fs 126 Hz, Re 6.73 ohm, Le 0.43 mH, Qms 10.29, Qes 2.18, Qts 1.8, Mms 9 g, Cms 176 µm/N, Sd 213.8 cm², Vas 11.4 L, Bl 4.7 Tm, Xmax ±1 mm, 93 dB | [jensentone.com/vintage-ceramic/c8r](https://www.jensentone.com/vintage-ceramic/c8r) |
| Bass 10 | Eminence Legend B102, 8 ohm | Full set (rev. 2005 sheet): Fs 48 Hz, Re 6.89 ohm, Le 0.67 mH, Qms 5.31, Qes 0.42, Qts 0.39, Vas 65 L, Cms 0.40 mm/N, Bl 11.8 Tm, Mms 28 g, Xmax 3.0 mm, Sd 344.9 cm², 93 dB, 44 Hz-4 kHz, response curve | Eminence datasheet `LEGEND_B102-8.pdf` (as hosted by retailers; the eminence.com URLs tried returned 404) |
| Bass 15 | Eminence Legend B15, 8 ohm | Full set (form 96180): Fs 40 Hz, Re 6.55 ohm, Le 0.51 mH, Qes 0.47, Qms 11.44, Qts 0.45, Vas 215.1 L, Cms 0.21 mm/N, Bl 16.2 Tm, Mms 74 g, Sd 856.34 cm², 102 dB, 48 Hz-4 kHz, Xmax printed as 0.3 mm, response curve | [pispeakers.com/Components/LegendB15.pdf](https://pispeakers.com/Components/LegendB15.pdf) |

What is not published, and so is an estimate: the Celestions' Mms, Qts, Le, Bl and Xmax (Celestion
prints only Fs, Re and sensitivity on its pages); every speaker's breakup
frequency, breakup Q and top roll-off, except where they are read off a printed curve (the
Vintage 30, the B102, the B810 and the B15). The B810's were fitted to Eminence's plot by running
the motor alone into the far field (its breakup at 2.5 kHz, Q 5, the presence 7 dB, the roll-off
4.8 kHz, the surround's dip at 1.95 kHz and the cap's notch at 6.8 kHz): within 2.9 dB RMS of the
plot from 1.5 to 7 kHz, most of the rest the cone's fine structure, which is the model's own. The B15's printed Xmax of 0.3 mm is taken as 3 mm, which is what
the B102 prints on the same series' sheet: at 0.3 mm the model would compress at a whisper. The
older B102 sheet (form 96167) prints a different set (Re 5.66, Qts 0.23, Bl 13.76); the newer one
is used.

### Cabinets

Every preset is a real cabinet. PUBLISHED means the maker's page, manual or chart, or (marked)
retailers quoting it; DERIVED means worked out from published figures; ESTIMATE means not found.
Internal volumes are DERIVED for all of them: the outside size less the panels' thickness, the
slant's wedge, and for a combo an estimated chassis.

| Preset | Cabinet | Published | Estimated | Sources |
| --- | --- | --- | --- | --- |
| 1x12 Lemon | Orange PPC112 | 550 × 450 × 290 mm (W×H×D), 18 mm birch ply, closed, Vintage 30 | speaker place | Thomann, Reverb, Adorama listings |
| 1x12 US Deluxe | Fender '65 Deluxe Reverb | 24.5 × 17.5 × 9.5 in, birch ply, open back (Fender), Jensen C12K | ply thickness (5/8 in, the Twin's), chassis 5 L, back openness | fender.com, Sweetwater |
| 2x12 UK Combo | Vox AC30 | 702 × 556 × 265 mm (C2X), 12 mm birch (hand-wired), two Alnico Blues, open back | chassis 10 L, back openness, speaker places | zZounds, voxamps.co.uk (rate-limited), Musician's Friend |
| 2x12 US Twin | Fender '65 Twin Reverb | 26.5 × 19.87 × 10.5 in, 7-ply 5/8 in birch, two C12K, open back | chassis 8 L, back openness | fender.com, Adorama |
| 2x12 ZLA VS | Zilla vertical angled 2x12 (Big Block) | 620 × 700 × 360 mm, 280 mm deep at the top (slant 12.9°, DERIVED) | board (15 mm birch: only the Panhead is 18 mm), speakers (V30) | [zillacabs.com/vertical-cabinets](https://www.zillacabs.com/vertical-cabinets) |
| 2x12 ZLA Fat | Zilla Fatboy 2x12 | 760 × 470 × 360 mm, closed | board, speakers | [zillacabs.com/fatboy](https://www.zillacabs.com/fatboy) |
| 4x12 US Trad / Slant | Mesa Rectifier Traditional | 29 7/8 × 30 1/4 × 14 1/4 in (slant), marine grade Baltic birch, four V30, closed | slant angle 12°, the straight's size = the slant's | legacy.mesaboogie.com (now redirects), gibson.com, Guitar Center |
| 4x12 US OS / Slant | Mesa Rectifier Standard (oversized) | 30 1/8 × 32 7/8 × 14 1/4 in (slant) | as the Traditional | gibson.com, Guitar Center |
| 1x15 Brit DBS | Marshall DBS 7115 | 300 W, 8 ohm (1994-2000); DBS cabinets ported, "highest grade birch ply" | size (the earlier DBS 7015's 606 × 606 × 370 mm), driver (Legend B15 stands in), tuning 45 Hz, two 3 in ports | Marshall DBS 7200 and 7400 handbooks (archive.org) |
| 1x15 MB | Markbass Standard 151HR | 593 × 598 × 483 mm, 400 W, 8 ohm, 40 Hz-20 kHz, rear ported; 18 mm plywood and a B&C neo 15 (retailers) | driver (Legend B15 stands in), tuning 40 Hz, one 4 in port | markbass.it, Musician's Friend, Imuso |
| 2x15 Brit DBS | Marshall DBS 7215 | 1000 × 698 × 489 mm (H×W×D), 600 W, 4 ohm, ported | driver (B15), tuning 40 Hz, two 4 in ports | Marshall DBS 7400 handbook |
| 4x10 Brit DBS | Marshall DBS 7410 | 698 × 698 × 380 mm, 800 W, 4 ohm, ported, horn | driver (Legend B102), tuning 50 Hz, two 9 cm ports | Marshall DBS 7400 handbook |
| 4x10 US SV | Ampeg SVT-410HLF | 24 × 30 × 19 in (retailers), 15 mm poplar ply, four Eminence tens + horn, 3-hole front port, 500 W | driver (Legend BP102), tuning 45 Hz, ports 8 cm | Ampeg Classic Series chart, Sweetwater, GAK |
| 6x10 US SV | Ampeg SVT-610HLF | 24 × 40 × 16 in (retailers), 15 mm poplar, six tens + horn, 3-hole front port, 53 Hz-18 kHz ±3 dB | driver, tuning 50 Hz, ports 8 cm | Ampeg chart and manual |
| 8x10 US SV | Ampeg SVT-810E | 26 × 48 × 16 in (retailers), 15 mm poplar, eight tens, sealed in pairs | driver (Legend B810, Eminence's 32 ohm 8x10 replacement; 58 Hz-5 kHz and 2 in coils, the manual) | ampeg.com, the SVT-810E owner's manual, Ampeg chart |

Horns and tweeters are not modelled. Cone places and port places are read from photographs.

### Microphones

| Model in PHONICS | Microphone | What the maker publishes, as used | Source |
| --- | --- | --- | --- |
| Dynamic 1 | Shure SM57 | Cardioid, 40 Hz-15 kHz, response curve | [shure.com, SM57](https://www.shure.com/en-US/products/microphones/sm57) |
| Ribbon 1 | Beyerdynamic M 160 | Hypercardioid, 40 Hz-18 kHz, 25 dB rejection at 110° (the polar value 0.745 puts its null there) | [beyerdynamic.com, M 160](https://north-america.beyerdynamic.com/m-160.html) |
| Condenser 1 | Rode NT1 | Cardioid, one-inch capsule, 20 Hz-20 kHz | [rode.com, NT1](https://rode.com/en-au/products/nt1) |
| Condenser 2 | Neumann TLM 102 | Cardioid, 20 Hz-20 kHz, body 52 mm across, a slight lift around 10 kHz | [neumann.com, TLM 102](https://www.neumann.com/en-en/products/microphones/tlm-102/) |
| Dynamic 2 | Sennheiser e 609 | Supercardioid (the textbook null at 126°, a polar value of 0.63) | sennheiser.com |
| Condenser 3 | AKG C414 | Cardioid setting, extended top | akg.com |
| Condenser 4, 5 | Neumann U 47 / U 47 fet | Large capsule, cardioid | neumann.com |
| Condenser 6 | Neumann U 87 Ai | Cardioid setting, 20 Hz-20 kHz, body 56 mm across | [neumann.com, U 87 Ai](https://www.neumann.com/en-en/products/microphones/u-87-ai/) |
| Ribbon 2 | Royer R-121 | Figure-of-eight, 30 Hz-15 kHz ±3 dB | [royerlabs.com, R-121](https://royerlabs.com/r-121) |
| Dynamic 3 | Beyerdynamic M 88 (TG) | Hypercardioid (polar value 0.75), 30 Hz-20 kHz, curve within about ±2.5 dB, 320 g; body size not published | [beyerdynamic.com, M 88](https://global.beyerdynamic.com/p/m-88) and its datasheet |
| Dynamic 4 | Sennheiser e 906 | Supercardioid (0.63), 40 Hz-18 kHz, side-address, 55 × 34 × 134 mm, three-position presence filter (modelled at "moderate"). No "Vintage Gold" model found: the e 906's figures, which a gold-plated unit shares | [sennheiser.com, e 906](https://www.sennheiser.com/en-no/catalog/products/microphones/e-906) |

What no maker publishes, and so is an estimate for every microphone: the diaphragm resonance's Q,
the proximity strength (beyond the pattern), and how much of the body's diffraction reaches the
capsule. The lift's frequency and size and the low and high corners are read off each maker's
response curve.

### Ports and panels

The port's end correction, 0.85 of the equivalent radius at the flanged mouth and 0.61 at the free
inner end (1.46 in all), and the Helmholtz tuning from area over effective length against the volume,
are the textbook figures (Beranek, *Acoustics*; Kinsler et al., *Fundamentals of Acoustics*). The
ported presets' bores (four and five inches) and places are typical of the cabinets they stand for,
not one maker's drawing; their lengths are solved from the tunings. A wall is modelled as a plate's
acceleration under a pressure -- stiffness controlled below its first mode, mass controlled above --
which is a resonant second-order high-pass, at the clamped-plate mode of `MaterialSpec::firstModeHz`.

### The cone close up

A close microphone is in the cone's near field, where a point source's 1/r is wrong: off the cap
it grows the bottom by ten decibels. The model takes the Rayleigh integral over the cone instead,
the textbook result for a baffled radiator (Kinsler et al., *Fundamentals of Acoustics*, the
baffled piston; Beranek, *Acoustics*): the pressure is rho / 2 pi times the integral over the
surface of the acceleration R/c ago over R. Grouped by distance, a flat zone of uniform motion is
the angle theta(R) of the circle at R that lies on it, so the integral is one-dimensional, and on
the axis of a disc it is the closed form p = rho c [v(t - z/c) - v(t - sqrt(z^2 + a^2)/c)]. The cone
is taken as three flat zones set back by its depth (an eighth of its diameter, an estimate) whose
motion parts above breakup -- the outer at the first mode, the inner two octaves higher, the cap
carrying the rest -- as a real cone's does (Klippel's scanning-vibrometer pictures of breakup show
the outer cone going its own way first).

The zones' corners were checked against Celestion's own close-miked Vintage 30 IRs (SM57 at its
"Balanced" position, a 4x12 closed and a 1x12 open), read off the curves plotted by
midi-audio-expert.com ("Celestion Vintage 30 IR frequency response"). Measured: from the low-mid
hump at 150-250 Hz down five or six decibels to 500 Hz, a notch near 580 Hz on the 4x12, the 1-1.5
kHz recess, presence peaks near 2.3 and 3.5 kHz a few decibels over 1 kHz, and a cliff at 6.5-7
kHz. The model has that shape; its 2.5-5 kHz region is still four or five decibels hotter against
its mids than those IRs, its 300-600 Hz notch (the 4x12's neighbouring cones, cancelling the one
under the capsule) is wider, and the V30's notch at 7 kHz is shallower. The IRs' microphone
position is not stated, and the speaker alone matches Celestion's published curve, so the speaker
was not refitted to them.

Fractal's DynaCab IRs (a Rectifier 4x12 straight and slanted and a 30 W Class A 2x12, with a SM57,
an R-121 and a C414, 0 to 24 cm from the grille in six steps and from the cap's centre to the cone's
edge in six) were then compared band by band (`docs` holds no copy; the comparison page is in the
user's artifacts, "PHONICS against Axe-Fx DynaCabs"). They showed the model's close-up bass short --
3.5 dB for the SM57, 8 for the C414, 15 for the R-121 -- and the R-121's bass rising as it moved away,
which a pressure-gradient microphone's does not. The cause was the proximity effect as one shelf set
by the distance control. It is now the near field of a pressure gradient, the textbook spherical-wave
result (Kinsler et al., the particle velocity of a spherical wave, `u = p / (rho c) (1 + 1 / (j k r))`),
taken over the cone's surface arc by arc; on the axis of a disc that integral is exactly a point at
sqrt(h^2 + a^2). The off-axis loss of the capsule is a piston diaphragm's (Beranek, the directivity
of a piston, -3 dB near `k a sin(theta)` of one), its opening widened to halfway to the body's edge
to match Shure's published SM57 polar plots at 45 degrees. The breakup modes' radial shapes are a
free-edged disc's (J0 at the zeros of J1), the usual first picture of a cone's axisymmetric modes.
After both, across the whole grid, the bass against the mids is within 1.4 dB of Fractal's on
average (RMS 3.6) and the presence within 1.3 (RMS 3.0); the top above 7 kHz off the cap still falls
faster than theirs, which was left, since it is what a cab IR carries least.

### Inside the cabinet

The air inside a box is the textbook rectangular room, scaled down (Kinsler et al., *Fundamentals of
Acoustics*, the rigid-walled rectangular cavity: modes `cos(l pi x / W) cos(m pi y / H) cos(n pi z / D)`
at `c/2 sqrt((l/W)^2 + (m/H)^2 + (n/D)^2)`, driven by volume sources through their shapes; Morse and
Ingard, *Theoretical Acoustics*, for the modal expansion of a source in a cavity). A box with part of
its back open is that cavity with a hole in it: the hole's air a mass with Ingard's end corrections,
its mouth a radiating piston (Beranek, *Acoustics*, the radiation impedance of a piston; Ingard, "On
the theory and design of acoustic resonators", JASA 25(6), 1953, for an orifice's corrections),
a Helmholtz resonator against the box's spring that draws on the modes where it is. Its depth goes
towards quarter-waves only as the hole becomes the whole back.
A cone's back drives a mode by the mode's shape averaged over its face, `2 J1(ka) / ka` for a plane
wave across a disc. The modes' Q (30, the open back's hole damping them further by what it radiates) is an estimate for hard, unlined
wooden boxes; lined hi-fi boxes are far lower.

A port is a tube, the Helmholtz resonator's neck as a transmission line (Beranek, *Acoustics*, the
acoustic tube and its end corrections): at the bottom its air is the inertance against the box's
compliance that the tuning formula has; higher up it is a pipe open at both ends with half-wave
resonances, through which a ported box's midrange leaks -- the port noise and colour every bass-cab
designer knows. The truncated modal sum puts a mass on a source below the modes' frequencies, part of
the air the end correction already counts; it is taken off the tube's length, so the tuning is the
formula's (within 3% in the tests).

The baffle's edges are Vanderkooy's discrete edge sources ("A simple theory of cabinet edge
diffraction", JAES 39(12), 1991): an edge struck by the cone's sound re-radiates it inverted at half its
strength. Summed far off they are the baffle step, -6 dB below about 115 Hz over the baffle's width in
metres (Olson, *Acoustical Engineering*). The echo between a microphone's face and the cone is the
reflection of a rigid disc, `k a^2 / 4h` of the wave at a distance `h` until the disc is large against
it; its 0.6 is an estimate.

A cone's breakup modes are spaced as a conical shell's first radial modes, closer together as they go
up, with the Q of a paper cone's loss (five or six); the surround's dip and the dust cap's notch are
the two features each speaker's curve is known by. The Vintage 30's are read off Fractal's V30 IRs
(the dip near 1.45 kHz all three show) and Celestion's published curve (the cliff at 6 kHz); the rest
are estimates from each speaker's breakup and roll-off.

Measured against Fractal's DynaCab IRs as the response at 1/24 octave over its own third-octave average
(RMS, 150 Hz to 6 kHz, the fine run of peaks and dips a real close-miked IR has): the IRs measure 1.6
to 1.8 dB; the model measured 0.3 to 0.6 before the cabinet's inside was modelled and 1.1 to 1.3
after, the open-back Class A as rough as the closed 4x12 once its depth was a quarter-wave (measured then;
the open back is a hole in a closed box's modes now, and has not been measured against them since).

### The motor, the amplifier, the ports and the room, second pass

From the two review handoffs (2026-11-26). What each rests on:

- **Reciprocity.** The force factor that turns current into force is the one that turns velocity
  into back-EMF; a non-linear `Bl(x)` is one curve used both ways (Klippel, "Tutorial: Loudspeaker
  Nonlinearities -- Causes, Parameters, Symptoms", JAES 54(10), 2006). The model took the back-EMF
  from the linear Bl and has been corrected.
- **The curves' shapes.** Klippel's measured `Bl(x)`, `Kms(x)` and `Le(x)` of woofers are seldom
  symmetric: Bl's top sits off the rest position, the suspension stiffens faster one way, and an
  overhung coil without a shorting ring has an inductance that rises going into the iron and falls
  coming out. The reluctance force is `i^2/2 dL/dx` (same tutorial). None of the speakers here has
  published curves, so the leans are ESTIMATES of the usual sizes.
- **Two-stage heating.** The voice coil warms over seconds and the magnet structure over minutes
  (Klippel, "Nonlinear Modeling of the Heat Transfer in Loudspeakers", JAES 52(1/2), 2004; Button,
  "Heat dissipation and power compression in loudspeakers", JAES 40(1/2), 1992). The 40 K and four
  minutes are ESTIMATES.
- **Output impedance.** A valve power amp with little or no feedback has an output impedance of the
  order of the speaker's nominal or more (damping factors of 0.3 to 2 against a solid-state amp's
  50 or more), so the voltage across the coil follows the speaker's impedance curve: the resonance
  and the inductive top come up. Standard amplifier and loudspeaker texts (e.g. Small, "Direct-
  Radiator Loudspeaker System Analysis", JAES 20(5), 1972, for the source resistance in the
  driver's Q) give the mechanism.
- **Port mouths.** The reflection of an open pipe's end falls as `1 - (ka)^2 / 2` unflanged and
  `1 - (ka)^2` flanged at low `ka` (Levine and Schwinger, "On the radiation of sound from an
  unflanged circular pipe", Phys. Rev. 73(4), 1948; Kinsler et al. for the flanged piston). The
  viscous and thermal losses at a tube's wall are `alpha = 2.95e-5 sqrt(f) / a` nepers a metre in
  air (Kirchhoff's result, in Beranek): for a 10 cm, 30 cm port at 500 Hz, under 1% a pass, so the
  mouths are the losses that matter.
- **Port compression and chuffing.** Air leaving a port fast separates at the mouth's edge as a
  jet, a resistance growing with the air's speed, and turns turbulent and noisy past about 10 m/s;
  ports are designed to stay under 10 to 17 m/s (Roozen, Vael, Nieuwland, Hirschberg, "Reduction of
  bass-reflex port nonlinearities by optimizing the port geometry", AES Convention 104, 1998;
  Vanderkooy, "Nonlinearities in loudspeaker ports", AES Convention 104, 1998). The K of 1.5, the
  onset and the noise's share are ESTIMATES.
- **A cone's azimuthal modes.** A free-edged disc's modes come in nodal circles and nodal diameters
  (`J_m(beta r) cos(m phi)`); a real paper cone, never perfectly even, rings its first `m = 1` modes
  between its radial ones (Kinsler et al. for the disc; Frankort, "Vibration patterns and radiation
  behavior of loudspeaker cones", JAES 26(9), 1978, for cones). They radiate nothing on the axis
  and nothing far off in sum, and a capsule over one flank hears that flank. Their frequencies and
  size are ESTIMATES.
- **The room microphone's distance.** A direct sound falls as one over its path and a diffuse
  field fills the room evenly (Kuttruff, *Room Acoustics*); the room microphones now hear both so.

### The speaker's impedance shape

The SPEAKER controls (2026-11-26) scale three textbook terms of the lumped model -- the suspension's
stiffness, its mechanical resistance and the coil's inductance (Thiele, Small; the L2R2 coil as
Leach's lossy inductance has it) -- rather than drawing a curve. Their four presets were fitted
against the load curves of the Axe-Fx III cab block (firmware 33P02; `speaker_impedance/`, its README
says how they were read out) for a Class-A 2x12, a Rectifier 4x12 straight and slanted, and an SV 8x10:
the resonance's place and height and the rise of the top, three numbers a cabinet. Those curves are
themselves a model ("the HF rise is the firmware's model, not measured driver data", in their
README), so the fits are ESTIMATES of what such a cabinet's speaker is like, not measurements.

### The cabinet's front and back in the room

The room hears the cabinet as two sources with the box between them, not one point with a directivity
curve (`Room`, `physics/Diffraction.h`). What each piece rests on:

- **The beam.** A baffled piston of radius a is 3 dB down off its axis where `k a sin(theta)` is
  about 1.6 (Beranek, *Acoustics*, the piston's directivity `2 J1(x) / x`); one one-pole at that
  corner stands in for it. Behind its own plane a piston has no beam to speak of: what it loses there
  is the box's shadow.
- **The shadow.** A path the box blocks takes the shortest way round it -- the taut string round a
  convex obstacle, over its top or round its sides, never under the floor it stands on -- and keeps
  what is long against the detour: a one-pole at `c / 2 detour`, the half-wavelength of Fresnel's
  first zone. An ESTIMATE in its constant; the edge itself (Vanderkooy's discrete edge source, the
  close microphones' `EdgeTap`) is not modelled for the room.
- **The power.** A baffled piston's directivity index is 2 at the bottom and `(k a)^2` far above it,
  so its power against its on-axis pressure is a one-pole at `k a = sqrt 2`; the reverberant field is
  fed by the power (Kuttruff, *Room Acoustics*), so the tail is fed through it. The front's half-space
  at the bottom is the baffle step on what the room is fed (Olson).
- **The dipole.** An open back's front and back in opposition, `s` apart, radiate `(k s)^2 / 3` of a
  monopole's power at the bottom (averaged over the sphere); the tail hears the back `s / (c sqrt 3)`
  after the front, which gives the same. `s` is the way round the box, its depth and half its width.
- **The absorbers.** Porous absorbers take the top of a reflection first; each reflection is given the
  tail's own damping corner once per wall it meets.

### The cone's fine structure, no two speakers alike, and its patches

Compared a twelfth of an octave at a time from 700 Hz to 8 kHz, gated to the first 4 ms so the
studio is not in it, Fractal's DynaCab captures (Rectifier 4x12 and Class A 2x12, SM57, cap to cone
edge at the grille and 13 cm off) have about 2.3 dB of ripple about their own half-octave trend at
every position; the model had about 1.0 on the cap. Gating changed nothing, so the roughness is the
speaker's. A paper cone's measured breakup (Klippel's scanning-vibrometer pictures; Kolbrek and
Dunker's *High Quality Horn Loudspeaker Systems* on paper cones' irregular modes) shows dozens of
modes over the presence region, most of them neither axisymmetric nor evenly spaced, from the
paper's grain, the glue joints and the cap's seat. The model takes sixteen narrow resonances for
them (`Motor::numFine`), placed irregularly, each shaped across the cone, their level set against
the captures (an ESTIMATE). Production-line response measurements of one speaker model scatter
most above breakup, two or three decibels in narrow bands, which is what each speaker's three
features (`Physics::coneSpread`) stand for.

The same captures showed what the model did not have: off the cap at the grille their top holds
(3 to 6 kHz about level with 0.7 to 2 kHz), where the model's fell 10 to 15 dB, because each of the
model's zones moved as one and close up a ring's far side cancelled its near side. A real cone above
breakup moves patch by patch, with little coherence across a ring (Klippel's vibrometer scans; the
partially coherent radiator of Kinsler et al.'s chapter on radiation from extended sources), so a
capsule close to it hears the patch under it. For incoherent patches small against their distance,
the pressure summed in power is `rho a / 2 pi * sqrt(A * integral of dA / R^2)` -- independent of the
patches' size, and the coherent `A / R` far off, so the published curve is untouched. The model now
hears half of each ring's motion above breakup that way and half as before (the share chosen against
the captures; the cap, a stiff dome, moves as one). Over the Rectifier, the Class A and the SVT, at
the grille and 13 cm off, the top's error position by position went from 7.3 dB RMS to 5.2; the
Class A at 13 cm was right before and is now a few decibels bright off the cap, which a coherence that
falls with frequency and rises with distance would be the next step for.

## Open Questions

- Peer-reviewed status of the 2025 neural acoustic field papers (2507.06826, 2509.15210) was not confirmed; check their venue before relying on them.
- The AES E-Library entries are behind a paywall; full titles and authors were verified from E-Library pages, but I did not read the full texts of every E-Library paper.
- For microphone emulation specifically for music production (plugin-grade mic modellers), published perceptual evaluations are scarce; most validation is in the patents and marketing of vendors, not in journals.

## Recommendations / Next Steps

1. **Start with two "spine" readings**: Toole's JAES review (speakers + rooms) and the Sensors 2023 virtualization paper (transducer emulation). Together they cover your three topics.
2. **For hands-on simulation**, pair Allen & Berkley's image method with LoudPy (open-source FEM driver modeling) and Fast-RIR for room IR generation, all free.
3. **For mic emulation work**, the physical model papers (proximity effect, directional transfer functions) define the ground truth an emulator must match, before the neural conversion papers.
4. If you want, I can follow up with a deeper dive into any single area, for example a full comparison of neural mic-conversion architectures, or speaker directivity measurement methods (Klippel NFS vs spinorama).