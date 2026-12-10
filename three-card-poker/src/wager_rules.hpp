#pragma once

#include "three_card_poker/hand_evaluation.hpp"

namespace three_card_poker::detail {

enum class PlayedOutcome { dealer_unqualified, player_win, dealer_win, tie };

struct MainMultipliers {
    int ante;
    int play;
};

inline constexpr int fold_ante_multiplier = -1;
inline constexpr ThreeCardScore q64_cutoff{ThreeCardCategory::high_card, {12, 6, 4}};

constexpr PlayedOutcome played_outcome(const ThreeCardScore& player, const ThreeCardScore& dealer,
                                       bool qualifies) noexcept
{
    if (!qualifies) {
        return PlayedOutcome::dealer_unqualified;
    }
    const auto comparison = player <=> dealer;
    if (comparison > 0) {
        return PlayedOutcome::player_win;
    }
    if (comparison < 0) {
        return PlayedOutcome::dealer_win;
    }
    return PlayedOutcome::tie;
}

constexpr MainMultipliers main_multipliers(PlayedOutcome outcome) noexcept
{
    switch (outcome) {
    case PlayedOutcome::dealer_unqualified: return {1, 0};
    case PlayedOutcome::player_win: return {1, 1};
    case PlayedOutcome::dealer_win: return {-1, -1};
    case PlayedOutcome::tie: return {0, 0};
    }
    return {0, 0};
}

constexpr int ante_bonus_multiplier(ThreeCardCategory category) noexcept
{
    switch (category) {
    case ThreeCardCategory::straight_flush: return 5;
    case ThreeCardCategory::three_of_a_kind: return 4;
    case ThreeCardCategory::straight: return 1;
    default: return 0;
    }
}

constexpr int pair_plus_multiplier(const ThreeCardScore& score) noexcept
{
    switch (score.category) {
    case ThreeCardCategory::straight_flush: return score.is_mini_royal() ? 100 : 40;
    case ThreeCardCategory::three_of_a_kind: return 30;
    case ThreeCardCategory::straight: return 5;
    case ThreeCardCategory::flush: return 4;
    case ThreeCardCategory::pair: return 1;
    default: return -1;
    }
}

constexpr int six_card_bonus_multiplier(const FiveCardScore& score) noexcept
{
    switch (score.category) {
    case FiveCardCategory::straight_flush: return score.is_royal_flush() ? 1000 : 200;
    case FiveCardCategory::four_of_a_kind: return 100;
    case FiveCardCategory::full_house: return 20;
    case FiveCardCategory::flush: return 15;
    case FiveCardCategory::straight: return 10;
    case FiveCardCategory::three_of_a_kind: return 7;
    default: return -1;
    }
}

} // namespace three_card_poker::detail
