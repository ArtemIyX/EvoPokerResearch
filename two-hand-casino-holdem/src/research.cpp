#include "two_hand/research.hpp"

#include <atomic>
#include <bit>
#include <cmath>
#include <mutex>
#include <thread>

namespace two_hand {
namespace {

double variance(double sum, double square, double n) {
    return n > 1 ? std::max(0.0, (square - sum * sum / n) / (n - 1)) : 0;
}
Interval interval(double mean, double se) {
    constexpr double normal95 = 1.959963984540054;
    return {mean, se, mean - normal95 * se, mean + normal95 * se};
}
std::array<double, 5> bivariate(const Metrics& row, Antes antes) {
    std::array<double, 5> sums{};
    for (std::size_t a = 0; a < bins; ++a) {
        for (std::size_t b = 0; b < bins; ++b) {
            const auto x = static_cast<double>(payoffs[a]) * antes[0];
            const auto y = static_cast<double>(payoffs[b]) * antes[1];
            const auto n = static_cast<double>(row.joint[a][b]);
            sums[0] += x * n;
            sums[1] += y * n;
            sums[2] += x * x * n;
            sums[3] += y * y * n;
            sums[4] += x * y * n;
        }
    }
    return sums;
}

} // namespace

void Moments::add(int net) {
    sum += net;
    squares += static_cast<std::uint64_t>(net * net);
}
Interval mean_interval(const Moments& moments, std::uint64_t n) {
    if (n == 0) {
        throw std::invalid_argument("mean requires observations");
    }
    const auto count = static_cast<double>(n);
    const auto sum = static_cast<double>(moments.sum);
    return interval(sum / count, std::sqrt(variance(sum, static_cast<double>(moments.squares), count) / count));
}
Interval edge_interval(const Metrics& row, std::uint64_t n) {
    if (n == 0 || row.stake == 0) {
        throw std::invalid_argument("edge requires observations and main stakes");
    }
    const auto count = static_cast<double>(n);
    const auto stake = static_cast<double>(row.stake);
    const auto ratio = static_cast<double>(row.net.sum) / stake;
    const auto residual = static_cast<double>(row.net.squares) - 2 * ratio * static_cast<double>(row.net_stake)
        + ratio * ratio * static_cast<double>(row.stake_squared);
    const auto se = n > 1 ? std::sqrt(std::max(0.0, residual) / ((count - 1) * count)) * count / stake : 0;
    return interval(-ratio, se);
}
double covariance(const Metrics& row, Antes antes, std::uint64_t n) {
    if (n <= 1) {
        return 0;
    }
    const auto count = static_cast<double>(n);
    const auto s = bivariate(row, antes);
    return (s[4] - s[0] * s[1] / count) / (count - 1);
}
double correlation(const Metrics& row, Antes antes, std::uint64_t n) {
    if (n <= 1) {
        return 0;
    }
    const auto count = static_cast<double>(n);
    const auto s = bivariate(row, antes);
    const auto product = variance(s[0], s[2], count) * variance(s[1], s[3], count);
    return product > 0 ? covariance(row, antes, n) / std::sqrt(product) : 0;
}
Interval event_interval(std::uint64_t hits, std::uint64_t n) {
    if (n == 0 || hits > n) {
        throw std::invalid_argument("invalid event count");
    }
    constexpr double z = 1.959963984540054;
    const auto count = static_cast<double>(n);
    const auto p = static_cast<double>(hits) / count;
    const auto se = std::sqrt(p * (1 - p) / count);
    const auto center = (p + z * z / (2 * count)) / (1 + z * z / count);
    const auto half = z * std::sqrt(se * se + z * z / (4 * count * count)) / (1 + z * z / count);
    return {p, se, std::max(0.0, center - half), std::min(1.0, center + half)};
}

Simulation simulate(const Policy& policy, std::uint64_t rounds, std::uint64_t seed) {
    if (rounds == 0 || rounds > 1'000'000'000) {
        throw std::invalid_argument("simulation rounds must be in [1,1000000000]");
    }
    Simulation out;
    out.rounds = rounds;
    out.seed = seed;
    std::mt19937_64 random(seed);
    for (std::uint64_t i = 0; i < rounds; ++i) {
        const auto deal = sample_deal(random);
        const auto scores = deal.scores();
        for (unsigned h = 0; h < 2; ++h) {
            ++out.ranks[h][static_cast<std::size_t>(casino_holdem::category(scores[h]))];
        }
        const auto view = deal.view({1, 1}, 3);
        const auto base = policy.hidden(view);
        const auto informed = policy.informed(view);
        const std::array<Plays, scenarios.size()> plays{base & 1, base, informed, informed & 1, base & 1};
        const std::array calls{casino_holdem::settle_scores(scores[0], scores[2], true),
                               casino_holdem::settle_scores(scores[1], scores[2], true)};
        const auto fold = casino_holdem::settle_scores(scores[0], scores[2], false);
        std::array<int, scenarios.size()> nets{};
        for (std::size_t j = 0; j < scenarios.size(); ++j) {
            auto& target = out.metrics[j];
            int net = 0;
            unsigned stake = 0;
            std::array payoff_bins{bin(0), bin(0)};
            for (unsigned h = 0; h < 2; ++h) {
                const auto ante = scenarios[j].antes[h];
                if (!ante) {
                    ++target.outcomes[h][0];
                    continue;
                }
                const auto call = (plays[j] >> h) & 1U;
                const auto& result = call ? calls[h] : fold;
                const auto hand_net = result.net();
                net += hand_net * static_cast<int>(ante);
                stake += ante * (1 + 2 * call);
                payoff_bins[h] = bin(hand_net);
                ++target.outcomes[h][1 + static_cast<unsigned>(result.outcome)];
                target.played[h] += call;
            }
            ++target.joint[payoff_bins[0]][payoff_bins[1]];
            nets[j] = net;
            target.net.add(net);
            target.stake += stake;
            target.stake_squared += stake * stake;
            target.net_stake += net * static_cast<int>(stake);
        }
        for (std::size_t j = 0; j < scenarios.size(); ++j) {
            out.metrics[j].paired.add(nets[j] - nets[1]);
        }
    }
    return out;
}

Benchmark benchmark(const Policy& policy, unsigned samples, std::uint64_t seed, unsigned workers) {
    if (!samples || samples > 1'000'000 || !workers || workers > 64) {
        throw std::invalid_argument("invalid benchmark size or worker count");
    }
    std::vector<State> states_to_test;
    states_to_test.reserve(samples);
    std::mt19937_64 random(seed);
    for (unsigned i = 0; i < samples; ++i) {
        states_to_test.push_back(sample_state(random));
    }
    struct Row {
        std::int64_t gain{};
        std::int64_t regret{};
        unsigned changed{};
        unsigned approximate_changed{};
        unsigned tied{};
    };
    std::vector<Row> rows(samples);
    std::atomic_uint next = 0;
    std::mutex mutex;
    std::exception_ptr failure;
    const auto run = [&] {
        try {
            for (auto i = next.fetch_add(1); i < samples; i = next.fetch_add(1)) {
                const auto& state = states_to_test[i];
                const auto totals = solve(state);
                const DecisionView view{{state.players()[0], state.players()[1]}, state.flop(), {1, 1}};
                const auto optimal = totals.optimal();
                const auto blind = policy.hidden(view);
                const auto approximate = policy.informed(view);
                auto& row = rows[i];
                row.gain = totals.net(optimal) - totals.net(blind);
                row.regret = totals.net(optimal) - totals.net(approximate);
                row.changed = static_cast<unsigned>(std::popcount(optimal ^ blind));
                row.approximate_changed = static_cast<unsigned>(std::popcount(approximate ^ blind));
                for (auto net : totals.play_net()) {
                    row.tied += net == -static_cast<std::int64_t>(completions);
                }
            }
        } catch (...) {
            std::scoped_lock lock(mutex);
            failure = std::current_exception();
            next.store(samples);
        }
    };
    {
        std::vector<std::jthread> threads;
        for (unsigned i = 0; i < workers; ++i) {
            threads.emplace_back(run);
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
    Benchmark out;
    out.samples = samples;
    out.seed = seed;
    double gain2 = 0;
    double regret2 = 0;
    for (unsigned i = 0; i < samples; ++i) {
        const auto& row = rows[i];
        if (!out.example && row.gain > 0) {
            out.example = states_to_test[i];
        }
        out.changed += row.changed;
        out.approximate_changed += row.approximate_changed;
        out.tied += row.tied;
        out.gain_sum += row.gain;
        out.regret_sum += row.regret;
        gain2 += static_cast<double>(row.gain) * static_cast<double>(row.gain);
        regret2 += static_cast<double>(row.regret) * static_cast<double>(row.regret);
    }
    const double n = samples;
    constexpr double scale = 2.0 * completions;
    out.gain = interval(static_cast<double>(out.gain_sum) / (n * scale),
        std::sqrt(variance(static_cast<double>(out.gain_sum), gain2, n) / n) / scale);
    out.regret = interval(static_cast<double>(out.regret_sum) / (n * scale),
        std::sqrt(variance(static_cast<double>(out.regret_sum), regret2, n) / n) / scale);
    return out;
}

} // namespace two_hand
