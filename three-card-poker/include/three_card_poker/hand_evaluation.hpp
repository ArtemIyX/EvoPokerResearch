#pragma once

#include "three_card_poker/cards.hpp"

#include <array>
#include <compare>
#include <cstdint>

namespace three_card_poker {

enum class ThreeCardCategory {
    high_card,
    pair,
    flush,
    straight,
    three_of_a_kind,
    straight_flush,
};

enum class FiveCardCategory {
    high_card,
    pair,
    two_pair,
    three_of_a_kind,
    straight,
    flush,
    full_house,
    four_of_a_kind,
    straight_flush,
};

// Categories are declared weakest to strongest. Rank keys store the tiebreakers
// in priority order, with unused entries set to zero.
struct ThreeCardScore {
    ThreeCardCategory category{};
    std::array<std::uint8_t, 3> ranks{};

    constexpr auto operator<=>(const ThreeCardScore&) const = default;

    constexpr bool is_mini_royal() const noexcept
    {
        return category == ThreeCardCategory::straight_flush && ranks[0] == 14;
    }
};

struct FiveCardScore {
    FiveCardCategory category{};
    std::array<std::uint8_t, 5> ranks{};

    constexpr auto operator<=>(const FiveCardScore&) const = default;

    constexpr bool is_royal_flush() const noexcept
    {
        return category == FiveCardCategory::straight_flush && ranks[0] == 14;
    }
};

// Repeated cards are rejected with std::invalid_argument.
ThreeCardScore evaluate_three(const ThreeCards& cards);
FiveCardScore evaluate_five(const FiveCards& cards);
FiveCardScore best_five_of_six(const SixCards& cards);

}
