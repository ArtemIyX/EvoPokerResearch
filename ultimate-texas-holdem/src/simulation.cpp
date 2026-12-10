#include "ultimate_texas_holdem/simulation.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <thread>
#include <vector>

#include "ultimate_texas_holdem/river_decision.hpp"

namespace ultimate_texas_holdem {
namespace {

std::size_t bounded_draw(std::mt19937_64& random, std::uint64_t bound) {
    // The part removed from [0, 2^64) leaves a multiple of the requested bound.
    const std::uint64_t threshold = (std::uint64_t{0} - bound) % bound;
    auto value = random();
    while (value < threshold) {
        value = random();
    }
    return static_cast<std::size_t>(value % bound);
}

void record_action(SimulationPolicyTotals& totals, Street street, Action action) {
    ++totals.actions[static_cast<std::size_t>(street)][static_cast<std::size_t>(action)];
}

Action record_path(SimulationPolicyTotals& totals, Action preflop, Action flop, Action river) {
    record_action(totals, Street::preflop, preflop);
    if (preflop != Action::check) {
        return preflop;
    }
    record_action(totals, Street::flop, flop);
    if (flop != Action::check) {
        return flop;
    }
    record_action(totals, Street::river, river);
    return river;
}

int record_settlement(SimulationPolicyTotals& totals, const Settlement& settlement, std::size_t category) {
    const auto outcome = static_cast<std::size_t>(settlement.outcome);
    ++totals.outcomes[outcome];
    if (settlement.dealer_qualified) {
        ++totals.qualified_outcomes[outcome];
    }
    if (settlement.outcome != Outcome::fold) {
        ++totals.showdown_ranks[category];
    }

    const std::array wagers{settlement.ante, settlement.blind, settlement.play};
    for (std::size_t i = 0; i < wagers.size(); ++i) {
        totals.wager_net[i] += wagers[i].net;
        totals.wager_stake[i] += wagers[i].stake;
    }

    const int net = settlement.main_net();
    const auto stake = static_cast<int>(settlement.main_stake());
    totals.net_squared += static_cast<std::uint64_t>(net * net);
    totals.stake_squared += static_cast<std::uint64_t>(stake * stake);
    totals.net_stake += net * stake;
    totals.positive += net > 0;
    totals.negative += net < 0;
    totals.zero += net == 0;
    ++totals.payoffs[net];
    return net;
}

void replay(SimulationResult& totals, const ExactPolicy& policy, const Deal& deal) {
    const auto preflop = policy.preflop(deal.preflop_view());
    const auto flop = policy.flop(deal.flop_view());
    const auto river = play_river(deal.river_view()) ? Action::play_1x : Action::fold;
    const std::array terminals{
        record_path(totals.policies[0], preflop, flop, river),
        record_path(totals.policies[1], Action::check, flop, river),
        record_path(totals.policies[2], Action::check, Action::check, river)
    };

    const auto board = casino_holdem::detail::suit_masks(deal.board());
    const auto player = casino_holdem::detail::rank_pair(board, deal.player()[0], deal.player()[1]);
    const auto dealer = casino_holdem::detail::rank_pair(board, deal.dealer()[0], deal.dealer()[1]);
    const auto category = static_cast<std::size_t>(casino_holdem::category(player));
    ++totals.player_ranks[category];
    std::array<int, simulation_policy_count> nets{};
    for (std::size_t i = 0; i < terminals.size(); ++i) {
        nets[i] = record_settlement(totals.policies[i], settle_scores(player, dealer, terminals[i]), category);
    }

    const std::array differences{nets[0] - nets[1], nets[0] - nets[2], nets[1] - nets[2]};
    for (std::size_t i = 0; i < differences.size(); ++i) {
        const auto difference = differences[i];
        totals.paired[i].net += difference;
        totals.paired[i].squared += static_cast<std::uint64_t>(difference * difference);
    }
}

template<typename T, std::size_t N>
void add_counts(std::array<T, N>& destination, const std::array<T, N>& source) {
    for (std::size_t i = 0; i < N; ++i) {
        destination[i] += source[i];
    }
}

void merge(SimulationPolicyTotals& destination, const SimulationPolicyTotals& source) {
    for (std::size_t i = 0; i < destination.actions.size(); ++i) {
        add_counts(destination.actions[i], source.actions[i]);
    }
    add_counts(destination.outcomes, source.outcomes);
    add_counts(destination.qualified_outcomes, source.qualified_outcomes);
    add_counts(destination.showdown_ranks, source.showdown_ranks);
    add_counts(destination.wager_net, source.wager_net);
    add_counts(destination.wager_stake, source.wager_stake);
    destination.positive += source.positive;
    destination.negative += source.negative;
    destination.zero += source.zero;
    destination.net_squared += source.net_squared;
    destination.stake_squared += source.stake_squared;
    destination.net_stake += source.net_stake;
    for (const auto& [payoff, count] : source.payoffs) {
        destination.payoffs[payoff] += count;
    }
}

void merge(SimulationResult& destination, const SimulationResult& source) {
    add_counts(destination.player_ranks, source.player_ranks);
    for (std::size_t i = 0; i < destination.policies.size(); ++i) {
        merge(destination.policies[i], source.policies[i]);
    }
    for (std::size_t i = 0; i < destination.paired.size(); ++i) {
        destination.paired[i].net += source.paired[i].net;
        destination.paired[i].squared += source.paired[i].squared;
    }
}

} // namespace

Deal sample_deal(std::mt19937_64& random) {
    static const auto standard_deck = casino_holdem::standard_deck();
    auto deck = standard_deck;
    for (std::size_t i = 0; i < 9; ++i) {
        const auto next = i + bounded_draw(random, deck.size() - i);
        std::swap(deck[i], deck[next]);
    }
    return Deal{{deck[0], deck[1]}, {deck[2], deck[3]},
                {deck[4], deck[5], deck[6], deck[7], deck[8]}};
}

SimulationResult simulate(const ExactPolicy& policy, std::uint64_t rounds, std::uint64_t seed,
                          unsigned workers) {
    // A round has at most 12 half-Ante units staked and net in [-12, 1010].
    // With at most 1B rounds even the largest paired square sum fits in 64 bits.
    if (rounds == 0 || rounds > 1'000'000'000 || workers == 0 || workers > 64) {
        throw std::invalid_argument("simulation requires rounds in [1, 1000000000] and workers in [1, 64]");
    }

    SimulationResult result;
    result.rounds = rounds;
    result.seed = seed;
    std::mt19937_64 random(seed);
    if (workers == 1) {
        for (std::uint64_t i = 0; i < rounds; ++i) {
            replay(result, policy, sample_deal(random));
        }
        return result;
    }

    // Only the calling thread consumes the RNG. Workers process immutable
    // slices of each batch and accumulate independent integer totals.
    constexpr std::size_t batch_size = 65'536;
    const auto worker_count = static_cast<std::size_t>(std::min<std::uint64_t>(workers, rounds));
    std::vector<SimulationResult> partials(worker_count);
    std::vector<std::exception_ptr> failures(worker_count);
    std::vector<Deal> batch;
    batch.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(batch_size, rounds)));
    for (std::uint64_t first = 0; first < rounds;) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(batch_size, rounds - first));
        batch.clear();
        for (std::size_t i = 0; i < count; ++i) {
            batch.push_back(sample_deal(random));
        }
        const auto active = std::min(worker_count, count);
        {
            std::vector<std::jthread> threads;
            threads.reserve(active);
            for (std::size_t index = 0; index < active; ++index) {
                threads.emplace_back([&, index] {
                    try {
                        for (auto i = count * index / active; i < count * (index + 1) / active; ++i) {
                            replay(partials[index], policy, batch[i]);
                        }
                    } catch (...) {
                        failures[index] = std::current_exception();
                    }
                });
            }
        }
        for (const auto& failure : failures) {
            if (failure) {
                std::rethrow_exception(failure);
            }
        }
        first += count;
    }

    for (const auto& partial : partials) {
        merge(result, partial);
    }
    return result;
}

} // namespace ultimate_texas_holdem
