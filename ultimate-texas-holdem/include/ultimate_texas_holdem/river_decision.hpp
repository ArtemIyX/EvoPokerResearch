#pragma once

#include "ultimate_texas_holdem/rules.hpp"

namespace ultimate_texas_holdem {

// Exact full-deck river action. Unlike solve_river(), this does not build
// conditional histograms for wagers committed earlier in the round.
[[nodiscard]] bool play_river(const RiverView& view);

} // namespace ultimate_texas_holdem
