#pragma once

#include "caribbean_stud_poker/hand_counts.hpp"
#include "caribbean_stud_poker/settlement.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>

namespace caribbean_stud_poker {

class OptimalPolicyTable;

// Unit wagers keep all sums and squares within 64 bits at this limit.
inline constexpr std::uint64_t max_simulation_rounds = 1'000'000'000;

enum class SimulationPolicy { with_upcard, without_upcard, wizard, pair_or_better, fold_all };
inline constexpr std::size_t simulation_policy_count =
    static_cast<std::size_t>(SimulationPolicy::fold_all) + 1;

struct Moments {
    std::int64_t net_sum{};
    std::uint64_t net_squared_sum{};

    bool operator==(const Moments&) const = default;
};

struct WagerStats : Moments {
    std::uint64_t stake_sum{};
    std::uint64_t stake_squared_sum{};
    std::int64_t net_stake_sum{};
    std::uint64_t profitable{};
    std::uint64_t even{};
    std::uint64_t losing{};

    bool operator==(const WagerStats&) const = default;
};

struct PolicyStats {
    WagerStats main;
    std::uint64_t played{};
    std::uint64_t folded{};
    std::uint64_t dealer_unqualified{};
    std::uint64_t player_wins{};
    std::uint64_t ties{};
    std::uint64_t dealer_wins{};

    bool operator==(const PolicyStats&) const = default;
};

struct SimulationResult {
    std::uint64_t rounds{};
    std::uint64_t seed{};
    bool has_optimal{};
    // Both arrays are indexed by SimulationPolicy. Paired returns are
    // optimal-with-upcard net minus the other policy's net on the same deal.
    std::array<PolicyStats, simulation_policy_count> policies{};
    std::array<Moments, simulation_policy_count> paired_vs_optimal{};
    WagerStats bonus;
    HandCounts player_categories{};
    HandCounts bonus_categories{};
    std::uint64_t dealer_qualifies{}; // Includes deals folded by a policy.

    bool operator==(const SimulationResult&) const = default;
};

struct Uncertainty {
    double variance{}; // Sample variance of one observation or ratio influence.
    double standard_error{};
    double lower{};
    double upper{};
};

struct Estimate {
    double value{};
    std::optional<Uncertainty> uncertainty; // Normal 95% interval, if at least two observations.
};

// Sample a fresh deck per deal using ten partial Fisher–Yates draws. The first
// five draws are player cards, the sixth is the upcard, and the rest are hidden.
[[nodiscard]] Deal deal_round(std::mt19937_64& rng);

// Runs one serial, reproducible stream. Uses a one-unit Ante and observes a
// separate one-unit Bonus on every deal. A null policy table evaluates only
// the three baseline policies and leaves the optimal and paired rows empty.
[[nodiscard]] SimulationResult simulate(std::uint64_t rounds, std::uint64_t seed,
                                        const OptimalPolicyTable* policy = nullptr);

// Net return per original wager unit. Throws for zero rounds.
[[nodiscard]] Estimate mean_estimate(const Moments& moments, std::uint64_t rounds);

// Expected loss per unit of total stake. The interval uses the ratio delta
// method with per-round net/stake covariance. Throws for zero rounds or stake.
[[nodiscard]] Estimate stake_edge_estimate(const WagerStats& wager, std::uint64_t rounds);

} // namespace caribbean_stud_poker
