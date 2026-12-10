#include "thbp/simulation.hpp"

#include <chrono>
#include <cmath>

namespace thbp {
namespace {

template <std::size_t Index, std::size_t N>
void shuffle_position(std::mt19937_64& random, std::array<Card, N>& deck) {
    constexpr std::uint64_t bound = N - Index;
    constexpr auto threshold = (std::uint64_t{0} - bound) % bound;
    auto value = random();
    while (value < threshold) value = random();
    const auto selected = Index + static_cast<std::size_t>(value % bound);
    std::swap(deck[Index], deck[selected]);
}

template <std::size_t... Index>
void shuffle_prefix(std::mt19937_64& random, auto& deck, std::index_sequence<Index...>) {
    (shuffle_position<Index>(random, deck), ...);
}

using Clock = std::chrono::steady_clock;

void replay(Simulation& state, const Policy& policy, const Deal& deal,
            SimulationProfile* profile = nullptr) {
    const auto mark = [&] { return profile ? Clock::now() : Clock::time_point{}; };
    const auto before_lookup = mark();
    const auto& board = deal.board();
    const auto optional = policy.decisions(deal.player(), {board[0], board[1], board[2]}, board[3]);
    const auto preflop = policy.preflop_mask(deal.player());
    const auto before_score = mark();
    const auto masks = casino_holdem::detail::suit_masks(board);
    const auto player = casino_holdem::detail::rank_pair(masks, deal.player()[0], deal.player()[1]);
    const auto dealer = casino_holdem::detail::rank_pair(masks, deal.dealer()[0], deal.dealer()[1]);
    const auto category = casino_holdem::category(player);
    ++state.all_ranks[static_cast<unsigned>(category)];

    const auto before_settlement = mark();
    const auto folded = fold();
    std::array<Settlement, policy_names.size()> played;
    for (unsigned restriction = 0; restriction < played.size(); ++restriction) {
        played[restriction] = settle_scores(player, dealer, optional.flop && !(restriction & 1U),
                                            optional.turn && !(restriction & 2U));
    }
    int optimal_net = 0;
    for (unsigned index = 0; index < simulation_policies; ++index) {
        const auto restriction = index < policy_names.size()
            ? index : index - static_cast<unsigned>(policy_names.size()) + 1;
        const auto preflop_policy = index < policy_names.size() ? restriction : 0U;
        const auto play = (preflop & (1U << preflop_policy)) != 0;
        const auto [net, stake] = state.totals[index].observe(play ? played[restriction] : folded,
                                                            category);
        state.moments[index].observe(net, stake);
        if (index == 0) {
            optimal_net = net;
        } else {
            state.paired[index - 1].observe(optimal_net - net, 0);
        }
    }
    if (profile) {
        const auto end = mark();
        profile->lookup_seconds += std::chrono::duration<double>(before_score - before_lookup).count();
        profile->score_seconds += std::chrono::duration<double>(before_settlement - before_score).count();
        profile->settlement_seconds += std::chrono::duration<double>(end - before_settlement).count();
    }
}

Interval interval(long double mean, long double sum_squared_errors, std::uint64_t count,
                  long double denominator = 1) {
    const auto margin = count > 1
        ? 1.959963984540054L * std::sqrt(std::max(0.0L, sum_squared_errors) / count / (count - 1))
            / denominator
        : 0.0L;
    return {static_cast<double>(mean), static_cast<double>(mean - margin),
            static_cast<double>(mean + margin)};
}

} // namespace

Deal draw_deal(std::mt19937_64& random) {
    static const auto full_deck = casino_holdem::standard_deck();
    auto deck = full_deck;
    shuffle_prefix(random, deck, std::make_index_sequence<9>{});
    return {{deck[0], deck[1]}, {deck[2], deck[3]},
            {deck[4], deck[5], deck[6], deck[7], deck[8]}};
}

void Moments::observe(int profit, unsigned wager) {
    net += profit;
    stake += wager;
    net_squared += static_cast<unsigned>(profit * profit);
    stake_squared += wager * wager;
    net_stake += profit * static_cast<int>(wager);
}

Simulation simulate(const Policy& policy, std::uint64_t rounds, std::uint64_t seed,
                    SimulationProfile* profile) {
    if (rounds == 0 || rounds > (std::uint64_t{1} << 53)) {
        throw std::invalid_argument("round count must be between 1 and 2^53");
    }
    Simulation result{};
    result.rounds = rounds;
    result.seed = seed;
    std::mt19937_64 random{seed};
    const auto start = Clock::now();
    for (std::uint64_t round = 0; round < rounds; ++round) {
        if (profile && round % 1024 == 512) {
            const auto before_draw = Clock::now();
            const auto deal = draw_deal(random);
            profile->draw_seconds += std::chrono::duration<double>(Clock::now() - before_draw).count();
            ++profile->samples;
            replay(result, policy, deal, profile);
        } else {
            replay(result, policy, draw_deal(random));
        }
    }
    result.seconds = std::chrono::duration<double>(Clock::now() - start).count();
    return result;
}

Interval mean_interval(const Moments& moments, std::uint64_t count) {
    const auto mean = static_cast<long double>(moments.net) / count;
    return interval(mean, moments.net_squared - mean * moments.net, count);
}

Interval edge_interval(const Moments& moments, std::uint64_t count) {
    const auto ratio = static_cast<long double>(moments.net) / moments.stake;
    // The sample residuals profit - ratio * wager have zero mean.
    const auto errors = moments.net_squared - 2 * ratio * moments.net_stake
                        + ratio * ratio * moments.stake_squared;
    return interval(-ratio, errors, count, static_cast<long double>(moments.stake) / count);
}

} // namespace thbp
