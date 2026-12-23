# NAMps

Turns a Neural Amp Modeler capture into an amplifier of its own: a real, editable circuit with working knobs, saved in a file that does not need the capture. Standalone app and VST3 plugin for Windows 10/11 and macOS 10.15 or later (Intel and Apple Silicon, including 2015 Intel Macs).

![The Rebuild page](docs/images/rebuild.png)

## How it works

1. **Measure.** The capture is played offline through sweeps, tones, chords and hard hits: response, harmonics, level curve, intermodulation, recovery, and whether a speaker cabinet was recorded with it.
2. **Compete.** Reference circuits and preamps generated from design rules are solved as electrical networks and compared with the capture, first with their knobs free, then with a power amp or a boost pedal added, then with their part values free.
3. **Check.** The finalists are judged on notes that were never used for fitting. An extra block has to earn its place.
4. **Say how sure it is.** Every part gets a range: how far it could move, with everything else re-adjusting to hide it, before the match gets noticeably worse.
5. **Generate.** The winner goes into the chain as an ordinary schematic. Its pots become the amp's controls and host parameters, so an amp only has the controls its circuit has.

**What it does not claim.** It finds a circuit that behaves like the capture. It cannot prove which amp was recorded. Whatever is linear and comes after the last distorting stage (tone stack, speaker, microphone, EQ) looks the same from outside, so the remainder is kept in a separate, visible filter in the first IR slot, with its size stated.

## Measured results

Error is the energy of the difference on unheard notes. The program sees only the sound, never the file name.

| Capture | What it found | Error |
| --- | --- | --- |
| Known JCM800-style circuit, one resistor secretly changed | The right circuit. Gain 5.48 (truth 5.5), changed resistor 6.8k within a factor 1.22 (truth 5.6k) | 0.4 % |
| Fender Twin Reverb, normal bright | American blackface preamp | 0.05 % |
| Ibanez TS9 | 808-style overdrive | 1.3 % |
| Marshall JCM2000, crunch | High-gain lead preamp into 2x EL34 power amp | 3.3 % |
| Vox AC15 | **Wrong amp:** a Dumble-style preamp that sounds close | 1.8 % |
| Jet City, gain 5 (a Soldano design) | Generated 3-stage preamp; the Soldano-style circuit came second at 8.9 % | 7.3 % |
| Marshall JVM, OD2 red, with cabinet | Overdrive into a generated 4-stage preamp | 11 % |
| Boss DS-1 | Nothing close, and it says so | 27 % |

High-gain and crunch captures, tested again with the larger library of version 0.2.0:

| Capture | What it found | Error |
| --- | --- | --- |
| Mesa Mark IV | Modern European lead preamp | 12 % |
| Jet City, gain 6 | Generated 3-stage preamp | 13 % |
| Marshall JVM, crunch orange | Generated 4-stage preamp | 13 % |
| Marshall JVM, OD2 red, no cabinet | 5150-style lead preamp | 14 % |
| Marshall JCM2000, lead 2, gain 6 | Modern European lead preamp | 14 % |
| Splawn Pro Mod, 2nd gear | Modern European lead preamp | 19 % |
| Peavey 5150 block letter | SLO-style lead preamp, a close relative | 20 % |
| Peavey 6505+, red channel | Rectifier-style red channel, a relative (65 % before 0.2.0) | 23 % |

Clean to medium-gain amps work well. High-gain amps now come out in the right family of sound, but at 12 to 23 % error the difference is still audible, and the design found is usually a relative rather than the amp itself.


Captures: [pelennor2170/NAM_models](https://github.com/pelennor2170/NAM_models), used for testing only and not included here. These are single runs at a reduced search effort, not a statistical study.

## The amps

66 circuits, 25 of them new high-gain and crunch designs: Rectifier, SLO, 5150, Mark IIC+, Ecstasy, BE, DSL, plexi, JTM45, Silver Jubilee and tweed styles with matching power amps, plus 20 presets that pair them. [Where the values come from](docs/AMPS.md).

![The preset list](docs/images/amps.png)

## State of the 14 stages

| Stage | State |
| --- | --- |
| 1 NAM import and playback | Done. WaveNet, LSTM and A2 formats |
| 2 Audio analysis | Done |
| 3 Circuit simulation | Done. Checked against ngspice, see [the engine](docs/Circuit-engine.md) |
| 4 Tube and component database | Done for 20 tubes, 20 diodes and rectifiers, transistors, op-amps, transformers |
| 5 Circuit discovery | Works for designs close to the 66 reference circuits or the six generated ones |
| 6, 7 Amp generation and its controls | Done |
| 8 Schematic editor | Done |
| 9 Capture against rebuilt amp | Level-matched A/B, response, harmonics, level curve, waveform and error |
| 10 Cabinets and IRs | Done. Speakers are modelled from published curves, not measured |
| 11, 12 Standalone and VST3 | Done |
| 13 Installers | Built by GitHub Actions. Not signed or notarised yet |
| 14 Compatibility | GitHub Actions runs it on Windows Server 2022, an Intel Mac and an Apple Silicon Mac. Windows 10, Windows 11 and older macOS versions still need testing on real machines |

## Not there yet

- No circuits for the EVH 5150III, Diezel, ENGL or Marshall JVM: no usable public values were found.
- The search does not rewire a circuit by itself; it chooses among designs and adjusts them.
- Sag is not separated from other slow effects, and tube types inside a design are not swapped automatically.
- One capture holds one knob setting. Turning a knob on the rebuilt amp follows the circuit, not the original amp's behaviour.

## Amp files

**Save amp** writes a `.namp` file with circuits, part values, knob positions, the leftover filter and cabinet settings. The capture is left out.

## Build

Needs CMake 3.22 or later and a C++20 compiler. JUCE and Neural Amp Modeler Core are downloaded automatically.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure

Without the interface: `build/rebuild_cli rebuild capture.nam 1 amps out` prints the report and saves the circuits.
In the real app: `gcl_app_tests rebuild capture.nam pictures amps` rebuilds, compares, saves, reopens without the capture and takes screenshots.

| Folder | Contents |
| --- | --- |
| `recon/` | Capture analysis and circuit discovery. Offline only |
| `core/` | Circuit description, component models, solver, reference circuits, cabinet model |
| `app/` | JUCE processor and interface |
| `tests/`, `tools/`, `installer/` | Tests, command-line tools, installers |

Pushing a tag such as `v0.1.0` publishes a release with the installers. For signing and notarisation see [docs/SIGNING.md](docs/SIGNING.md).

## Third-party software

- [JUCE 8](https://juce.com): AGPLv3 or a JUCE licence. **Distributing a closed-source build needs a JUCE licence.**
- [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore): MIT. Eigen: MPL2. nlohmann/json: MIT.

Product names belong to their owners and only identify the designs that inspired the reference circuits.
