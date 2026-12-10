#include "ultimate_texas_holdem/rules.hpp"

#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace ultimate_texas_holdem;

void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class Function>
void check_invalid(Function function, std::string_view message) {
    try {
        function();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(std::string(message));
}

template <class... Names>
auto cards(Names... names) {
    return std::array{parse_card(names)...};
}

Score rank(const casino_holdem::Seven& hand) {
    const auto score = casino_holdem::rank_seven(hand);
    check(score == casino_holdem::rank_reference(hand), "rank matches independent five-card evaluator");
    return score;
}

void betting() {
    constexpr std::array streets{Street::preflop, Street::flop, Street::river};
    constexpr std::array actions{Action::check, Action::fold, Action::play_1x, Action::play_2x,
                                 Action::play_3x, Action::play_4x};
    constexpr bool legal[3][6]{{true, false, false, false, true, true},
                               {true, false, false, true, false, false},
                               {false, true, true, false, false, false}};
    for (std::size_t street = 0; street < streets.size(); ++street) {
        for (std::size_t choice = 0; choice < actions.size(); ++choice) {
            BettingRound round;
            for (std::size_t previous = 0; previous < street; ++previous) {
                round.apply(Action::check);
            }
            check(round.street() == streets[street] && !round.finished(), "checks advance visible street");
            check(legal_action(round.street(), actions[choice]) == legal[street][choice], "legal decision table");
            if (!legal[street][choice]) {
                check_invalid([&] { round.apply(actions[choice]); }, "illegal action accepted");
                check(round.street() == streets[street] && !round.finished(), "rejected action changed round");
            } else {
                round.apply(actions[choice]);
                if (actions[choice] != Action::check) {
                    check(round.terminal_action() == actions[choice], "terminal action retained");
                    for (auto action : actions) {
                        check_invalid([&] { round.apply(action); }, "second action after commitment accepted");
                    }
                }
            }
        }
    }
}

void deal_views() {
    const auto player = cards("As", "7c");
    const auto dealer = cards("Kh", "8h");
    const auto other_dealer = cards("Ac", "Kd");
    const auto board = cards("Qs", "Js", "2d", "3h", "Tc");
    const Deal deal{player, dealer, board};
    const Deal different_dealer{player, other_dealer, board};
    const Deal different_runout{player, dealer, cards("Qs", "Js", "2d", "9s", "9d")};
    check(deal.preflop_view() == different_dealer.preflop_view() &&
              deal.preflop_view() == different_runout.preflop_view() &&
              deal.preflop_view() == PreflopView{player}, "preflop information boundary");
    check(deal.flop_view() == different_dealer.flop_view() && deal.flop_view() == different_runout.flop_view() &&
              deal.flop_view() == FlopView{player, cards("Qs", "Js", "2d")}, "flop information boundary");
    check(deal.river_view() == different_dealer.river_view() && deal.river_view() == RiverView{player, board},
          "river information boundary");
    check_invalid([&] { (void)PreflopView{cards("As", "As")}; }, "duplicate hole card accepted");
    check_invalid([&] { (void)FlopView{player, cards("As", "Js", "2d")}; }, "overlapping flop accepted");
    check_invalid([&] { (void)RiverView{player, cards("Qs", "Js", "2d", "3h", "As")}; },
                  "overlapping final board accepted");
    check_invalid([&] { (void)Deal{player, cards("As", "Kh"), board}; }, "overlapping player and dealer");
    check_invalid([&] { (void)Deal{player, cards("Tc", "Kh"), board}; }, "overlapping board and dealer");
    check_invalid([&] { (void)Deal{player, dealer, cards("Qs", "Js", "2d", "Qs", "Tc")}; },
                  "duplicate board card accepted");
}

void main_settlement() {
    const auto board = cards("Kd", "9s", "6h", "4d", "2c");
    const auto high_ace = cards("As", "Jh");
    const auto high_king = cards("7c", "3c");
    const auto pair_twos = cards("2h", "Ts");
    const auto pair_aces = cards("Ac", "Ad");

    const auto unqualified_dealer_win = settle(Deal{high_king, high_ace, board}, Action::play_2x);
    check(unqualified_dealer_win == Settlement{Outcome::loss, false, {0, 2}, {-2, 2}, {-4, 4}, {}},
          "even an unqualified dealer can beat the player's Play and Blind");
    const auto unqualified_dealer_loss = settle(Deal{high_ace, high_king, board}, Action::play_2x);
    check(unqualified_dealer_loss == Settlement{Outcome::win, false, {0, 2}, {0, 2}, {4, 4}, {}},
          "unqualified dealer loss pushes Ante and pays Play");
    constexpr std::array plays{Action::play_1x, Action::play_2x, Action::play_3x, Action::play_4x};
    for (unsigned i = 0; i < plays.size(); ++i) {
        const auto stake = 2 * (i + 1);
        const auto win = settle(Deal{pair_aces, pair_twos, board}, plays[i]);
        check(win == Settlement{Outcome::win, true, {2, 2}, {0, 2}, {static_cast<int>(stake), stake}, {}},
              "a pair of twos qualifies and Play pays its exact multiplier");
        const auto loss = settle(Deal{pair_twos, pair_aces, board}, plays[i]);
        check(loss == Settlement{Outcome::loss, true, {-2, 2}, {-2, 2}, {-static_cast<int>(stake), stake}, {}},
              "qualifying loss charges each main wager");
        check(loss.main_stake() == 4 + stake && loss.main_net() == -static_cast<int>(4 + stake),
              "qualifying loss reconciles total stakes and net");
    }

    const Deal high_card_tie{cards("7c", "3c"), cards("7s", "3s"), cards("As", "Kd", "Qh", "9s", "8d")};
    check(settle(high_card_tie, Action::play_1x) == Settlement{Outcome::tie, false, {0, 2}, {0, 2}, {0, 2}, {}},
          "unqualified board-only high-card tie pushes all main wagers");
    const Deal royal_tie{cards("7c", "3c"), cards("7s", "3s"), cards("As", "Ks", "Qs", "Js", "Ts")};
    check(settle(royal_tie, Action::play_1x, true) ==
              Settlement{Outcome::tie, true, {0, 2}, {0, 2}, {0, 2}, {100, 2}},
          "board-only royal tie pushes Blind but pays Trips");
    check(settle(royal_tie, Action::fold, true) ==
              Settlement{Outcome::fold, true, {-2, 2}, {-2, 2}, {}, {100, 2}},
          "Fold against a qualifying dealer loses both opening wagers and leaves Trips live");
    check(settle(high_card_tie, Action::fold) ==
              Settlement{Outcome::fold, false, {-2, 2}, {-2, 2}, {}, {}},
          "Fold also loses both opening wagers against a nonqualifying dealer");
    check_invalid([&] { (void)settle(royal_tie, Action::check); }, "settling Check accepted");
}

void paytables() {
    struct Fixture {
        casino_holdem::Seven hand;
        Category category;
        int blind_net;
        int trips_net;
    };
    const std::array fixtures{
        Fixture{cards("As", "Ks", "Qs", "Js", "Ts", "3d", "2c"), Category::royal, 1000, 100},
        Fixture{cards("8s", "7s", "6s", "5s", "4s", "3d", "2c"), Category::straight_flush, 100, 80},
        Fixture{cards("Ac", "Ad", "Ah", "As", "Kc", "3d", "2c"), Category::quads, 20, 60},
        Fixture{cards("Ac", "Ad", "Ah", "Ks", "Kc", "3d", "2c"), Category::full_house, 6, 16},
        Fixture{cards("As", "Ks", "9s", "6s", "4s", "3d", "2c"), Category::flush, 3, 14},
        Fixture{cards("As", "5c", "4h", "3d", "2c", "Kh", "Td"), Category::straight, 2, 8},
        Fixture{cards("As", "Ac", "Ah", "3d", "2c", "Kh", "Td"), Category::trips, 0, 6},
        Fixture{cards("As", "Ac", "3h", "3d", "2c", "Kh", "Td"), Category::two_pair, 0, -2},
        Fixture{cards("As", "Ac", "9h", "3d", "2c", "Kh", "Td"), Category::pair, 0, -2},
        Fixture{cards("As", "8c", "9h", "3d", "2c", "Kh", "Td"), Category::high, 0, -2}
    };
    const auto dealer = rank(cards("Ks", "8c", "9h", "3d", "2c", "Qh", "Td"));
    for (const auto& fixture : fixtures) {
        const auto player = rank(fixture.hand);
        check(casino_holdem::category(player) == fixture.category, "paytable fixture category");
        const auto win = settle_scores(player, dealer, Action::play_1x, true);
        check(win.outcome == Outcome::win && win.blind == Wager{fixture.blind_net, 2} &&
                  win.trips == Wager{fixture.trips_net, 2}, "each Blind and Trips payout matches its table");
        check(win.net() == win.main_net() + fixture.trips_net && win.stake() == win.main_stake() + 2,
              "Trips stake and net reconcile independently");
        const auto fold = settle_scores(player, dealer, Action::fold, true);
        check(fold.main_net() == fold_net && fold.play.stake == 0 && fold.trips == win.trips, "Trips after Fold");
    }

    const Deal flush_loss{cards("2h", "3h"), cards("Ah", "Kh"), cards("Qh", "9h", "7h", "5c", "6c")};
    const auto loss = settle(flush_loss, Action::play_1x, true);
    check(loss.outcome == Outcome::loss && loss.blind == Wager{-2, 2} && loss.trips == Wager{14, 2},
          "losing flush forfeits Blind and pays Trips");
}

} // namespace

int main() {
    try {
        betting();
        deal_views();
        main_settlement();
        paytables();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
