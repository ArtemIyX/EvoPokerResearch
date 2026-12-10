#pragma once

#include "three_card_poker/settlement.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <random>

namespace three_card_poker {

inline constexpr std::uint64_t max_simulation_rounds = 1'000'000'000;
inline constexpr std::uint32_t max_simulation_workers = 64;

enum class Policy { q64, always_fold, always_play, dealer_mimic };

struct SimulationOptions {
    std::uint64_t rounds{};
    std::uint64_t seed{};
    Policy policy = Policy::q64;
    bool side_wagers = false;
    std::optional<Policy> compare;
    std::uint32_t workers = 1;
    bool reference = false;
};

struct WagerStats {
    std::uint64_t stake_sum{};
    std::uint64_t net_squared_sum{};
    std::uint64_t stake_squared_sum{};
    std::uint64_t profitable{};
    std::uint64_t flat{};
    std::uint64_t losing{};
    std::int64_t net_sum{};
    std::int64_t net_stake_sum{};
};

struct PolicyStats {
    WagerStats main;
    WagerStats ante;
    WagerStats play; // Folded rounds contribute zero.
    WagerStats ante_bonus; // Additional payout with zero stake.
    WagerStats pair_plus;
    WagerStats six_card_bonus;
    WagerStats combined;
    std::uint64_t played{};
    std::uint64_t folded{};
    std::uint64_t dealer_unqualified{}; // Played rounds with a nonqualifying dealer.
    std::uint64_t player_wins{}; // Qualifying showdowns.
    std::uint64_t dealer_wins{};
    std::uint64_t showdown_ties{};
};

struct SimulationResult {
    PolicyStats primary;
    std::optional<PolicyStats> comparison;
    // Differences are primary net minus comparison net on the same deals.
    std::int64_t paired_net_sum{};
    std::uint64_t paired_net_squared_sum{};
    std::uint64_t dealer_qualifies{}; // Includes folded rounds.
    std::uint64_t six_card_royals{}; // Observed when side wagers are enabled.
    std::array<std::uint64_t, 6> player_categories{};
};

[[nodiscard]] Action choose_action(Policy policy, const ThreeCardScore& player);

// The first three cards belong to the player. The last three belong to the dealer.
[[nodiscard]] SixCards deal_round(std::mt19937_64& rng);

// Stakes are one unit per wager. Disabled side wagers leave zeroed stats.
// The seed determines the same deal sequence for every worker count.
// Reference evaluation requires one worker.
[[nodiscard]] SimulationResult simulate(const SimulationOptions& options);

} // namespace three_card_poker
