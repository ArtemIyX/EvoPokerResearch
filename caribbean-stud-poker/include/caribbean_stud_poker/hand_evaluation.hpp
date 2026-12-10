#pragma once

#include "caribbean_stud_poker/cards.hpp"

#include <array>
#include <compare>
#include <cstdint>

namespace caribbean_stud_poker {

using SixCards = std::array<Card, 6>;

// Ordered from weakest to strongest.
enum class HandCategory {
    high_card,
    pair,
    two_pair,
    three_of_a_kind,
    straight,
    flush,
    full_house,
    four_of_a_kind,
    straight_flush,
    royal_flush,
};

struct HandScore {
    HandCategory category{};
    // Tie-break ranks in priority order, with unused entries set to zero.
    std::array<std::uint8_t, 5> ranks{};

    constexpr auto operator<=>(const HandScore&) const = default;
};

// Both functions accept cards in any order and throw std::invalid_argument on duplicates.
[[nodiscard]] HandScore evaluate_five(const FiveCards& cards);
[[nodiscard]] HandScore best_five_of_six(const SixCards& cards);

} // namespace caribbean_stud_poker
