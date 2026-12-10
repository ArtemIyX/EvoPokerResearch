#include "prepared_settlement.hpp"
#include "wager_rules.hpp"

#include <stdexcept>

namespace three_card_poker {

std::int64_t Settlement::total_stake() const noexcept
{
    return ante.stake + play.stake + pair_plus.stake + six_card_bonus.stake;
}

std::int64_t Settlement::main_net() const noexcept
{
    return ante.net + play.net + ante_bonus.net;
}

std::int64_t Settlement::total_net() const noexcept
{
    return main_net() + pair_plus.net + six_card_bonus.net;
}

bool dealer_qualifies(const ThreeCardScore& dealer) noexcept
{
    return dealer.category != ThreeCardCategory::high_card || dealer.ranks[0] >= 12;
}

Settlement settle(const ThreeCards& player, const ThreeCards& dealer, Action action, Stakes stakes)
{
    if (stakes.ante <= 0 || stakes.pair_plus < 0 || stakes.six_card_bonus < 0) {
        throw std::invalid_argument("Ante must be positive and side stakes must be nonnegative");
    }
    if (action != Action::fold && action != Action::play) {
        throw std::invalid_argument("Action must be Fold or Play");
    }

    const SixCards deal{player[0], player[1], player[2], dealer[0], dealer[1], dealer[2]};
    validate_distinct_cards(deal);
    const auto six_card_multiplier = stakes.six_card_bonus != 0
        ? detail::six_card_bonus_multiplier(best_five_of_six(deal)) : 0;
    return detail::settle_prepared(evaluate_three(player), evaluate_three(dealer), action, stakes,
                                   six_card_multiplier);
}

Settlement detail::settle_prepared(const ThreeCardScore& player_score, const ThreeCardScore& dealer_score,
                                   Action action, Stakes stakes, int six_card_multiplier) noexcept
{
    Settlement result{
        .action = action,
        .dealer_qualifies = dealer_qualifies(dealer_score),
        .showdown = std::nullopt,
        .ante = {stakes.ante},
        .play = {},
        .ante_bonus = {},
        .pair_plus = {stakes.pair_plus},
        .six_card_bonus = {stakes.six_card_bonus},
    };

    if (action == Action::fold) {
        result.ante.net = result.ante.stake * detail::fold_ante_multiplier;
    } else {
        using detail::PlayedOutcome;
        const auto outcome = detail::played_outcome(player_score, dealer_score, result.dealer_qualifies);
        const auto multipliers = detail::main_multipliers(outcome);
        result.play.stake = result.ante.stake;
        result.ante.net = result.ante.stake * multipliers.ante;
        result.play.net = result.play.stake * multipliers.play;
        result.ante_bonus.net = result.ante.stake
            * detail::ante_bonus_multiplier(player_score.category);
        switch (outcome) {
        case PlayedOutcome::dealer_unqualified: break;
        case PlayedOutcome::player_win: result.showdown = Showdown::player_win; break;
        case PlayedOutcome::dealer_win: result.showdown = Showdown::dealer_win; break;
        case PlayedOutcome::tie: result.showdown = Showdown::tie; break;
        }
    }

    result.pair_plus.net = result.pair_plus.stake * detail::pair_plus_multiplier(player_score);
    result.six_card_bonus.net = result.six_card_bonus.stake * six_card_multiplier;
    return result;
}

} // namespace three_card_poker
