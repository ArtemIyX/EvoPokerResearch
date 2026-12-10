#include "caribbean_stud_poker/simulation.hpp"

#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {

using namespace caribbean_stud_poker;

void check(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<typename Call>
void check_invalid(Call call, const char* message)
{
    try {
        call();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(message);
}

bool close(double actual, double expected)
{
    return std::abs(actual - expected) < 1e-12;
}

void test_deals()
{
    std::mt19937_64 rng(42);
    const auto first = deal_round(rng);
    const auto visible = first.visible_state();
    check(visible.player() == FiveCards{Card{2}, Card{9}, Card{14}, Card{15}, Card{28}},
          "first player draw changed");
    check(visible.dealer_upcard() == Card{47}, "first upcard draw changed");
    check(first.dealer_hidden() == FourCards{Card{8}, Card{31}, Card{33}, Card{42}},
          "first hidden draw changed");

    std::mt19937_64 repeated(42);
    static_cast<void>(deal_round(repeated));
    for (unsigned round = 1; round < 1'000; ++round) {
        const auto deal = deal_round(rng);
        const auto match = deal_round(repeated);
        check(deal.visible_state() == match.visible_state() &&
              deal.dealer_hidden() == match.dealer_hidden(), "seeded deal stream changed");
        // Deal construction also validates that all ten sampled cards are distinct.
    }
}

void test_baselines()
{
    constexpr auto rounds = 1'000U;
    const auto result = simulate(rounds, 42);
    check(result == simulate(rounds, 42), "integer results are not reproducible");
    const auto other_seed = simulate(rounds, 43);
    check(result.player_categories != other_seed.player_categories,
          "changing the seed did not change the observed hands");
    check(result.rounds == rounds && result.seed == 42 && !result.has_optimal,
          "incorrect simulation metadata");
    check(result.policies[0] == PolicyStats{} && result.policies[1] == PolicyStats{},
          "unavailable exact policies must stay empty");

    const auto& wizard = result.policies[static_cast<std::size_t>(SimulationPolicy::wizard)];
    const auto& pair = result.policies[static_cast<std::size_t>(SimulationPolicy::pair_or_better)];
    const auto& fold = result.policies[static_cast<std::size_t>(SimulationPolicy::fold_all)];
    for (const auto* row : {&wizard, &pair, &fold}) {
        check(row->folded + row->played == rounds, "policy actions do not sum to rounds");
        check(row->player_wins + row->dealer_wins + row->ties + row->dealer_unqualified ==
                  row->played, "play outcomes do not sum to played rounds");
        check(row->main.profitable + row->main.even + row->main.losing == rounds,
              "payoff signs do not sum to rounds");
        check(row->main.stake_sum == rounds + 2 * row->played &&
              row->main.stake_squared_sum == rounds + 8 * row->played,
              "per-round stakes do not match actions");
    }
    check(result.dealer_qualifies == 549 && wizard.played == 540 && wizard.main.net_sum == 4 &&
              wizard.main.net_squared_sum == 5'656 && wizard.main.net_stake_sum == 932 &&
              pair.main.net_sum == 8,
          "seed 42 baseline fixture changed");
    check(fold.main.net_sum == -static_cast<std::int64_t>(rounds) &&
              fold.main.net_squared_sum == rounds && fold.folded == rounds,
          "fold-all must lose one unit every round");

    check(result.bonus.stake_sum == rounds && result.bonus.net_sum == 265 &&
              result.bonus.net_squared_sum == 61'193, "seed 42 independent Bonus fixture changed");
    check(result.bonus.profitable + result.bonus.even + result.bonus.losing == rounds,
          "Bonus signs do not sum to rounds");
    for (const auto* categories : {&result.player_categories, &result.bonus_categories}) {
        check(std::accumulate(categories->begin(), categories->end(), std::uint64_t{0}) == rounds,
              "hand category observations do not sum to rounds");
    }
}

void test_estimates()
{
    // Net observations of -1, +1 and +3 give mean 1 and sample variance 4.
    const auto mean = mean_estimate(Moments{3, 11}, 3);
    check(close(mean.value, 1) && mean.uncertainty &&
              close(mean.uncertainty->variance, 4) &&
              close(mean.uncertainty->standard_error, std::sqrt(4.0 / 3)) &&
              mean.uncertainty->lower < mean.value && mean.uncertainty->upper > mean.value,
          "incorrect mean statistics");

    // (net, stake) = (-1, 1), (+3, 3), (-3, 3) give -1/7 net per stake.
    // Residuals are -6/7, 24/7 and -18/7. Divide their squared sum
    // by 2, then by mean stake squared (7/3)^2 for ratio variance.
    WagerStats variable;
    variable.net_sum = -1;
    variable.net_squared_sum = 19;
    variable.stake_sum = 7;
    variable.stake_squared_sum = 19;
    variable.net_stake_sum = -1;
    const auto edge = stake_edge_estimate(variable, 3);
    check(close(edge.value, 1.0 / 7) && edge.uncertainty &&
              close(edge.uncertainty->variance, 4'212.0 / 2'401) &&
              close(edge.uncertainty->standard_error, std::sqrt(1'404.0 / 2'401)),
          "stake edge variance must account for its covariance");

    const auto one_round = mean_estimate(Moments{-1, 1}, 1);
    check(one_round.value == -1 && !one_round.uncertainty,
          "single-round estimate must omit uncertainty");
    check_invalid([] { static_cast<void>(simulate(0, 0)); }, "zero rounds accepted");
    check_invalid([] { static_cast<void>(simulate(max_simulation_rounds + 1, 0)); },
                  "rounds beyond the cap accepted");
    check_invalid([] { static_cast<void>(mean_estimate({}, 0)); }, "empty mean accepted");
    check_invalid([] { static_cast<void>(stake_edge_estimate({}, 1)); },
                  "zero stake accepted for stake edge");
}

} // namespace

int main()
{
    try {
        test_deals();
        test_baselines();
        test_estimates();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
