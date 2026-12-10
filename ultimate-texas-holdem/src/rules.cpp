#include "ultimate_texas_holdem/rules.hpp"

#include <stdexcept>

namespace ultimate_texas_holdem {
namespace {

int blind_win_net(Score player) {
    switch (casino_holdem::category(player)) {
    case Category::royal: return 500 * ante_units;
    case Category::straight_flush: return 50 * ante_units;
    case Category::quads: return 10 * ante_units;
    case Category::full_house: return 3 * ante_units;
    case Category::flush: return 3;
    case Category::straight: return ante_units;
    default: return 0;
    }
}

Wager settle_trips(Score player) {
    switch (casino_holdem::category(player)) {
    case Category::royal: return {50 * ante_units, ante_units};
    case Category::straight_flush: return {40 * ante_units, ante_units};
    case Category::quads: return {30 * ante_units, ante_units};
    case Category::full_house: return {8 * ante_units, ante_units};
    case Category::flush: return {7 * ante_units, ante_units};
    case Category::straight: return {4 * ante_units, ante_units};
    case Category::trips: return {3 * ante_units, ante_units};
    default: return {-ante_units, ante_units};
    }
}

} // namespace

void BettingRound::apply(Action action) {
    if (finished() || !legal_action(street_, action)) {
        throw std::invalid_argument("illegal action for current betting state");
    }
    if (action == Action::check) {
        street_ = street_ == Street::preflop ? Street::flop : Street::river;
    } else {
        action_ = action;
    }
}

PreflopView::PreflopView(Hole player) : player_(player) {
    casino_holdem::require_distinct(player_);
}

FlopView::FlopView(Hole player, Flop flop) : player_(player), flop_(flop) {
    casino_holdem::require_distinct(player_, flop_);
}

RiverView::RiverView(Hole player, Board board) : player_(player), board_(board) {
    casino_holdem::require_distinct(player_, board_);
}

Deal::Deal(Hole player, Hole dealer, Board board) : player_(player), dealer_(dealer), board_(board) {
    casino_holdem::require_distinct(player_, dealer_, board_);
}

PreflopView Deal::preflop_view() const {
    return PreflopView{player_};
}

FlopView Deal::flop_view() const {
    return {player_, Flop{board_[0], board_[1], board_[2]}};
}

RiverView Deal::river_view() const {
    return {player_, board_};
}

Settlement settle_scores(Score player, Score dealer, Action action, bool trips) {
    const auto play_stake = ante_units * play_multiplier(action);
    if (action != Action::fold && play_stake == 0) {
        throw std::invalid_argument("settlement requires Fold or a Play wager");
    }

    const auto trips_result = trips ? settle_trips(player) : Wager{};
    const auto qualifies = dealer_qualifies(dealer);
    if (action == Action::fold) {
        return {Outcome::fold, qualifies, {-ante_units, ante_units}, {-ante_units, ante_units}, {}, trips_result};
    }

    const int ante_net = qualifies ? ante_units : 0;
    const auto play_net = static_cast<int>(play_stake);
    if (player > dealer) {
        return {Outcome::win, qualifies, {ante_net, ante_units}, {blind_win_net(player), ante_units},
                {play_net, play_stake}, trips_result};
    }
    if (player < dealer) {
        return {Outcome::loss, qualifies, {-ante_net, ante_units}, {-ante_units, ante_units},
                {-play_net, play_stake}, trips_result};
    }
    return {Outcome::tie, qualifies, {0, ante_units}, {0, ante_units}, {0, play_stake}, trips_result};
}

Settlement settle(const Deal& deal, Action action, bool trips) {
    const auto board = casino_holdem::detail::suit_masks(deal.board());
    const auto& player = deal.player();
    const auto& dealer = deal.dealer();
    return settle_scores(casino_holdem::detail::rank_pair(board, player[0], player[1]),
                         casino_holdem::detail::rank_pair(board, dealer[0], dealer[1]), action, trips);
}

} // namespace ultimate_texas_holdem
