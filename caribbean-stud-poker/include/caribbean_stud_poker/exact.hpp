#pragma once

#include "caribbean_stud_poker/exact_count.hpp"
#include "caribbean_stud_poker/settlement.hpp"

#include <cstdint>
#include <span>

namespace caribbean_stud_poker {

class OptimalPolicyTable;

struct ExactPolicy {
    std::uint64_t deals{};
    std::uint64_t played{};
    std::uint64_t folded{};
    std::uint64_t dealer_unqualified{};
    std::uint64_t player_wins{};
    std::uint64_t ties{};
    std::uint64_t dealer_wins{};
    // Number of visible states where the action differs from exact with upcard.
    std::uint64_t decisions_different{};
    std::int64_t net_sum{};
    std::int64_t qualifying_win_net{};

    [[nodiscard]] std::uint64_t stake_sum() const noexcept { return deals + 2 * played; }
};

struct ExactResult {
    std::uint64_t player_hands{};
    std::uint64_t visible_states{};
    std::uint64_t deals{};
    std::uint64_t upcard_equal_ev{}; // Count of player hand plus upcard states.
    std::uint64_t blind_equal_ev{};  // Count of player hands.
    ExactPolicy with_upcard;
    ExactPolicy without_upcard;
    ExactPolicy wizard;
    ExactPolicy pair_or_better;
    ExactPolicy fold_all;
};

[[nodiscard]] std::int64_t play_net_sum(const HandScore& player, const DealerCounts& counts);

// Maximize net profit per original Ante. Fold on equal expected value.
[[nodiscard]] Action optimal_action(std::int64_t play_sum, std::uint64_t deals) noexcept;

[[nodiscard]] Action wizard_action(const HandScore& player, Card upcard) noexcept;

// An empty deck selects the standard 52-card deck. Persisted actions require the full deck.
[[nodiscard]] ExactResult analyze_exact(std::span<const Card> deck = {},
                                        OptimalPolicyTable* policy = nullptr);

} // namespace caribbean_stud_poker
