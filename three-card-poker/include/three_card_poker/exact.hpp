#pragma once

#include "three_card_poker/settlement.hpp"

#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace three_card_poker {

using PayoffHistogram = std::map<int, std::uint64_t>;

struct ExactWager {
    std::uint64_t outcomes{};
    std::uint64_t stake_sum{};
    std::int64_t net_sum{};
    PayoffHistogram payoffs;
};

struct ExactPolicy {
    ExactWager main;
    std::uint64_t played{};
    std::uint64_t folded{};
    // These four counts partition the assignments where this policy played.
    std::uint64_t dealer_unqualified{};
    std::uint64_t player_wins{};
    std::uint64_t dealer_wins{};
    std::uint64_t showdown_ties{};
};

struct ExactDecision {
    ThreeCards player;
    std::uint64_t dealer_hands;
    std::int64_t play_net_sum;
    Action optimal;
    Action q64;
};

struct ExactMain {
    ExactPolicy optimal;
    ExactPolicy q64;
    std::uint64_t dealer_qualifies{}; // Across every assignment, even after folding.
    std::uint64_t equal_ev_hands{}; // Counts player hands, not assignments.
    std::vector<ExactDecision> decisions;
};

// One-unit Ante and Play. The solver maximizes net per round and folds on equal EV.
[[nodiscard]] ExactMain analyze_main();
// Analyze an alternate deck of 6 to 52 distinct cards.
[[nodiscard]] ExactMain analyze_main(std::span<const Card> deck);
// Directly enumerate disjoint player/dealer pairs for independent counting parity.
[[nodiscard]] ExactMain analyze_main_reference();
[[nodiscard]] ExactMain analyze_main_reference(std::span<const Card> deck);
[[nodiscard]] ExactWager analyze_pair_plus();
[[nodiscard]] ExactWager analyze_six_card_bonus(bool reference = false);

} // namespace three_card_poker
