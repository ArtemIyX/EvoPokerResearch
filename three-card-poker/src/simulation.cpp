#include "three_card_poker/simulation.hpp"
#include "evaluation_cache.hpp"
#include "prepared_settlement.hpp"
#include "wager_rules.hpp"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace three_card_poker {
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
    // Reject the incomplete range so each residue has the same number of inputs.
    const std::uint64_t threshold = (std::uint64_t{0} - bound) % bound;
    auto value = rng();
    while (value < threshold) {
        value = rng();
    }
    return value % bound;
}

template <std::size_t Index>
Card draw_card(std::array<Card, Card::deck_size>& deck, std::mt19937_64& rng)
{
    // Instantiation gives each step a fixed modulus while preserving the original draws.
    const auto offset = static_cast<std::size_t>(bounded_draw(rng, Card::deck_size - Index));
    std::swap(deck[Index], deck[Index + offset]);
    return deck[Index];
}

void observe_wager(WagerStats& stats, std::int64_t stake, std::int64_t net)
{
    // At unit stakes, all per-round products and 1B-round sums fit in 64 bits.
    stats.stake_sum += static_cast<std::uint64_t>(stake);
    stats.net_sum += net;
    stats.net_squared_sum += static_cast<std::uint64_t>(net * net);
    stats.stake_squared_sum += static_cast<std::uint64_t>(stake * stake);
    stats.net_stake_sum += net * stake;
    stats.profitable += net > 0;
    stats.flat += net == 0;
    stats.losing += net < 0;
}

void observe_policy(PolicyStats& stats, const Settlement& round)
{
    const bool played = round.action == Action::play;
    stats.played += played;
    stats.folded += !played;
    stats.dealer_unqualified += played && !round.dealer_qualifies;
    stats.player_wins += round.showdown == Showdown::player_win;
    stats.dealer_wins += round.showdown == Showdown::dealer_win;
    stats.showdown_ties += round.showdown == Showdown::tie;

    observe_wager(stats.main, round.ante.stake + round.play.stake, round.main_net());
    observe_wager(stats.ante, round.ante.stake, round.ante.net);
    observe_wager(stats.play, round.play.stake, round.play.net);
    observe_wager(stats.ante_bonus, round.ante_bonus.stake, round.ante_bonus.net);
    if (round.pair_plus.stake != 0) {
        observe_wager(stats.pair_plus, round.pair_plus.stake, round.pair_plus.net);
        observe_wager(stats.six_card_bonus, round.six_card_bonus.stake, round.six_card_bonus.net);
    }
    observe_wager(stats.combined, round.total_stake(), round.total_net());
}

SimulationResult empty_result(const SimulationOptions& options)
{
    SimulationResult result{};
    if (options.compare) {
        result.comparison.emplace();
    }
    return result;
}

int six_card_profit_for(const SixCards& deal, const SimulationOptions& options)
{
    if (!options.side_wagers || options.reference) {
        return 0;
    }
    // A cold lookup table costs more than direct scoring on short runs.
    constexpr std::uint64_t cache_min_rounds = 300'000;
    return options.rounds < cache_min_rounds
        ? detail::six_card_bonus_multiplier(best_five_of_six(deal))
        : detail::cached_six_card_bonus(deal);
}

void observe_deal(SimulationResult& result, const SixCards& deal, const SimulationOptions& options)
{
    const ThreeCards player{deal[0], deal[1], deal[2]};
    const ThreeCards dealer{deal[3], deal[4], deal[5]};
    const auto score = options.reference ? evaluate_three(player) : detail::cached_three(player);
    const auto dealer_score = options.reference ? ThreeCardScore{} : detail::cached_three(dealer);
    const auto action = choose_action(options.policy, score);
    const Stakes stakes = options.side_wagers ? Stakes{1, 1, 1} : Stakes{};
    const int six_card_profit = six_card_profit_for(deal, options);
    const auto primary = options.reference
        ? settle(player, dealer, action, stakes)
        : detail::settle_prepared(score, dealer_score, action, stakes, six_card_profit);

    constexpr FiveCardScore royal{FiveCardCategory::straight_flush, {14}};
    constexpr auto royal_profit = detail::six_card_bonus_multiplier(royal);
    ++result.player_categories[static_cast<std::size_t>(score.category)];
    result.dealer_qualifies += primary.dealer_qualifies;
    result.six_card_royals += primary.six_card_bonus.net == royal_profit;
    observe_policy(result.primary, primary);

    if (result.comparison) {
        const auto comparison_action = choose_action(*options.compare, score);
        auto comparison = primary;
        if (comparison_action != action) {
            if (options.reference) {
                comparison = settle(player, dealer, comparison_action);
                comparison.pair_plus = primary.pair_plus;
                comparison.six_card_bonus = primary.six_card_bonus;
            } else {
                comparison = detail::settle_prepared(score, dealer_score, comparison_action,
                                                     stakes, six_card_profit);
            }
        }
        observe_policy(*result.comparison, comparison);
        const auto difference = primary.total_net() - comparison.total_net();
        result.paired_net_sum += difference;
        result.paired_net_squared_sum += static_cast<std::uint64_t>(difference * difference);
    }
}

void merge_wager(WagerStats& total, const WagerStats& part)
{
    total.stake_sum += part.stake_sum;
    total.net_squared_sum += part.net_squared_sum;
    total.stake_squared_sum += part.stake_squared_sum;
    total.profitable += part.profitable;
    total.flat += part.flat;
    total.losing += part.losing;
    total.net_sum += part.net_sum;
    total.net_stake_sum += part.net_stake_sum;
}

void merge_policy(PolicyStats& total, const PolicyStats& part)
{
    merge_wager(total.main, part.main);
    merge_wager(total.ante, part.ante);
    merge_wager(total.play, part.play);
    merge_wager(total.ante_bonus, part.ante_bonus);
    merge_wager(total.pair_plus, part.pair_plus);
    merge_wager(total.six_card_bonus, part.six_card_bonus);
    merge_wager(total.combined, part.combined);
    total.played += part.played;
    total.folded += part.folded;
    total.dealer_unqualified += part.dealer_unqualified;
    total.player_wins += part.player_wins;
    total.dealer_wins += part.dealer_wins;
    total.showdown_ties += part.showdown_ties;
}

void merge_result(SimulationResult& total, const SimulationResult& part)
{
    merge_policy(total.primary, part.primary);
    if (total.comparison) {
        merge_policy(*total.comparison, *part.comparison);
    }
    total.paired_net_sum += part.paired_net_sum;
    total.paired_net_squared_sum += part.paired_net_squared_sum;
    total.dealer_qualifies += part.dealer_qualifies;
    total.six_card_royals += part.six_card_royals;
    for (std::size_t category = 0; category < total.player_categories.size(); ++category) {
        total.player_categories[category] += part.player_categories[category];
    }
}

constexpr std::uint64_t simulation_chunk_rounds = 8192;
using DealChunk = std::vector<SixCards>;

SimulationResult simulate_parallel(const SimulationOptions& options, std::size_t workers,
                                   std::mt19937_64& rng)
{
    std::vector<SimulationResult> partials(workers);
    std::deque<DealChunk> pending;
    std::mutex mutex;
    std::condition_variable queue_changed;
    std::exception_ptr failure;
    bool closed = false;

    const auto fail = [&] {
        {
            std::lock_guard lock(mutex);
            if (!failure) {
                failure = std::current_exception();
            }
            closed = true;
        }
        queue_changed.notify_all();
    };

    std::vector<std::jthread> threads;
    threads.reserve(workers);
    try {
        for (auto& partial : partials) {
            threads.emplace_back([&, destination = &partial] {
                try {
                    auto local = empty_result(options);
                    while (true) {
                        DealChunk chunk;
                        {
                            std::unique_lock lock(mutex);
                            queue_changed.wait(lock, [&] { return closed || !pending.empty(); });
                            if (failure || pending.empty()) {
                                break;
                            }
                            chunk = std::move(pending.front());
                            pending.pop_front();
                        }
                        queue_changed.notify_all();
                        for (const auto& deal : chunk) {
                            observe_deal(local, deal, options);
                        }
                    }
                    *destination = std::move(local);
                } catch (...) {
                    fail();
                }
            });
        }

        // The producer retains the uninterrupted seeded stream. Workers only settle
        // fixed-size chunks and combine exact integer moments, so scheduling cannot affect results.
        for (std::uint64_t first = 0; first < options.rounds; first += simulation_chunk_rounds) {
            const auto count = static_cast<std::size_t>(
                std::min(simulation_chunk_rounds, options.rounds - first));
            DealChunk chunk;
            chunk.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                chunk.push_back(deal_round(rng));
            }
            {
                std::unique_lock lock(mutex);
                queue_changed.wait(lock, [&] { return closed || pending.size() < workers; });
                if (closed) {
                    break;
                }
                pending.push_back(std::move(chunk));
            }
            queue_changed.notify_all();
        }
    } catch (...) {
        fail();
    }

    {
        std::lock_guard lock(mutex);
        closed = true;
    }
    queue_changed.notify_all();
    threads.clear();
    if (failure) {
        std::rethrow_exception(failure);
    }

    auto result = empty_result(options);
    for (const auto& partial : partials) {
        merge_result(result, partial);
    }
    return result;
}

} // namespace

Action choose_action(Policy policy, const ThreeCardScore& player)
{
    switch (policy) {
    case Policy::q64: return player >= detail::q64_cutoff ? Action::play : Action::fold;
    case Policy::always_fold: return Action::fold;
    case Policy::always_play: return Action::play;
    case Policy::dealer_mimic: return dealer_qualifies(player) ? Action::play : Action::fold;
    }
    throw std::invalid_argument("invalid simulation policy");
}

SixCards deal_round(std::mt19937_64& rng)
{
    auto deck = ordered_deck();
    return {draw_card<0>(deck, rng), draw_card<1>(deck, rng), draw_card<2>(deck, rng),
            draw_card<3>(deck, rng), draw_card<4>(deck, rng), draw_card<5>(deck, rng)};
}

SimulationResult simulate(const SimulationOptions& options)
{
    if (options.rounds == 0 || options.rounds > max_simulation_rounds) {
        throw std::invalid_argument("simulation rounds must be in [1, 1000000000]");
    }

    if (options.workers == 0 || options.workers > max_simulation_workers) {
        throw std::invalid_argument("simulation workers must be in [1, 64]");
    }
    if (options.reference && options.workers != 1) {
        throw std::invalid_argument("reference simulation requires one worker");
    }
    static_cast<void>(choose_action(options.policy, ThreeCardScore{}));
    if (options.compare) {
        static_cast<void>(choose_action(*options.compare, ThreeCardScore{}));
    }

    std::mt19937_64 rng{options.seed};
    const auto chunks = (options.rounds + simulation_chunk_rounds - 1) / simulation_chunk_rounds;
    const auto workers = static_cast<std::size_t>(std::min<std::uint64_t>(options.workers, chunks));
    if (workers > 1) {
        return simulate_parallel(options, workers, rng);
    }

    auto result = empty_result(options);
    for (std::uint64_t i = 0; i < options.rounds; ++i) {
        observe_deal(result, deal_round(rng), options);
    }
    return result;
}

} // namespace three_card_poker
