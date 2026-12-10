#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <random>

#include "ultimate_texas_holdem/exact_run.hpp"

namespace ultimate_texas_holdem {

inline constexpr unsigned simulation_policy_count = 3;

struct SimulationPolicyTotals {
    // Enum-indexed counts, one action for each reached street and one terminal outcome.
    std::array<std::array<std::uint64_t, 6>, 3> actions{};
    std::array<std::uint64_t, 4> outcomes{};
    std::array<std::uint64_t, 4> qualified_outcomes{};
    std::array<std::uint64_t, casino_holdem::category_names.size()> showdown_ranks{};
    std::uint64_t positive{};
    std::uint64_t negative{};
    std::uint64_t zero{};

    // Ante, Blind, Play, in half-Ante units (squared for second moments).
    std::array<std::int64_t, 3> wager_net{};
    std::array<std::uint64_t, 3> wager_stake{};
    std::uint64_t net_squared{};
    std::uint64_t stake_squared{};
    std::int64_t net_stake{};
    std::map<int, std::uint64_t> payoffs;

    [[nodiscard]] std::int64_t net() const { return wager_net[0] + wager_net[1] + wager_net[2]; }
    [[nodiscard]] std::uint64_t stake() const { return wager_stake[0] + wager_stake[1] + wager_stake[2]; }
    bool operator==(const SimulationPolicyTotals&) const = default;
};

struct PairedTotals {
    std::int64_t net{};
    std::uint64_t squared{};
    bool operator==(const PairedTotals&) const = default;
};

struct SimulationResult {
    std::uint64_t rounds{};
    std::uint64_t seed{};
    // Optimal, wait until flop, wait until river.
    std::array<SimulationPolicyTotals, simulation_policy_count> policies{};
    std::array<std::uint64_t, casino_holdem::category_names.size()> player_ranks{};
    // Optimal minus wait flop, optimal minus wait river, wait flop minus wait river.
    std::array<PairedTotals, 3> paired{};
    bool operator==(const SimulationResult&) const = default;
};

// One uniform nine-card prefix, dealt as two player cards, two dealer cards and
// the five board cards (the first three board cards are the flop).
[[nodiscard]] Deal sample_deal(std::mt19937_64& random);

// The seed gives the same deal prefix for every round count and worker count.
[[nodiscard]] SimulationResult simulate(const ExactPolicy& policy, std::uint64_t rounds,
                                        std::uint64_t seed, unsigned workers = 1);

} // namespace ultimate_texas_holdem
