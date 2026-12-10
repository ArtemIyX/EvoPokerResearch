#include "caribbean_stud_poker/settlement.hpp"

#include <stdexcept>

namespace caribbean_stud_poker {

std::int64_t Settlement::main_net() const noexcept
{
    return ante.net + play.net;
}

std::int64_t Settlement::total_net() const noexcept
{
    return main_net() + bonus.net;
}

std::int64_t Settlement::total_stake() const noexcept
{
    return ante.stake + play.stake + bonus.stake;
}

bool dealer_qualifies(const HandScore& dealer) noexcept
{
    return dealer.category != HandCategory::high_card ||
           (dealer.ranks[0] == 14 && dealer.ranks[1] == 13);
}

int play_multiplier(HandCategory category)
{
    switch (category) {
    case HandCategory::high_card:
    case HandCategory::pair:            return 1;
    case HandCategory::two_pair:        return 2;
    case HandCategory::three_of_a_kind: return 3;
    case HandCategory::straight:        return 5;
    case HandCategory::flush:           return 7;
    case HandCategory::full_house:      return 10;
    case HandCategory::four_of_a_kind:  return 25;
    case HandCategory::straight_flush:  return 50;
    case HandCategory::royal_flush:     return 100;
    }
    throw std::invalid_argument("invalid hand category");
}

int bonus_net(HandCategory category)
{
    switch (category) {
    case HandCategory::high_card:
    case HandCategory::pair:
    case HandCategory::two_pair:        return -1;
    case HandCategory::three_of_a_kind: return 7;
    case HandCategory::straight:        return 10;
    case HandCategory::flush:           return 15;
    case HandCategory::full_house:      return 20;
    case HandCategory::four_of_a_kind:  return 100;
    case HandCategory::straight_flush:  return 200;
    case HandCategory::royal_flush:     return 1000;
    }
    throw std::invalid_argument("invalid hand category");
}

HandScore evaluate_bonus(const VisibleState& visible)
{
    const auto player = visible.player();
    return best_five_of_six({
        player[0], player[1], player[2], player[3], player[4], visible.dealer_upcard(),
    });
}

WagerResult settle_bonus(const VisibleState& visible, std::int32_t stake)
{
    if (stake < 0) {
        throw std::invalid_argument("Bonus stake must be nonnegative");
    }
    if (stake == 0) {
        return {};
    }
    return {stake, std::int64_t{stake} * bonus_net(evaluate_bonus(visible).category)};
}

Settlement settle(const Deal& deal, Action action, Stakes stakes)
{
    if (stakes.ante <= 0) {
        throw std::invalid_argument("Ante must be positive");
    }
    if (action != Action::fold && action != Action::play) {
        throw std::invalid_argument("action must be Fold or Play");
    }

    const auto visible = deal.visible_state();
    const auto bonus = settle_bonus(visible, stakes.bonus);
    const auto hidden = deal.dealer_hidden();
    const auto dealer = evaluate_five({
        visible.dealer_upcard(), hidden[0], hidden[1], hidden[2], hidden[3],
    });
    const auto qualifies = dealer_qualifies(dealer);
    const std::int64_t ante = stakes.ante;

    if (action == Action::fold) {
        return {MainOutcome::folded, qualifies, {ante, -ante}, {}, bonus};
    }

    const auto play = 2 * ante;
    if (!qualifies) {
        return {MainOutcome::dealer_unqualified, false, {ante, ante}, {play, 0}, bonus};
    }

    const auto player = evaluate_five(visible.player());
    if (player > dealer) {
        return {MainOutcome::player_win, true, {ante, ante},
                {play, play * play_multiplier(player.category)}, bonus};
    }
    if (player < dealer) {
        return {MainOutcome::dealer_win, true, {ante, -ante}, {play, -play}, bonus};
    }
    return {MainOutcome::tie, true, {ante, 0}, {play, 0}, bonus};
}

} // namespace caribbean_stud_poker
