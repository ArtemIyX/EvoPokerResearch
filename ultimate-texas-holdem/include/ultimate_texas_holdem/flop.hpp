#pragma once

#include "ultimate_texas_holdem/river.hpp"

#include <vector>

namespace ultimate_texas_holdem {

struct FlopDecision {
    Hole player;
    std::uint64_t completions{};
    RiverActionTotals check;   // Re-enter the game with an optimal river decision.
    RiverActionTotals play_2x; // Commit to showdown now.
    RiverActionTotals play_3x; // Earlier preflop commitment, conditional on this flop.
    RiverActionTotals play_4x;

    [[nodiscard]] bool play() const { return play_2x.net > check.net; }
    bool operator==(const FlopDecision&) const = default;
};

// Returns one row per unordered hole pair disjoint from the given flop.
[[nodiscard]] std::vector<FlopDecision> count_flop(Flop flop, std::span<const Card> deck = {});

// Reference path: only evaluate the requested hand, using the exact river oracle
// on each concrete runout. It returns hole cards in card-ID order.
[[nodiscard]] FlopDecision solve_flop(const FlopView& view, std::span<const Card> deck = {});

} // namespace ultimate_texas_holdem
