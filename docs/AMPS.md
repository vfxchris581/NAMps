# High-gain and crunch amps

Every circuit is solved part by part and can be opened, rewired and changed. Names say which amp a circuit is modelled after; they are not made, checked or endorsed by the amp makers.

The last column says where the values come from. **Published**: a public analysis or schematic gives most of them. **Partly**: the structure and the parts named in the circuit's notes are published, the rest is representative. **Own**: designed for a style, no schematic of a particular amp was used.

| High-gain preamps | Modelled after | Values |
| --- | --- | --- |
| Rectifier, red channel | Mesa/Boogie Dual Rectifier | Published |
| Rectifier, orange channel | Mesa/Boogie Dual Rectifier | Published |
| Super lead | Soldano SLO-100 | Published |
| Block-letter lead | Peavey 5150 / 6505 | Partly |
| Block-letter rhythm | Peavey 5150 / 6505 | Partly |
| Cascading lead | Mesa/Boogie Mark IIC+ | Partly |
| European tight lead | Bogner Ecstasy | Partly |
| Hot-rodded British, extra gain stage | Friedman BE | Partly |
| Hot-rodded British, clipping master | "Jose" modification | Own |
| British two-stage lead | Marshall JCM2000 DSL | Partly |
| Modern European lead | Large German four-channel amps | Own |
| Modern tight metal | | Own |

| Crunch preamps | Modelled after | Values |
| --- | --- | --- |
| American crunch | Soldano SLO-100 | Published |
| Early British | Marshall JTM45 | Published |
| Plexi, bright channel | Marshall 1959 / 1987 | Published |
| Plexi, jumpered | Marshall 1959 / 1987 | Published |
| Diode-clipped lead | Marshall Silver Jubilee | Partly |
| Tweed | Fender Deluxe 5E3 | Published |

| Power amps | Modelled after | Values |
| --- | --- | --- |
| 100 W, 4x EL34 | Marshall 100 W heads | Published |
| 100 W, 4x 6L6, no feedback | Dual Rectifier, Modern | Partly |
| 100 W, 4x 6L6, rectifier sag | Dual Rectifier, Vintage | Partly |
| 120 W, 4x 6L6, cold bias, Resonance | Peavey 5150 / 6505 | Partly |
| 100 W, 4x EL34, Resonance | Friedman BE | Partly |
| 35 W, 2x KT66 | Marshall JTM45 | Representative |
| 18 W, 2x EL84 | 18 W British combos | Representative |

## Checks

- All 25 agree with ngspice within 0.01 mV at rest, within 0.001 dB across the audio band, and within 1 % of the waveform when distorting.
- The Rectifier circuit settles at 198, 276, 388 and 198 V on its four plates. The voltages printed on the schematic are 200, 280, 384 and 213 V.
- The 1n capacitor on the 5150-style cold clipper was found by comparing with captures of two real amps: leaving it out more than doubles the error on one of them.

## Sources

- Dual Rectifier: [HxCGuy/AmpDualRect](https://github.com/HxCGuy/AmpDualRect), which quotes the schematic
- SLO-100: [Rob Robinette](https://robrobinette.com/How_the_Saldano_SLO-100_Works.htm)
- 5150: [notes on the factory schematic](https://github.com/LuhOli42/OpenGuitarMultiFx/pull/161)
- Plexi and 2203: [Rob Robinette](https://robrobinette.com/How_the_Marshall_JCM800_Works.htm), [Amp Books](https://ampbooks.com/mobile/classic-circuits/JMP50-1987)
- Ecstasy: [The Amp Garage](https://ampgarage.com/forum/viewtopic.php?t=3294)
- Silver Jubilee clipper: [Hoffman Amps forum](https://el34world.com/Forum/index.php?topic=10527.0)
- Tweed Deluxe: [5E3 notes](https://vero-p2p.blogspot.com/2025/08/fender-deluxe-5e3-schematic-layout.html)

Diezel, ENGL, EVH 5150III and Marshall JVM circuits are not included: no usable public values were found.
