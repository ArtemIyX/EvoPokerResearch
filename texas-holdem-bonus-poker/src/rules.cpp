#include "thbp/rules.hpp"

#include <numeric>

namespace thbp {

Deal::Deal(Hole player, Hole dealer, Board board)
    : player_(player), dealer_(dealer), board_(board) {
    casino_holdem::require_distinct(player, dealer, board);
}

int Settlement::net() const {
    return std::accumulate(wagers.begin(), wagers.end(), 0,
                           [](int sum, Wager wager) { return sum + wager.net; });
}

unsigned Settlement::stake() const {
    return std::accumulate(wagers.begin(), wagers.end(), 0U,
                           [](unsigned sum, Wager wager) { return sum + wager.stake; });
}

Settlement fold() {
    return {Outcome::fold, {{{fold_net, 1}, {}, {}, {}}}};
}

Settlement settle_scores(Score player, Score dealer, bool flop_bet, bool turn_bet) {
    const int sign = (player > dealer) - (player < dealer);
    const auto outcome = sign > 0 ? Outcome::win : sign < 0 ? Outcome::loss : Outcome::tie;
    const auto ante_net = sign > 0 && casino_holdem::category(player) < Category::straight ? 0 : sign;
    return {outcome, {{{ante_net, 1}, {2 * sign, 2},
                      {flop_bet * sign, flop_bet}, {turn_bet * sign, turn_bet}}}};
}

Settlement settle(const Deal& deal, bool flop_bet, bool turn_bet) {
    const auto board = casino_holdem::detail::suit_masks(deal.board());
    return settle_scores(casino_holdem::detail::rank_pair(board, deal.player()[0], deal.player()[1]),
                         casino_holdem::detail::rank_pair(board, deal.dealer()[0], deal.dealer()[1]),
                         flop_bet, turn_bet);
}

} // namespace thbp
