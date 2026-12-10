#include "report_data.hpp"

#include "three_card_poker/exact.hpp"
#include "wager_rules.hpp"

#include <array>
#include <cstddef>
#include <utility>

namespace three_card_poker::report {
namespace {

struct NetCounts {
    std::uint64_t profitable{};
    std::uint64_t flat{};
    std::uint64_t losing{};
};

NetCounts count_net(const ExactWager& wager)
{
    NetCounts counts;
    for (const auto& [net, count] : wager.payoffs) {
        if (net > 0) {
            counts.profitable += count;
        } else if (net == 0) {
            counts.flat += count;
        } else {
            counts.losing += count;
        }
    }
    return counts;
}

StrategyRow strategy(std::string_view id, std::string_view label, const ExactPolicy& policy)
{
    return {id, label, policy.main.outcomes, policy.played, policy.main.stake_sum, policy.main.net_sum};
}

} // namespace

Data collect(const Options& options)
{
    const auto simulated = simulate({
        .rounds = options.rounds,
        .seed = options.seed,
        .policy = Policy::q64,
        .side_wagers = true,
        .compare = std::nullopt,
        .workers = options.workers,
        .reference = false,
    });
    const auto exact = analyze_main();
    const auto pair_plus = analyze_pair_plus();
    const auto six_card_bonus = analyze_six_card_bonus();
    const auto& exact_main = exact.q64;
    const auto& simulated_main = simulated.primary;
    const auto assignments = exact_main.main.outcomes;
    const auto rounds = options.rounds;
    const auto exact_showdowns =
        exact_main.player_wins + exact_main.dealer_wins + exact_main.showdown_ties;
    const auto simulated_showdowns =
        simulated_main.player_wins + simulated_main.dealer_wins + simulated_main.showdown_ties;
    const auto main_counts = count_net(exact_main.main);
    constexpr FiveCardScore royal{FiveCardCategory::straight_flush, {14}};
    constexpr auto royal_payout = detail::six_card_bonus_multiplier(royal);

    Data result{};
    result.options = options;
    result.player_hands = static_cast<std::uint64_t>(exact.decisions.size());
    result.equal_ev_hands = exact.equal_ev_hands;
    result.outcomes = {
        {"played", "Player chose Play", "All deals",
         {exact_main.played, assignments}, {simulated_main.played, rounds}},
        {"folded", "Player folded", "All deals",
         {exact_main.folded, assignments}, {simulated_main.folded, rounds}},
        {"dealer_qualifies", "Dealer qualifies", "All deals",
         {exact.dealer_qualifies, assignments}, {simulated.dealer_qualifies, rounds}},
        {"played_nonqualifying", "Played against a nonqualifying dealer", "All deals",
         {exact_main.dealer_unqualified, assignments}, {simulated_main.dealer_unqualified, rounds}},
        {"showdown_win", "Player showdown wins", "Qualifying showdowns",
         {exact_main.player_wins, exact_showdowns}, {simulated_main.player_wins, simulated_showdowns}},
        {"showdown_loss", "Player showdown losses", "Qualifying showdowns",
         {exact_main.dealer_wins, exact_showdowns}, {simulated_main.dealer_wins, simulated_showdowns}},
        {"showdown_tie", "Showdown ties", "Qualifying showdowns",
         {exact_main.showdown_ties, exact_showdowns}, {simulated_main.showdown_ties, simulated_showdowns}},
        {"main_profitable", "Profitable main-game rounds", "All deals",
         {main_counts.profitable, assignments}, {simulated_main.main.profitable, rounds}},
        {"main_flat", "Flat main-game rounds", "All deals",
         {main_counts.flat, assignments}, {simulated_main.main.flat, rounds}},
        {"main_losing", "Losing main-game rounds", "All deals",
         {main_counts.losing, assignments}, {simulated_main.main.losing, rounds}},
        {"six_card_royal", "6 Card Bonus royal flush (best five of six)", "Six-card bonus hands",
         {six_card_bonus.payoffs.at(royal_payout), six_card_bonus.outcomes},
         {simulated.six_card_royals, rounds}},
    };

    constexpr std::array categories{
        std::pair{"high_card", "High card"},
        std::pair{"pair", "Pair"},
        std::pair{"flush", "Flush"},
        std::pair{"straight", "Straight"},
        std::pair{"three_of_a_kind", "Three of a kind"},
        std::pair{"straight_flush", "Straight flush (including Mini Royal)"},
    };
    static_assert(categories.size() == static_cast<std::size_t>(ThreeCardCategory::straight_flush) + 1);
    std::array<std::uint64_t, categories.size()> hand_counts{};
    for (const auto& decision : exact.decisions) {
        ++hand_counts[static_cast<std::size_t>(evaluate_three(decision.player).category)];
        result.disagreements += decision.optimal != decision.q64;
    }
    for (std::size_t i = 0; i < categories.size(); ++i) {
        const auto [id, label] = categories[i];
        result.hand_frequencies.push_back(
            {id, label, "Player hands", {hand_counts[i], result.player_hands},
             {simulated.player_categories[i], rounds}});
    }

    // Every player hand or six-card combination represents the same number
    // of labelled deals within its own enumeration. Weight both side wagers
    // to the main game's sample space before adding exact means.
    const auto pair_weight = assignments / pair_plus.outcomes;
    const auto six_weight = assignments / six_card_bonus.outcomes;
    const auto combined_stake =
        exact_main.main.stake_sum + pair_plus.stake_sum * pair_weight + six_card_bonus.stake_sum * six_weight;
    const auto combined_net = exact_main.main.net_sum
        + pair_plus.net_sum * static_cast<std::int64_t>(pair_weight)
        + six_card_bonus.net_sum * static_cast<std::int64_t>(six_weight);
    result.economics = {
        {"main", "Main (Ante, Play and Ante Bonus)", "Player/dealer assignments", 1,
         assignments, exact_main.main.stake_sum, exact_main.main.net_sum,
         main_counts.profitable, simulated_main.main},
        {"pair_plus", "Pair Plus", "Player hands", 1,
         pair_plus.outcomes, pair_plus.stake_sum, pair_plus.net_sum,
         count_net(pair_plus).profitable, simulated_main.pair_plus},
        {"six_card_bonus", "6 Card Bonus", "Six-card sets", 1,
         six_card_bonus.outcomes, six_card_bonus.stake_sum, six_card_bonus.net_sum,
         count_net(six_card_bonus).profitable, simulated_main.six_card_bonus},
        {"combined", "Combined", "Player/dealer assignments", 3,
         assignments, combined_stake, combined_net, std::nullopt, simulated_main.combined},
    };
    result.strategies = {strategy(policy_id, "Q-6-4", exact_main),
                         strategy("optimal", "Exact-optimal Play/Fold", exact.optimal)};
    return result;
}

} // namespace three_card_poker::report
