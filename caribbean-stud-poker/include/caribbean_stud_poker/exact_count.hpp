#pragma once

#include "caribbean_stud_poker/deal.hpp"
#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <cstdint>
#include <functional>
#include <span>

namespace caribbean_stud_poker {

struct DealerCounts {
    std::uint64_t unqualified{};
    std::uint64_t wins{};   // Player beats a qualifying dealer.
    std::uint64_t ties{};
    std::uint64_t losses{}; // Qualifying dealer beats the player.

    [[nodiscard]] std::uint64_t total() const noexcept;
    bool operator==(const DealerCounts&) const = default;
};

struct ExactState {
    FiveCards player; // Ascending card ID order, including after suit permutation.
    Card upcard;
    HandScore score;
    DealerCounts counts;
};

// An empty deck selects all 52 cards. Alternate decks must contain at least
// ten distinct cards, including any visible cards supplied to a query.
[[nodiscard]] DealerCounts count_dealer_reference(const VisibleState& visible,
                                                  std::span<const Card> deck = {});

// Each concrete player/upcard state is visited once. Full-deck suit symmetry
// reduces counting work before expanding the rows back to concrete suits.
void visit_exact_states(const std::function<void(const ExactState&)>& visitor,
                        std::span<const Card> deck = {});

} // namespace caribbean_stud_poker
