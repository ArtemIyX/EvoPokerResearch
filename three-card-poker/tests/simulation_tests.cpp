#include "three_card_poker/simulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace {

using namespace three_card_poker;
constexpr auto max_seed = std::numeric_limits<std::uint64_t>::max();

void check(bool condition, std::string_view message)
{
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

template<typename Callable>
void check_invalid(Callable call, std::string_view message)
{
    try {
        call();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(std::string{message});
}

void check_deals()
{
    std::mt19937_64 raw{42};
    check(raw() == 13'930'160'852'258'120'406ULL && raw() == 11'788'048'577'503'494'824ULL,
          "MT19937-64 seed 42 raw outputs");
    struct Fixture {
        std::uint64_t seed;
        std::array<unsigned, 6> first;
        std::array<unsigned, 6> second;
    };
    // These vectors were generated with an independent BigInt implementation of
    // MT19937-64, bounded rejection, and the partial Fisher-Yates permutation.
    const std::array fixtures{
        Fixture{0, {30, 0, 35, 9, 32, 17}, {11, 4, 20, 39, 3, 15}},
        Fixture{42, {14, 15, 2, 28, 9, 47}, {16, 43, 2, 13, 47, 41}},
        Fixture{max_seed, {12, 48, 29, 19, 26, 49}, {24, 9, 26, 45, 4, 27}},
    };
    for (const auto& fixture : fixtures) {
        std::mt19937_64 rng{fixture.seed};
        for (const auto& ids : {fixture.first, fixture.second}) {
            const auto deal = deal_round(rng);
            check(std::equal(deal.begin(), deal.end(), ids.begin(),
                             [](Card card, unsigned id) { return card.id() == id; }),
                  "seeded deal differs from golden card IDs");
        }
        for (int i = 0; i < 1'000; ++i) {
            validate_distinct_cards(deal_round(rng));
        }
    }
}

void check_policies()
{
    using Category = ThreeCardCategory;
    const ThreeCardScore jack_high{Category::high_card, {11, 9, 7}};
    const ThreeCardScore below{Category::high_card, {12, 6, 3}};
    const ThreeCardScore cutoff{Category::high_card, {12, 6, 4}};
    const ThreeCardScore pair{Category::pair, {2, 8}};
    check(choose_action(Policy::q64, below) == Action::fold
              && choose_action(Policy::q64, cutoff) == Action::play
              && choose_action(Policy::q64, pair) == Action::play,
          "Q-6-4 uses the complete hand rank at the cutoff");
    check(choose_action(Policy::dealer_mimic, jack_high) == Action::fold
              && choose_action(Policy::dealer_mimic, below) == Action::play,
          "dealer-mimic qualification cutoff");
    check(choose_action(Policy::always_play, jack_high) == Action::play
              && choose_action(Policy::always_fold, pair) == Action::fold,
          "always-play and always-fold ignore hand strength");
}

SixCards reference_deal(std::mt19937_64& rng)
{
    // Remove the first position after each draw and move its old card into the
    // selected slot. This retains the same active suffix without a full deck.
    std::vector<unsigned> remaining(Card::deck_size);
    std::iota(remaining.begin(), remaining.end(), 0U);
    SixCards deal{};
    for (auto& card : deal) {
        const auto bound = static_cast<std::uint64_t>(remaining.size());
        const auto cutoff = (max_seed % bound + 1) % bound;
        auto raw = rng();
        while (raw < cutoff) {
            raw = rng();
        }
        const auto index = static_cast<std::size_t>(raw % bound);
        card = Card{remaining[index]};
        remaining[index] = remaining.front();
        remaining.erase(remaining.begin());
    }
    return deal;
}

void record(WagerStats& total, std::int64_t stake, std::int64_t net)
{
    total.stake_sum += static_cast<std::uint64_t>(stake);
    total.stake_squared_sum += static_cast<std::uint64_t>(stake * stake);
    total.net_sum += net;
    total.net_squared_sum += static_cast<std::uint64_t>(net * net);
    total.net_stake_sum += net * stake;
    total.profitable += net > 0;
    total.flat += net == 0;
    total.losing += net < 0;
}

void record(PolicyStats& totals, const Settlement& round)
{
    record(totals.main, round.ante.stake + round.play.stake, round.main_net());
    record(totals.ante, round.ante.stake, round.ante.net);
    record(totals.play, round.play.stake, round.play.net);
    record(totals.ante_bonus, round.ante_bonus.stake, round.ante_bonus.net);
    record(totals.pair_plus, round.pair_plus.stake, round.pair_plus.net);
    record(totals.six_card_bonus, round.six_card_bonus.stake, round.six_card_bonus.net);
    record(totals.combined, round.total_stake(), round.total_net());
    totals.played += round.action == Action::play;
    totals.folded += round.action == Action::fold;
    totals.dealer_unqualified += round.action == Action::play && !round.dealer_qualifies;
    totals.player_wins += round.showdown == Showdown::player_win;
    totals.dealer_wins += round.showdown == Showdown::dealer_win;
    totals.showdown_ties += round.showdown == Showdown::tie;
}

auto fields(const WagerStats& stats)
{
    return std::tie(stats.stake_sum, stats.net_sum, stats.net_squared_sum,
                    stats.stake_squared_sum, stats.net_stake_sum,
                    stats.profitable, stats.flat, stats.losing);
}

void check_totals(const PolicyStats& actual, const PolicyStats& expected)
{
    check(fields(actual.main) == fields(expected.main), "main payoff and stake accounting");
    check(fields(actual.ante) == fields(expected.ante), "Ante accounting");
    check(fields(actual.play) == fields(expected.play), "Play accounting");
    check(fields(actual.ante_bonus) == fields(expected.ante_bonus), "Ante Bonus accounting");
    check(fields(actual.pair_plus) == fields(expected.pair_plus), "Pair Plus accounting");
    check(fields(actual.six_card_bonus) == fields(expected.six_card_bonus), "6 Card Bonus accounting");
    check(fields(actual.combined) == fields(expected.combined), "combined per-round moments");
    check(actual.played == expected.played && actual.folded == expected.folded
              && actual.dealer_unqualified == expected.dealer_unqualified
              && actual.player_wins == expected.player_wins && actual.dealer_wins == expected.dealer_wins
              && actual.showdown_ties == expected.showdown_ties,
          "Play and showdown accounting");
}

void check_accounting()
{
    const SimulationOptions options{10'000, 42, Policy::q64, true, Policy::always_play};
    const auto actual = simulate(options);
    const auto repeat = simulate(options);
    PolicyStats primary{};
    PolicyStats comparison{};
    std::array<std::uint64_t, 6> categories{};
    std::int64_t paired_sum = 0;
    std::uint64_t paired_squares = 0;
    std::uint64_t qualified = 0;
    std::uint64_t royals = 0;
    std::mt19937_64 rng{options.seed};
    for (std::uint64_t i = 0; i < options.rounds; ++i) {
        const auto deal = reference_deal(rng);
        const ThreeCards player{deal[0], deal[1], deal[2]};
        const ThreeCards dealer{deal[3], deal[4], deal[5]};
        const auto score = evaluate_three(player);
        const auto action = score >= ThreeCardScore{ThreeCardCategory::high_card, {12, 6, 4}}
            ? Action::play : Action::fold;
        const auto left = settle(player, dealer, action, Stakes{1, 1, 1});
        const auto right = settle(player, dealer, Action::play, Stakes{1, 1, 1});
        record(primary, left);
        record(comparison, right);
        const auto difference = left.total_net() - right.total_net();
        paired_sum += difference;
        paired_squares += static_cast<std::uint64_t>(difference * difference);
        ++categories.at(static_cast<std::size_t>(score.category));
        qualified += left.dealer_qualifies;
        royals += left.six_card_bonus.net == 1'000;
    }
    check_totals(actual.primary, primary);
    check(actual.comparison.has_value() && repeat.comparison.has_value(), "comparison totals are present");
    check_totals(*actual.comparison, comparison);
    check_totals(repeat.primary, actual.primary);
    check_totals(*repeat.comparison, *actual.comparison);
    for (const auto* result : {&actual, &repeat}) {
        check(result->paired_net_sum == paired_sum && result->paired_net_squared_sum == paired_squares,
              "paired moments use the same deals and per-round differences");
        check(result->player_categories == categories && result->dealer_qualifies == qualified
                  && result->six_card_royals == royals,
              "deal-level event counts");
    }
    check(actual.primary.main.net_sum - actual.comparison->main.net_sum == paired_sum,
          "paired sum reconciles to the difference of aggregate main nets");
    check(actual.primary.main.net_sum == actual.primary.ante.net_sum
              + actual.primary.play.net_sum + actual.primary.ante_bonus.net_sum
              && actual.primary.main.stake_sum == actual.primary.ante.stake_sum + actual.primary.play.stake_sum
              && actual.primary.ante_bonus.stake_sum == 0,
          "main stake and net reconcile to their components");
    check(actual.primary.combined.net_sum == actual.primary.main.net_sum
              + actual.primary.pair_plus.net_sum + actual.primary.six_card_bonus.net_sum,
          "combined net reconciles to all wagers");

    const auto main_only = simulate(SimulationOptions{10'000, 42, Policy::q64, false, {}});
    check(fields(main_only.primary.main) == fields(actual.primary.main)
              && fields(main_only.primary.combined) == fields(actual.primary.main)
              && fields(main_only.primary.pair_plus) == fields(WagerStats{})
              && fields(main_only.primary.six_card_bonus) == fields(WagerStats{})
              && main_only.six_card_royals == 0,
          "disabled side bets leave main outcomes unchanged and side totals empty");
    check(!main_only.comparison && main_only.paired_net_sum == 0
              && main_only.paired_net_squared_sum == 0,
          "paired statistics are absent without a comparison policy");
}

void check_invalid_options()
{
    check_invalid([] { static_cast<void>(simulate(SimulationOptions{})); }, "zero rounds must fail");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{max_simulation_rounds + 1, 0, Policy::q64, false, {}}));
    }, "round cap must be checked before running");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{1, 0, static_cast<Policy>(99), false, {}}));
    }, "invalid primary policy must fail");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{1, 0, Policy::q64, false, static_cast<Policy>(99)}));
    }, "invalid comparison policy must fail");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{1, 0, Policy::q64, false, {}, 0}));
    }, "zero workers must fail");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{1, 0, Policy::q64, false, {}, max_simulation_workers + 1}));
    }, "worker cap must be checked before launching");
    check_invalid([] {
        static_cast<void>(simulate(SimulationOptions{1, 0, Policy::q64, false, {}, 2, true}));
    }, "reference simulation requires exactly one worker");
}

void check_result_parity(const SimulationResult& actual, const SimulationResult& reference)
{
    check_totals(actual.primary, reference.primary);
    check(actual.comparison.has_value() == reference.comparison.has_value(),
          "comparison presence differs from the reference");
    if (reference.comparison) {
        check_totals(*actual.comparison, *reference.comparison);
    }
    check(actual.paired_net_sum == reference.paired_net_sum
              && actual.paired_net_squared_sum == reference.paired_net_squared_sum,
          "paired net moments differ from the reference");
    check(actual.dealer_qualifies == reference.dealer_qualifies
              && actual.six_card_royals == reference.six_card_royals
              && actual.player_categories == reference.player_categories,
          "seeded deal-level counts differ from the reference");
}

void check_parallel_parity()
{
    // Use several full chunks and an irregular tail with both side-wager modes.
    for (const std::uint64_t rounds : {50'071ULL, 300'011ULL}) {
        const bool side_wagers = rounds > 50'071;
        SimulationOptions options{rounds, 42, Policy::q64, side_wagers, Policy::always_play, 1, true};
        const auto reference = simulate(options);
        options.reference = false;
        for (const std::uint32_t workers : {1U, 2U, 4U}) {
            options.workers = workers;
            check_result_parity(simulate(options), reference);
        }
    }

    // More workers than deals must preserve the same minimal run and absent comparison.
    const auto reference = simulate(SimulationOptions{1, max_seed, Policy::always_fold, true, {}, 1, true});
    check_result_parity(simulate(SimulationOptions{1, max_seed, Policy::always_fold, true, {}, 4}), reference);
}

void check_statistical()
{
    constexpr auto rounds = 200'000;
    const auto result = simulate(SimulationOptions{rounds, 20261209, Policy::q64, true, {}});
    const auto& policy = result.primary;
    const auto near = [](double actual, double exact, double tolerance, std::string_view message) {
        check(std::abs(actual - exact) <= tolerance, message);
    };
    // Broad fixed tolerances against the exact Evolution baseline. These are
    // regression thresholds, considerably wider than the reported 95% CIs.
    near(static_cast<double>(policy.played) / rounds, 14'900.0 / 22'100, 0.008, "Play rate benchmark");
    near(static_cast<double>(result.dealer_qualifies) / rounds, 15'380.0 / 22'100, 0.008,
         "dealer qualification benchmark");
    near(static_cast<double>(policy.main.net_sum) / rounds, -13'733'780.0 / 407'170'400, 0.025,
         "main EV benchmark");
    near(static_cast<double>(policy.pair_plus.net_sum) / rounds, -992.0 / 22'100, 0.070,
         "Pair Plus EV benchmark");
    near(static_cast<double>(policy.six_card_bonus.net_sum) / rounds, -1'742'976.0 / 20'358'520, 0.080,
         "6 Card Bonus EV benchmark");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected deterministic, statistical, or parity suite");
        const std::string_view suite = argv[1];
        if (suite == "deterministic") {
            check_deals();
            check_policies();
            check_accounting();
            check_invalid_options();
        } else if (suite == "statistical") {
            check_statistical();
        } else if (suite == "parity") {
            check_parallel_parity();
        } else {
            throw std::runtime_error("unknown simulation suite");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
