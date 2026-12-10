#include "three_card_poker/exact.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace three_card_poker;

void check(bool condition, std::string_view description)
{
    if (!condition) {
        throw std::runtime_error(std::string{description});
    }
}

template<typename Callable>
void check_invalid(Callable call, std::string_view description)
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
    const auto rank = ranks.find(label[0]);
    const auto suit = suits.find(label[1]);
    return Card{static_cast<unsigned>(13 * suit + rank)};
}

template<typename... Labels>
auto cards(Labels... labels)
{
    return std::array{card(labels)...};
}

bool contains(const ThreeCards& hand, Card candidate)
{
    return std::find(hand.begin(), hand.end(), candidate) != hand.end();
}

const ExactDecision& find_decision(const ExactMain& result, const ThreeCards& player)
{
    const auto decision = std::find_if(result.decisions.begin(), result.decisions.end(),
                                      [&player](const ExactDecision& candidate) {
        return std::all_of(player.begin(), player.end(), [&candidate](Card value) {
            return contains(candidate.player, value);
        });
    });
    check(decision != result.decisions.end(), "missing concrete player hand");
    return *decision;
}

void check_wager(const ExactWager& result)
{
    std::uint64_t count = 0;
    std::int64_t net = 0;
    for (const auto& [payoff, multiplicity] : result.payoffs) {
        count += multiplicity;
        net += payoff * static_cast<std::int64_t>(multiplicity);
    }
    check(result.outcomes == count, "payoff histogram does not sum to outcomes");
    check(result.net_sum == net, "payoff histogram does not reconcile to net sum");
}

void check_policy(const ExactPolicy& policy)
{
    check_wager(policy.main);
    check(policy.main.outcomes == policy.played + policy.folded,
          "play and fold counts do not sum to assignments");
    check(policy.played == policy.dealer_unqualified + policy.player_wins
                          + policy.dealer_wins + policy.showdown_ties,
          "showdown and dealer nonqualification counts do not sum to plays");
    check(policy.main.stake_sum == policy.main.outcomes + policy.played,
          "stakes do not reconcile to Ante and Play");
}

void test_small()
{
    // All hands are high card. The king-holder wins 1 if playing, because
    // the dealer then fails to qualify. The other player loses 2 for playing.
    const auto deck = cards("Jc", "8d", "4h", "Ks", "7s", "2d");
    const auto result = analyze_main(deck);
    check(result.decisions.size() == 20 && result.dealer_qualifies == 10
              && result.equal_ev_hands == 0,
          "six-card fixture must give both labelled splits and ten qualified deals");
    for (const auto& decision : result.decisions) {
        const bool king_holder = contains(decision.player, card("Ks"));
        const auto expected_action = king_holder ? Action::play : Action::fold;
        check(decision.dealer_hands == 1 && decision.play_net_sum == (king_holder ? 1 : -2)
                  && decision.optimal == expected_action && decision.q64 == expected_action,
              "conditional Play profit differs from the only possible dealer hand");
    }
    for (const auto* policy : {&result.optimal, &result.q64}) {
        check_policy(*policy);
        check(policy->main.outcomes == 20 && policy->main.stake_sum == 30
                  && policy->main.net_sum == 0 && policy->played == 10 && policy->folded == 10
                  && policy->dealer_unqualified == 10
                  && policy->main.payoffs == PayoffHistogram{{-1, 10}, {1, 10}},
              "unexpected six-card fixture payout distribution");
    }

    // Every hand is jack-high or worse, so the optimal restricted-deck
    // decision is always Play while the full-deck Q64 rule always folds.
    const auto low = analyze_main(cards("Jc", "9d", "7h", "5s", "3c", "2d"));
    check_policy(low.optimal);
    check_policy(low.q64);
    check(low.dealer_qualifies == 0 && low.optimal.played == 20 && low.q64.folded == 20
              && low.optimal.main.net_sum == 20 && low.q64.main.net_sum == -20,
          "the optimizer must choose its action independently of Q64");

    // Q63 beats Q52 but loses to each of the three king-high continuations.
    // The total for Play is +2 - 2 - 2 - 2, which ties four Ante forfeits.
    const auto tied = analyze_main(cards("Qc", "6d", "3h", "Kc", "Qd", "5h", "2s"));
    const auto& decision = find_decision(tied, cards("Qc", "6d", "3h"));
    check(tied.optimal.main.outcomes == 140 && tied.equal_ev_hands > 0
              && decision.dealer_hands == 4 && decision.play_net_sum == -4
              && decision.optimal == Action::fold,
          "equal Play and Fold EV must choose Fold");

    check_invalid([] { static_cast<void>(analyze_main(std::array<Card, 5>{})); },
                  "a deck smaller than six cards was accepted");
    check_invalid([] {
        static_cast<void>(analyze_main(cards("Jc", "8d", "4h", "Ks", "7s", "Jc")));
    }, "duplicate deck cards were accepted");
    check_invalid([] { static_cast<void>(analyze_main(std::array<Card, 53>{})); },
                  "a deck larger than 52 cards was accepted");
}

void check_against_settlement(const ExactMain& main, const ThreeCards& player)
{
    const auto& decision = find_decision(main, player);
    std::int64_t play_net = 0;
    std::uint64_t count = 0;
    // Independent loop over dealer card IDs using the public round settlement.
    for (unsigned first = 0; first < Card::deck_size; ++first) {
        if (contains(player, Card{first})) {
            continue;
        }
        for (unsigned second = first + 1; second < Card::deck_size; ++second) {
            if (contains(player, Card{second})) {
                continue;
            }
            for (unsigned third = second + 1; third < Card::deck_size; ++third) {
                if (contains(player, Card{third})) {
                    continue;
                }
                const ThreeCards dealer{Card{first}, Card{second}, Card{third}};
                play_net += settle(player, dealer, Action::play).main_net();
                ++count;
            }
        }
    }
    check(count == 18'424 && decision.dealer_hands == count && decision.play_net_sum == play_net,
          "enumerated conditional Play payoff differs from individual settlements");
}

void test_full()
{
    const auto main = analyze_main();
    check_policy(main.q64);
    check_policy(main.optimal);

    check(main.decisions.size() == 22'100 && main.dealer_qualifies == 283'361'120,
          "incorrect player hand count or unconditional dealer qualification");
    // Wizard of Odds, Ante Bonus Pay Table 1, collapsed by integer net payoff.
    // https://wizardofodds.com/games/three-card-poker/
    const PayoffHistogram q64_payoffs{
        {-2, 91'126'832}, {-1, 132'923'304}, {0, 249'216}, {1, 80'955'780},
        {2, 91'100'696}, {3, 8'976'452}, {5, 289'104}, {6, 931'972}, {7, 617'044},
    };
    check(main.q64.main.payoffs == q64_payoffs && main.q64.main.net_sum == -13'733'780,
          "Q64 payoff distribution differs from published counts");
    check(main.q64.main.outcomes == 407'170'400 && main.q64.main.stake_sum == 681'688'000
              && main.q64.played == 274'517'600 && main.q64.folded == 132'652'800
              && main.q64.dealer_unqualified == 85'493'652 && main.q64.player_wins == 97'354'684
              && main.q64.dealer_wins == 91'401'616 && main.q64.showdown_ties == 267'648,
          "Q64 assignment, action, or showdown counts differ from the benchmark");

    std::int64_t optimal_net = 0;
    std::int64_t q64_net = 0;
    std::uint64_t optimal_played = 0;
    std::uint64_t equal_ev = 0;
    std::uint64_t disagreements = 0;
    const auto q64_threshold = evaluate_three(cards("Qc", "6d", "4h"));
    for (const auto& decision : main.decisions) {
        check(decision.dealer_hands == 18'424, "each hand requires 18,424 dealer continuations");
        const auto fold_net = -static_cast<std::int64_t>(decision.dealer_hands);
        const auto best = decision.play_net_sum > fold_net ? Action::play : Action::fold;
        const auto cutoff = evaluate_three(decision.player) >= q64_threshold ? Action::play : Action::fold;
        check(decision.optimal == best && decision.q64 == cutoff, "incorrect exact or Q64 action");
        optimal_net += std::max(decision.play_net_sum, fold_net);
        q64_net += decision.q64 == Action::play ? decision.play_net_sum : fold_net;
        if (best == Action::play) {
            optimal_played += decision.dealer_hands;
        }
        if (decision.play_net_sum == fold_net) {
            ++equal_ev;
        }
        if (best != cutoff) {
            ++disagreements;
        }
    }
    check(main.optimal.main.outcomes == main.q64.main.outcomes
              && main.optimal.main.net_sum == optimal_net && main.optimal.played == optimal_played
              && main.q64.main.net_sum == q64_net && main.equal_ev_hands == equal_ev
              && optimal_net >= q64_net,
          "strategy totals do not reconcile with the conditional decisions");
    check(disagreements == 0 && equal_ev == 0,
          "Q64 should match the strict optimum for every concrete full-deck hand");

    // Exact cutoff sums from independently enumerated dealer continuations.
    check(find_decision(main, cards("Qc", "6d", "3h")).play_net_sum == -18'471
              && find_decision(main, cards("Qc", "6d", "4h")).play_net_sum == -18'302
              && find_decision(main, cards("Qc", "6c", "3d")).play_net_sum == -18'477
              && find_decision(main, cards("Qc", "6c", "4d")).play_net_sum == -18'312,
          "conditional Play returns at the cutoff differ by suit pattern");

    for (const auto& hand : {cards("Qc", "6d", "3h"), cards("Qc", "6c", "3d"),
                             cards("Qc", "6d", "4h"),
                             cards("Qc", "6c", "4h"), cards("Qc", "6d", "4c"),
                             cards("Qc", "6d", "4d"), cards("Qc", "6c", "4c"),
                             cards("Ac", "Kc", "Qc")}) {
        check_against_settlement(main, hand);
    }

    const auto pair_plus = analyze_pair_plus();
    check_wager(pair_plus);
    check(pair_plus.outcomes == 22'100 && pair_plus.stake_sum == 22'100 && pair_plus.net_sum == -992
              && pair_plus.payoffs == PayoffHistogram{
                  {-1, 16'440}, {1, 3'744}, {4, 1'096}, {5, 720}, {30, 52}, {40, 44}, {100, 4}},
          "Pair Plus counts or Evolution payout totals differ from the benchmark");

    const auto six = analyze_six_card_bonus();
    check_wager(six);
    check(six.outcomes == 20'358'520 && six.stake_sum == 20'358'520 && six.net_sum == -1'742'976
              && six.payoffs == PayoffHistogram{
                  {-1, 18'876'456}, {7, 732'160}, {10, 361'620}, {15, 205'792},
                  {20, 165'984}, {100, 14'664}, {200, 1'656}, {1000, 188}},
          "6 Card Bonus counts or Evolution payout totals differ from the benchmark");
}

void check_wager_parity(const ExactWager& actual, const ExactWager& reference)
{
    check(actual.outcomes == reference.outcomes && actual.stake_sum == reference.stake_sum
              && actual.net_sum == reference.net_sum && actual.payoffs == reference.payoffs,
          "exact wager totals or payoff histogram differ from the reference");
}

void check_policy_parity(const ExactPolicy& actual, const ExactPolicy& reference)
{
    check_wager_parity(actual.main, reference.main);
    check(actual.played == reference.played && actual.folded == reference.folded
              && actual.dealer_unqualified == reference.dealer_unqualified
              && actual.player_wins == reference.player_wins && actual.dealer_wins == reference.dealer_wins
              && actual.showdown_ties == reference.showdown_ties,
          "exact policy action or showdown counts differ from the reference");
}

void check_analysis_parity(const ExactMain& actual, const ExactMain& reference)
{
    check_policy_parity(actual.optimal, reference.optimal);
    check_policy_parity(actual.q64, reference.q64);
    check(actual.dealer_qualifies == reference.dealer_qualifies
              && actual.equal_ev_hands == reference.equal_ev_hands
              && actual.decisions.size() == reference.decisions.size(),
          "exact qualification, indifference, or hand count differs from the reference");
    for (std::size_t i = 0; i < actual.decisions.size(); ++i) {
        const auto& decision = actual.decisions[i];
        const auto& original = reference.decisions[i];
        check(decision.player == original.player && decision.dealer_hands == original.dealer_hands
                  && decision.play_net_sum == original.play_net_sum
                  && decision.optimal == original.optimal && decision.q64 == original.q64,
              "individual player hand or conditional Play result differs from the reference");
    }
}

void test_parity()
{
    const auto low = cards("Jc", "9d", "7h", "5s", "3c", "2d");
    check_analysis_parity(analyze_main(low), analyze_main_reference(low));

    const auto tied = cards("Qc", "6d", "3h", "Kc", "Qd", "5h", "2s");
    check_analysis_parity(analyze_main(tied), analyze_main_reference(tied));

    const auto mixed = cards("Qh", "Jd", "Ac", "9s", "Qd", "Kc", "5c", "As",
                             "Qc", "4s", "3s", "2s");
    check_analysis_parity(analyze_main(mixed), analyze_main_reference(mixed));

    check_analysis_parity(analyze_main(), analyze_main_reference());
    check_wager_parity(analyze_six_card_bonus(), analyze_six_card_bonus(true));
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        check(argc == 2, "expected suite: small, full, or parity");
        const std::string_view suite = argv[1];
        if (suite == "small") {
            test_small();
        } else if (suite == "full") {
            test_full();
        } else if (suite == "parity") {
            test_parity();
        } else {
            check(false, "unknown exact analysis test suite");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
