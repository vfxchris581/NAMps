// Reference circuits. Component values follow the published service schematics of the classic
// designs named in each circuit's notes; they are independent recreations, fully editable.
#pragma once
#include "Circuit.h"
#include <functional>
namespace gcl {
struct LibraryEntry { std::string category, name; std::function<Circuit()> make; };
const std::vector<LibraryEntry>& library();
// Preamps assembled from rules instead of a schematic: 2 to 4 gain stages, one of them optionally biased cold
// (0 = none), with or without a cathode follower, and one of three tone stacks. Used when no known design fits.
struct CascadeSpec { int stages = 3, cold = 2; bool follower = true; int stack = 0; };      // stack: 0 British, 1 American, 2 high-gain
Circuit cascadePreamp(const CascadeSpec&);
}
