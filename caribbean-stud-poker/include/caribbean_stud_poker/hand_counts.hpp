#pragma once

#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace caribbean_stud_poker {

// Indexed by HandCategory, from high card through royal flush.
using HandCounts = std::array<std::uint64_t,
                              static_cast<std::size_t>(HandCategory::royal_flush) + 1>;

struct FiveCardCounts {
    HandCounts categories{};
    std::uint64_t dealer_qualifying{};
};

struct BonusCounts {
    HandCounts categories{};
    std::uint64_t outcomes{};
    std::int64_t net_sum{}; // Sum of net returns from one Bonus unit per outcome.
};

[[nodiscard]] FiveCardCounts count_five_card_hands();

// Each unordered six-card set represents six equally likely choices of upcard.
[[nodiscard]] BonusCounts count_bonus_hands();

} // namespace caribbean_stud_poker
