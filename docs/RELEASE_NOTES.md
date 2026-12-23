# NAMps 0.2.1

- Fixed: the app refused NAM captures with "No config parser registered for architecture". This affected every capture format in 0.1.0 and 0.2.0, including A2 (SlimmableContainer) files. The finished app is now checked with real captures on every build.
- The A/B comparison keeps the same loudness even when the match is loose.

# NAMps 0.2.0

- 12 high-gain preamps, 6 crunch preamps and 7 power amps, 20 presets that pair them, and a guide to where their values come from.
- Rebuilding high-gain captures works much better: every design starts from a spread of settings, and the search has the right relatives to choose from. The 6505+ test capture went from 65 % error to 23 %.
- The verdict no longer praises a match you would hear a difference in.

# NAMps 0.1.0

First version. Turns a NAM capture into an editable circuit with its own knobs, compares the two at matched level, and saves the result as an amp that plays without the capture. Built on the engine of Circuit 0.7.0.
