#include "caribbean_stud_poker/simulation.hpp"

#include "caribbean_stud_poker/exact.hpp"
#include "caribbean_stud_poker/policy_table.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace caribbean_stud_poker {
namespace {

constexpr auto ordered_deck()
{
    std::array<Card, Card::deck_size> cards{};
    for (unsigned id = 0; id < Card::deck_size; ++id) {
        cards[id] = Card{id};
    }
    return cards;
}

std::uint64_t bounded_draw(std::mt19937_64& rng, std::uint64_t bound)
{
    // Reject the incomplete range so each residue is equally likely.
    const std::uint64_t threshold = (std::uint64_t{0} - bound) % bound;
    auto value = rng();
    while (value < threshold) {
        value = rng();
    }
    return value % bound;
}

void observe_net(Moments& stats, std::int64_t net)
{
    stats.net_sum += net;
    stats.net_squared_sum += static_cast<std::uint64_t>(net * net);
}

void observe_wager(WagerStats& stats, std::int64_t stake, std::int64_t net)
{
    observe_net(stats, net);
    stats.stake_sum += static_cast<std::uint64_t>(stake);
    stats.stake_squared_sum += static_cast<std::uint64_t>(stake * stake);
    stats.net_stake_sum += net * stake;
    stats.profitable += net > 0;
    stats.even += net == 0;
    stats.losing += net < 0;
}

constexpr std::int64_t unit_ante = 1;

std::int64_t observe_policy(PolicyStats& stats, Action action, const Settlement& play)
{
    if (action == Action::fold) {
        ++stats.folded;
        observe_wager(stats.main, unit_ante, -unit_ante);
        return -unit_ante;
    }

    ++stats.played;
    stats.dealer_unqualified += play.outcome == MainOutcome::dealer_unqualified;
    stats.player_wins += play.outcome == MainOutcome::player_win;
    stats.ties += play.outcome == MainOutcome::tie;
    stats.dealer_wins += play.outcome == MainOutcome::dealer_win;

    const auto net = play.main_net();
    observe_wager(stats.main, play.total_stake(), net);
    return net;
}

constexpr auto index(SimulationPolicy policy) noexcept
{
    return static_cast<std::size_t>(policy);
}

void observe_deal(SimulationResult& result, const Deal& deal, const OptimalPolicyTable* policy)
{
    const auto visible = deal.visible_state();
    const auto player = visible.player();
    const auto score = evaluate_five(player);
    ++result.player_categories[static_cast<std::size_t>(score.category)];

    const auto bonus = evaluate_bonus(visible).category;
    ++result.bonus_categories[static_cast<std::size_t>(bonus)];
    observe_wager(result.bonus, 1, bonus_net(bonus));

    // All Play actions settle the same deal, so the five policies can share
    // one rules evaluation. A Fold always forfeits the original Ante.
    const auto play = settle(deal, Action::play);
    result.dealer_qualifies += play.dealer_qualifies;
    std::array<Action, simulation_policy_count> actions{};
    const auto first = policy ? index(SimulationPolicy::with_upcard) : index(SimulationPolicy::wizard);
    if (policy) {
        actions[index(SimulationPolicy::with_upcard)] = policy->with_upcard(visible);
        actions[index(SimulationPolicy::without_upcard)] = policy->without_upcard(player);
    }
    actions[index(SimulationPolicy::wizard)] = wizard_action(score, visible.dealer_upcard());
    actions[index(SimulationPolicy::pair_or_better)] =
        score.category >= HandCategory::pair ? Action::play : Action::fold;
    actions[index(SimulationPolicy::fold_all)] = Action::fold;

    std::array<std::int64_t, simulation_policy_count> nets{};
    for (auto i = first; i < actions.size(); ++i) {
        nets[i] = observe_policy(result.policies[i], actions[i], play);
    }
    if (policy) {
        const auto optimal_net = nets[index(SimulationPolicy::with_upcard)];
        for (auto i = index(SimulationPolicy::without_upcard); i < nets.size(); ++i) {
            observe_net(result.paired_vs_optimal[i], optimal_net - nets[i]);
        }
    }
}

Estimate estimate_from_variance(long double value, long double variance, std::uint64_t rounds)
{
    Estimate estimate{static_cast<double>(value), std::nullopt};
    if (rounds > 1) {
        // Cancellation can leave a tiny negative residual for constant observations.
        variance = std::max(variance, 0.0L);
        const auto standard_error = std::sqrt(variance / rounds);
        constexpr long double normal_95 = 1.959963984540054L;
        const auto margin = normal_95 * standard_error;
        estimate.uncertainty = Uncertainty{
            static_cast<double>(variance),
            static_cast<double>(standard_error),
            static_cast<double>(value - margin),
            static_cast<double>(value + margin),
        };
    }
    return estimate;
}

} // namespace

Deal deal_round(std::mt19937_64& rng)
{
    constexpr auto full_deck = ordered_deck();
    auto deck = full_deck;
    for (std::size_t i = 0; i < 10; ++i) {
        const auto offset = static_cast<std::size_t>(bounded_draw(rng, deck.size() - i));
        std::swap(deck[i], deck[i + offset]);
    }
    return {
        {deck[0], deck[1], deck[2], deck[3], deck[4]},
        deck[5],
        {deck[6], deck[7], deck[8], deck[9]},
    };
}

SimulationResult simulate(std::uint64_t rounds, std::uint64_t seed,
                          const OptimalPolicyTable* policy)
{
    if (rounds == 0 || rounds > max_simulation_rounds) {
        throw std::invalid_argument("simulation rounds must be in [1, 1000000000]");
    }
    SimulationResult result{};
    result.rounds = rounds;
    result.seed = seed;
    result.has_optimal = policy != nullptr;

    std::mt19937_64 rng(seed);
    for (std::uint64_t round = 0; round < rounds; ++round) {
        observe_deal(result, deal_round(rng), policy);
    }
    return result;
}

Estimate mean_estimate(const Moments& moments, std::uint64_t rounds)
{
    if (rounds == 0) {
        throw std::invalid_argument("an estimate requires at least one observation");
    }
    const auto sum = static_cast<long double>(moments.net_sum);
    const auto mean = sum / rounds;
    const auto variance = rounds > 1
        ? (static_cast<long double>(moments.net_squared_sum) - sum * mean) / (rounds - 1)
        : 0.0L;
    return estimate_from_variance(mean, variance, rounds);
}

Estimate stake_edge_estimate(const WagerStats& wager, std::uint64_t rounds)
{
    if (rounds == 0 || wager.stake_sum == 0) {
        throw std::invalid_argument("estimating stake-based edge requires observations and stake");
    }
    const auto stake = static_cast<long double>(wager.stake_sum);
    const auto mean_stake = stake / rounds;
    const auto net_per_stake = static_cast<long double>(wager.net_sum) / stake;
    // The sample sum of (net - ratio * stake) is zero. Its sum of
    // squares includes the same-deal cross moment, retaining covariance.
    const auto residual_squares = static_cast<long double>(wager.net_squared_sum) -
        2 * net_per_stake * wager.net_stake_sum +
        net_per_stake * net_per_stake * wager.stake_squared_sum;
    const auto variance = rounds > 1
        ? residual_squares / ((rounds - 1) * mean_stake * mean_stake)
        : 0.0L;
    return estimate_from_variance(-net_per_stake, variance, rounds);
}

} // namespace caribbean_stud_poker
