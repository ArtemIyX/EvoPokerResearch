#include "thbp/exact.hpp"

#include <iostream>
#include <random>
#include <stdexcept>

namespace {

using namespace thbp;
using casino_holdem::parse_card;

template <std::size_t N>
auto cards(const std::array<const char*, N>& names) {
    casino_holdem::Cards<N> result;
    std::ranges::transform(names, result.begin(), parse_card);
    return result;
}

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void evaluation() {
    const std::array examples{
        cards(std::array{"As", "2c", "3d", "4s", "5h", "Kd", "Qc"}),
        cards(std::array{"Ac", "Ad", "As", "Kc", "Kd", "Kh", "2c"}),
        cards(std::array{"Ah", "Jh", "9h", "7h", "4h", "3h", "2h"}),
        cards(std::array{"Ts", "Js", "Qs", "Ks", "As", "2d", "2h"})
    };
    const std::array categories{Category::straight, Category::full_house, Category::flush,
                                Category::royal};
    for (std::size_t index = 0; index < examples.size(); ++index) {
        const auto score = casino_holdem::rank_seven(examples[index]);
        expect(casino_holdem::category(score) == categories[index], "wrong fixture rank");
        expect(score == casino_holdem::rank_reference(examples[index]), "fixture rank mismatch");
    }

    auto deck = casino_holdem::standard_deck();
    std::mt19937 random{42};
    for (int sample = 0; sample < 1000; ++sample) {
        std::shuffle(deck.begin(), deck.end(), random);
        Seven hand;
        std::copy_n(deck.begin(), hand.size(), hand.begin());
        expect(casino_holdem::rank_seven(hand) == casino_holdem::rank_reference(hand),
               "random evaluator mismatch");
    }
}

void settlement() {
    const auto player = cards(std::array{"As", "Ad"});
    const auto dealer = cards(std::array{"Ks", "Kd"});
    const auto dry = cards(std::array{"2c", "4s", "7h", "9d", "Jc"});
    const auto straight = cards(std::array{"2c", "3s", "4h", "5d", "Jc"});
    const auto board_royal = cards(std::array{"Th", "Jh", "Qh", "Kh", "Ah"});

    expect(fold().net() == -1 && fold().stake() == 1, "wrong fold");
    for (const bool flop_bet : {false, true}) {
        for (const bool turn_bet : {false, true}) {
            const int stake = 3 + flop_bet + turn_bet;
            const auto pair = settle({player, dealer, dry}, flop_bet, turn_bet);
            expect(pair.outcome == Outcome::win && pair.net() == stake - 1
                   && pair.stake() == static_cast<unsigned>(stake), "pair win ante push");
            const auto higher = settle({player, dealer, straight}, flop_bet, turn_bet);
            expect(higher.outcome == Outcome::win && higher.net() == stake, "straight win ante payout");
            const auto loss = settle({dealer, player, dry}, flop_bet, turn_bet);
            expect(loss.outcome == Outcome::loss && loss.net() == -stake, "dealer win");
            const auto tie = settle({player, dealer, board_royal}, flop_bet, turn_bet);
            expect(tie.outcome == Outcome::tie && tie.net() == 0
                   && tie.stake() == static_cast<unsigned>(stake), "board tie");
            expect(pair.wagers[2].stake == static_cast<unsigned>(flop_bet)
                   && pair.wagers[3].stake == static_cast<unsigned>(turn_bet),
                   "optional bets must be independent");
        }
    }

    try {
        Deal duplicate{player, player, dry};
        static_cast<void>(duplicate);
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("duplicate cards accepted");
}

void exact_decisions() {
    const auto player = cards(std::array{"As", "Ad"});
    const auto flop = cards(std::array{"2c", "3c", "4c"});
    const auto reference = solve_flop(player, flop);
    const auto grouped = solve_flop_grouped(player, flop);
    expect(reference.counts == grouped.counts && grouped.counts.deals() == flop_deals,
           "flop coverage or score-count mismatch");
    expect(reference.turns.size() == 47 && grouped.turns.size() == 47, "wrong turn count");
    for (unsigned index = 0; index < reference.turns.size(); ++index) {
        const auto& turn = reference.turns[index];
        expect(turn.turn == grouped.turns[index].turn && turn.counts == grouped.turns[index].counts
               && turn.counts.deals() == turn_deals, "turn conditional count mismatch");
    }
    const auto positive = solve_turn(player, cards(std::array{"Ac", "Ah", "7c"}), parse_card("9d"));
    const auto negative = solve_turn(cards(std::array{"2c", "3d"}),
                                     cards(std::array{"As", "Ks", "Qs"}), parse_card("Js"));
    expect(positive.play_net() > 0 && negative.play_net() < 0, "missing turn sign coverage");
    const TurnDecision neutral{parse_card("2c"), {1, 2, 3, 4}};
    expect(!neutral.bet(), "zero edge must check");
    expect(grouped.continue_net(0) >= grouped.continue_net(1)
           && grouped.continue_net(0) >= grouped.continue_net(2)
           && grouped.continue_net(1) >= grouped.continue_net(3)
           && grouped.continue_net(2) >= grouped.continue_net(3), "flop policy order");
    const auto exact = solve_exact(2, 2);
    expect(!exact.full() && exact.totals[0].deals() == exact.deals(), "partial coverage");
    expect(exact.totals[0] == exact.frozen_preflop[0], "optimal preflop frozen mismatch");
    expect(exact.totals[0].net() >= exact.totals[1].net()
           && exact.totals[0].net() >= exact.totals[2].net()
           && exact.totals[1].net() >= exact.totals[3].net()
           && exact.totals[2].net() >= exact.totals[3].net(), "preflop policy order");
    for (const auto& turn : reference.turns) {
        const auto actual = exact.policy.decisions(player, flop, turn.turn);
        expect(actual.flop == reference.bet() && actual.turn == turn.bet(), "artifact action mismatch");
    }

    auto swapped = flop;
    std::ranges::reverse(swapped);
    expect(exact.policy.bet_flop(player, swapped) == reference.bet(), "flop order changed decision");
    const auto flipped = cards(std::array{"2h", "3h", "4h"});
    const auto turned_player = cards(std::array{"As", "Ad"});
    expect(exact.policy.bet_turn(turned_player, flipped, parse_card("5h"))
           == exact.policy.bet_turn(player, flop, parse_card("5c")), "suit relabel changed decision");
}

} // namespace

int main() try {
    evaluation();
    settlement();
    exact_decisions();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
