// Plays a .nam file offline, at the rate it was trained for.
#pragma once
#include "Rebuild.h"
#include <memory>
namespace gcl::recon { BlackBox openCapture(const std::string& json, std::string& error); }
