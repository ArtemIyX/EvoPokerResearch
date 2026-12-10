#pragma once

#include "three_card_poker/simulation.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace three_card_poker::report {

inline constexpr std::string_view ruleset_id = "evolution-three-card-poker-v1";
inline constexpr std::string_view paytable_id = "evolution-2024-12-30";
inline constexpr std::string_view policy_id = "q64";

struct Options {
    std::uint64_t rounds{};
    std::uint64_t seed{};
    std::uint32_t workers = 1;
    std::string revision;
};

struct Rate {
    std::uint64_t count{};
    std::uint64_t total{};
};

struct RateRow {
    std::string_view id;
    std::string_view label;
    std::string_view population;
    Rate exact;
    Rate simulated;
};

struct EconomicsRow {
    std::string_view id;
    std::string_view label;
    std::string_view exact_population;
    std::uint32_t initial_stake;
    std::uint64_t exact_outcomes;
    std::uint64_t exact_stake_sum;
    std::int64_t exact_net_sum;
    std::optional<std::uint64_t> exact_profitable;
    WagerStats simulated;
};

struct StrategyRow {
    std::string_view id;
    std::string_view label;
    std::uint64_t outcomes;
    std::uint64_t played;
    std::uint64_t stake_sum;
    std::int64_t net_sum;
};

struct Data {
    Options options;
    std::vector<RateRow> outcomes;
    std::vector<RateRow> hand_frequencies;
    std::vector<EconomicsRow> economics;
    std::array<StrategyRow, 2> strategies;
    std::uint64_t player_hands{};
    std::uint64_t disagreements{};
    std::uint64_t equal_ev_hands{};
};

[[nodiscard]] Data collect(const Options& options);

} // namespace three_card_poker::report
