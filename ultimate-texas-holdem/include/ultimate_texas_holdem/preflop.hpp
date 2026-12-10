#pragma once

#include "ultimate_texas_holdem/flop.hpp"
#include "casino_holdem/analysis.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace ultimate_texas_holdem {

inline constexpr std::uint64_t full_preflop_completions = 19'600ULL * 1'070'190;

struct FlopOrbit {
    Flop flop;
    unsigned weight;
};

[[nodiscard]] std::vector<FlopOrbit> flop_orbits();
[[nodiscard]] FlopView canonical_flop_view(const FlopView& view);

// Canonical flop index and the hole-pair index after mapping suits to it.
[[nodiscard]] std::pair<unsigned, unsigned> flop_policy_key(const FlopView& view);
[[nodiscard]] unsigned hole_weight(unsigned type);
[[nodiscard]] std::uint64_t class_completions(unsigned type);

struct PreflopClassTotals {
    // All four candidates cover the same deal histories and are in half-Ante units.
    std::uint64_t completions{};
    RiverActionTotals check;
    RiverActionTotals play_3x;
    RiverActionTotals play_4x;
    RiverActionTotals wait_river;

    [[nodiscard]] Action action() const;
    [[nodiscard]] const RiverActionTotals& optimal() const;
    bool operator==(const PreflopClassTotals&) const = default;
};

using PreflopTable = std::array<PreflopClassTotals, casino_holdem::hole_classes>;

void accumulate_flop(PreflopTable& table, const FlopOrbit& orbit, std::span<const FlopDecision> decisions);
[[nodiscard]] PreflopTable solve_partition(const FlopOrbit& orbit, std::span<const Card> deck = {});
void merge(PreflopTable& table, const PreflopTable& other);

struct PreflopSummary {
    std::uint64_t completions{};
    RiverActionTotals optimal;
    RiverActionTotals wait_flop;
    RiverActionTotals wait_river;
    bool operator==(const PreflopSummary&) const = default;
};

// Compare preflop actions only after merging all partitions for the intended deck.
[[nodiscard]] PreflopSummary summarize(const PreflopTable& table);

// The full-deck table must have complete weighted coverage for the requested class.
[[nodiscard]] const PreflopClassTotals& solve_preflop(const PreflopView& view, const PreflopTable& table);

// Explicit-deck reference path solves a fixed hand, without using suit symmetry.
[[nodiscard]] PreflopClassTotals solve_preflop(const PreflopView& view, std::span<const Card> deck);

} // namespace ultimate_texas_holdem
