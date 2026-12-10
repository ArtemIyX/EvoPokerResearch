#pragma once

#include "ultimate_texas_holdem/rules.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <span>

namespace ultimate_texas_holdem {

inline constexpr std::uint64_t full_river_dealer_pairs = 990;

struct RiverActionTotals {
    // All wager amounts use half-Ante units. Outcome arrays follow Outcome order.
    std::int64_t net{};
    std::uint64_t stake{};
    std::array<std::uint64_t, 4> outcomes{};
    std::array<std::uint64_t, 4> qualified_outcomes{};
    std::map<int, std::uint64_t> payoffs;

    bool operator==(const RiverActionTotals&) const = default;
};

struct RiverResult {
    std::uint64_t dealer_pairs{};
    // Index zero is Fold. The other indices are fixed showdown Play multipliers.
    std::array<RiverActionTotals, 5> by_play{};

    // Only Play 1x and Fold are legal when the decision reaches the river.
    [[nodiscard]] bool play() const { return by_play[1].net > by_play[0].net; }
    bool operator==(const RiverResult&) const = default;
};

[[nodiscard]] RiverResult solve_river(const RiverView& view, std::span<const Card> deck = {});

} // namespace ultimate_texas_holdem
