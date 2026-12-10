#include "three_card_poker/cards.hpp"
#include "three_card_poker/hand_evaluation.hpp"
#include "three_card_poker/settlement.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace three_card_poker;
using Three = ThreeCardCategory;
using Five = FiveCardCategory;

void check(bool condition, std::string_view description)
{
    if (!condition) {
        throw std::runtime_error(std::string{description});
    }
}

template<typename Call>
void check_invalid(Call call, std::string_view description)
{
    try {
        call();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(std::string{description});
}

Card card(std::string_view label)
{
    constexpr std::string_view ranks = "23456789TJQKA";
    constexpr std::string_view suits = "cdhs";
    check(label.size() == 2, "card fixture must have rank and suit");
    const auto rank = ranks.find(label[0]);
    const auto suit = suits.find(label[1]);
    check(rank != std::string_view::npos && suit != std::string_view::npos,
          "card fixture contains an unknown rank or suit");
    return Card{static_cast<unsigned>(13 * suit + rank)};
}

template<typename... Labels>
auto hand(Labels... labels)
{
    return std::array{card(labels)...};
}

void test_hands()
{
    check(Card{0}.rank() == 2 && Card{0}.suit() == 0, "lowest card ID");
    check(Card{51}.rank() == 14 && Card{51}.suit() == 3, "highest card ID");
    check_invalid([] { static_cast<void>(Card{52}); }, "out-of-range card accepted");

    struct ThreeCase {
        const char* name;
        ThreeCards cards;
        Three category;
        int primary_rank;
        bool mini_royal = false;
    };
    const ThreeCase three_cases[] = {
        {"K-A-2 does not wrap", hand("Ks", "Ad", "2c"), Three::high_card, 14},
        {"pair", hand("7s", "7d", "Ac"), Three::pair, 7},
        {"flush", hand("Ks", "9s", "2s"), Three::flush, 13},
        {"wheel", hand("As", "2d", "3c"), Three::straight, 3},
        {"ace-high straight", hand("As", "Kd", "Qc"), Three::straight, 14},
        {"trips", hand("7s", "7d", "7c"), Three::three_of_a_kind, 7},
        {"wheel straight flush", hand("As", "2s", "3s"), Three::straight_flush, 3},
        {"mini royal", hand("As", "Ks", "Qs"), Three::straight_flush, 14, true},
    };
    for (const auto& fixture : three_cases) {
        const auto score = evaluate_three(fixture.cards);
        check(score.category == fixture.category && score.ranks[0] == fixture.primary_rank
                  && score.is_mini_royal() == fixture.mini_royal,
              fixture.name);
    }

    struct ThreeOrder {
        const char* name;
        ThreeCards weaker;
        ThreeCards stronger;
    };
    const ThreeOrder three_ordering[] = {
        {"three-card straight beats flush", hand("As", "Ks", "9s"), hand("As", "2d", "3c")},
        {"wheel ranks below four-high straight", hand("As", "2d", "3c"), hand("2s", "3d", "4c")},
        {"pair kicker breaks tie", hand("9s", "9d", "Kc"), hand("9h", "9c", "As")},
        {"pair rank takes precedence over kicker", hand("9s", "9d", "Ac"), hand("Ts", "Td", "2c")},
        {"third high card breaks tie", hand("As", "Kd", "2c"), hand("Ah", "Ks", "3d")},
        {"third flush card breaks tie", hand("As", "Ks", "2s"), hand("Ah", "Kh", "3h")},
    };
    for (const auto& fixture : three_ordering) {
        check(evaluate_three(fixture.weaker) < evaluate_three(fixture.stronger), fixture.name);
    }
    check(evaluate_three(hand("Qs", "8d", "3c")) == evaluate_three(hand("Qh", "8s", "3d")),
          "suits do not break a rank tie");
    check_invalid([] { static_cast<void>(evaluate_three(hand("As", "As", "2d"))); },
                  "three-card evaluator accepted a duplicate");

    struct FiveCase {
        const char* name;
        FiveCards cards;
        Five category;
        int primary_rank;
        bool royal_flush = false;
    };
    const FiveCase five_cases[] = {
        {"five-card high card", hand("As", "Kd", "9c", "6h", "2s"), Five::high_card, 14},
        {"five-card pair", hand("9s", "9d", "Ac", "6h", "2s"), Five::pair, 9},
        {"five-card two pair", hand("9s", "9d", "6c", "6h", "As"), Five::two_pair, 9},
        {"five-card trips", hand("9s", "9d", "9c", "6h", "2s"), Five::three_of_a_kind, 9},
        {"five-card wheel", hand("As", "2d", "3c", "4h", "5s"), Five::straight, 5},
        {"five-card broadway", hand("As", "Kd", "Qc", "Jh", "Ts"), Five::straight, 14},
        {"five-card flush", hand("As", "Js", "9s", "6s", "3s"), Five::flush, 14},
        {"five-card full house", hand("9s", "9d", "9c", "6h", "6s"), Five::full_house, 9},
        {"five-card quads", hand("9s", "9d", "9c", "9h", "As"), Five::four_of_a_kind, 9},
        {"five-card wheel straight flush", hand("As", "2s", "3s", "4s", "5s"), Five::straight_flush, 5},
        {"royal flush", hand("As", "Ks", "Qs", "Js", "Ts"), Five::straight_flush, 14, true},
        {"five-card K-A-2 does not wrap", hand("Qs", "Kd", "Ac", "2h", "3s"), Five::high_card, 14},
    };
    for (const auto& fixture : five_cases) {
        const auto score = evaluate_five(fixture.cards);
        check(score.category == fixture.category && score.ranks[0] == fixture.primary_rank
                  && score.is_royal_flush() == fixture.royal_flush,
              fixture.name);
    }

    check(evaluate_five(hand("As", "Kd", "Qc", "Jh", "Ts"))
              < evaluate_five(hand("As", "Js", "9s", "6s", "3s")),
          "five-card flush beats straight");
    check(evaluate_five(hand("9s", "9d", "6c", "6h", "As"))
              < evaluate_five(hand("9h", "9c", "7c", "7h", "2d")),
          "second pair takes precedence over kicker");
    check(evaluate_five(hand("9s", "9d", "Ac", "7h", "2s"))
              < evaluate_five(hand("9h", "9c", "Ah", "7c", "3d")),
          "third five-card pair kicker breaks tie");
    check_invalid([] { static_cast<void>(evaluate_five(hand("As", "As", "2d", "3c", "4h"))); },
                  "five-card evaluator accepted a duplicate");
    check_invalid([] { static_cast<void>(best_five_of_six(hand("As", "Kd", "Qc", "Jh", "Ts", "As"))); },
                  "best-of-six evaluator accepted a duplicate");

    const auto five = evaluate_five(hand("As", "Ks", "Qs", "Js", "Ts"));
    check(best_five_of_six(hand("2d", "As", "Ks", "Qs", "Js", "Ts")) == five,
          "best of six can discard its first card");
    check(best_five_of_six(hand("As", "Ks", "Qs", "Js", "Ts", "2d")) == five,
          "best of six can discard its last card");
    check(best_five_of_six(hand("As", "Ks", "2d", "Qs", "Js", "Ts")) == five,
          "best of six can discard a middle card");

    check(!dealer_qualifies(evaluate_three(hand("Js", "Td", "8c"))), "jack high fails to qualify");
    check(dealer_qualifies(evaluate_three(hand("Qs", "3d", "2c"))), "queen high qualifies");
    check(dealer_qualifies(evaluate_three(hand("2s", "2d", "3c"))), "lowest pair qualifies");
}

void test_settlement()
{
    struct MainCase {
        const char* name;
        ThreeCards player;
        ThreeCards dealer;
        Action action;
        bool qualified;
        std::optional<Showdown> showdown;
        std::int64_t ante_net;
        std::int64_t play_net;
        std::int64_t bonus_net = 0;
    };
    const MainCase main_cases[] = {
        {"fold forfeits exactly one Ante", hand("7c", "4d", "2s"), hand("Kd", "8s", "3h"),
         Action::fold, true, std::nullopt, -1, 0},
        {"Play pushes against a stronger nonqualifying dealer", hand("7c", "4d", "2s"), hand("Jd", "8s", "3h"),
         Action::play, false, std::nullopt, 1, 0},
        {"both bets win against a weaker qualifying dealer", hand("Ac", "7d", "4s"), hand("Qd", "8s", "3h"),
         Action::play, true, Showdown::player_win, 1, 1},
        {"both bets lose against a stronger qualifying dealer", hand("Qd", "8s", "3h"), hand("Ac", "7d", "4s"),
         Action::play, true, Showdown::dealer_win, -1, -1},
        {"both bets push on a qualifying tie", hand("Qc", "8d", "3s"), hand("Qd", "8s", "3h"),
         Action::play, true, Showdown::tie, 0, 0},
        {"Ante Bonus still pays after a showdown loss", hand("3s", "4d", "5c"), hand("6d", "7c", "8h"),
         Action::play, true, Showdown::dealer_win, -1, -1, 1},
    };
    for (const auto& fixture : main_cases) {
        const auto result = settle(fixture.player, fixture.dealer, fixture.action);
        const std::int64_t expected_play_stake = fixture.action == Action::play ? 1 : 0;
        const auto expected_net = fixture.ante_net + fixture.play_net + fixture.bonus_net;
        check(result.action == fixture.action && result.dealer_qualifies == fixture.qualified
                  && result.showdown == fixture.showdown && result.ante.stake == 1
                  && result.ante.net == fixture.ante_net && result.play.stake == expected_play_stake
                  && result.play.net == fixture.play_net && result.ante_bonus.stake == 0
                  && result.ante_bonus.net == fixture.bonus_net && result.pair_plus.stake == 0
                  && result.pair_plus.net == 0 && result.six_card_bonus.stake == 0
                  && result.six_card_bonus.net == 0 && result.main_net() == expected_net
                  && result.total_net() == expected_net && result.total_stake() == 1 + expected_play_stake,
              fixture.name);
    }

    struct AnteAndPairPlusCase {
        const char* name;
        ThreeCards player;
        std::int64_t bonus;
        std::int64_t pair_plus;
    };
    const AnteAndPairPlusCase ante_and_pair_plus_cases[] = {
        {"mini royal", hand("As", "Ks", "Qs"), 5, 100},
        {"straight flush", hand("7s", "6s", "5s"), 5, 40},
        {"three of a kind", hand("7s", "7d", "7c"), 4, 30},
        {"straight", hand("7s", "6d", "5c"), 1, 5},
        {"flush", hand("Ks", "9s", "2s"), 0, 4},
        {"pair", hand("7s", "7d", "Ac"), 0, 1},
        {"high card", hand("Ks", "9d", "2s"), 0, -1},
    };
    for (const auto& fixture : ante_and_pair_plus_cases) {
        const auto dealer = hand("Jh", "8d", "2c");
        const auto fold = settle(fixture.player, dealer, Action::fold, Stakes{3, 5, 0});
        const auto play = settle(fixture.player, dealer, Action::play, Stakes{3, 5, 0});
        check(fold.main_net() == -3 && fold.ante_bonus.net == 0 && fold.pair_plus.stake == 5
                  && fold.pair_plus.net == 5 * fixture.pair_plus
                  && play.ante_bonus.stake == 0 && play.ante_bonus.net == 3 * fixture.bonus
                  && play.pair_plus.stake == 5 && play.pair_plus.net == fold.pair_plus.net,
              fixture.name);
    }

    struct SixCase {
        const char* name;
        ThreeCards player;
        ThreeCards dealer;
        std::int64_t payout;
    };
    const SixCase six_cases[] = {
        {"6 Card Bonus royal flush", hand("As", "Ks", "Qs"), hand("Js", "Ts", "2d"), 1000},
        {"6 Card Bonus straight flush", hand("9s", "8s", "7s"), hand("6s", "5s", "Ad"), 200},
        {"6 Card Bonus quads", hand("9s", "9h", "Ac"), hand("9d", "9c", "2s"), 100},
        {"6 Card Bonus full house", hand("9s", "9h", "Ac"), hand("9d", "8c", "8s"), 20},
        {"6 Card Bonus flush", hand("As", "Js", "9s"), hand("6s", "3s", "Kd"), 15},
        {"6 Card Bonus straight", hand("9s", "8h", "Ac"), hand("7d", "6c", "5s"), 10},
        {"6 Card Bonus trips", hand("9s", "9h", "Ac"), hand("9d", "5c", "2s"), 7},
        {"6 Card Bonus two pair loses", hand("9s", "9h", "Ac"), hand("5d", "5c", "2s"), -1},
    };
    for (const auto& fixture : six_cases) {
        for (const auto action : {Action::fold, Action::play}) {
            const auto result = settle(fixture.player, fixture.dealer, action, Stakes{1, 0, 2});
            check(result.six_card_bonus.stake == 2 && result.six_card_bonus.net == 2 * fixture.payout,
                  fixture.name);
        }
    }

    const auto player = hand("As", "Ks", "Qs");
    const auto dealer = hand("Js", "Ts", "2d");
    const auto folded = settle(player, dealer, Action::fold, Stakes{2, 3, 5});
    check(folded.main_net() == -2 && folded.pair_plus.net == 300 && folded.six_card_bonus.net == 5000
              && folded.total_stake() == 10 && folded.total_net() == 5298,
          "both side wagers pay after fold and reconcile with the lost Ante");

    constexpr auto max_stake = std::numeric_limits<std::int32_t>::max();
    const auto large = settle(player, dealer, Action::play, Stakes{max_stake, max_stake, max_stake});
    check(large.six_card_bonus.net == 1000LL * max_stake && large.total_stake() == 4LL * max_stake,
          "payout and total stake arithmetic widens before calculation");

    check_invalid([&] { static_cast<void>(settle(player, dealer, Action::fold, Stakes{0, 0, 0})); },
                  "zero Ante accepted");
    check_invalid([&] { static_cast<void>(settle(player, dealer, Action::fold, Stakes{-1, 0, 0})); },
                  "negative Ante accepted");
    check_invalid([&] { static_cast<void>(settle(player, dealer, Action::fold, Stakes{1, -1, 0})); },
                  "negative Pair Plus stake accepted");
    check_invalid([&] { static_cast<void>(settle(player, dealer, Action::fold, Stakes{1, 0, -1})); },
                  "negative 6 Card Bonus stake accepted");
    check_invalid([&] { static_cast<void>(settle(player, dealer, static_cast<Action>(99))); },
                  "invalid action accepted");
    check_invalid([&] { static_cast<void>(settle(player, hand("As", "Ts", "2d"), Action::fold)); },
                  "duplicate card across player and dealer accepted");
}

void test_enumeration()
{
    std::array<unsigned, 6> counts{};
    unsigned mini_royals = 0;
    for (unsigned first = 0; first < 50; ++first) {
        for (unsigned second = first + 1; second < 51; ++second) {
            for (unsigned third = second + 1; third < 52; ++third) {
                const ThreeCards cards{Card{first}, Card{second}, Card{third}};
                const auto score = evaluate_three(cards);
                ++counts.at(static_cast<std::size_t>(score.category));
                if (score.is_mini_royal()) {
                    ++mini_royals;
                }
                std::array<std::size_t, 3> order{0, 1, 2};
                while (std::next_permutation(order.begin(), order.end())) {
                    check(evaluate_three({cards[order[0]], cards[order[1]], cards[order[2]]}) == score,
                          "three-card score changed under card permutation");
                }
                std::array<unsigned, 4> suits{0, 1, 2, 3};
                while (std::next_permutation(suits.begin(), suits.end())) {
                    const auto relabel = [&](Card value) {
                        return Card{13 * suits[value.suit()] + static_cast<unsigned>(value.rank()) - 2};
                    };
                    check(evaluate_three({relabel(cards[0]), relabel(cards[1]), relabel(cards[2])}) == score,
                          "three-card score changed under global suit permutation");
                }
            }
        }
    }

    check(counts == std::array<unsigned, 6>{16'440, 3'744, 1'096, 720, 52, 48},
          "category frequencies differ from closed-form counts for all 22,100 hands");
    check(mini_royals == 4, "expected exactly four mini royals among 48 straight flushes");
    std::cout << "22,100 hands verified, including all card orders and global suit permutations\n";
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        check(argc == 2, "expected a test suite name");
        const std::string_view suite{argv[1]};
        if (suite == "hands") {
            test_hands();
        } else if (suite == "settlement") {
            test_settlement();
        } else if (suite == "enumeration") {
            test_enumeration();
        } else {
            throw std::runtime_error("unknown test suite");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
