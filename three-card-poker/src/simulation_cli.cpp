#include "simulation_cli.hpp"
#include "cli_arguments.hpp"
#include "simulation_statistics.hpp"
#include "three_card_poker/exact.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string_view>
#include <utility>

namespace {

using namespace three_card_poker;
using cli::parse_unsigned;
using namespace statistics;

constexpr std::array policy_names{
    std::pair{"q64", Policy::q64},
    std::pair{"always-fold", Policy::always_fold},
    std::pair{"always-play", Policy::always_play},
    std::pair{"dealer-mimic", Policy::dealer_mimic},
};

std::optional<Policy> parse_policy(std::string_view name)
{
    for (const auto& [label, policy] : policy_names) {
        if (name == label) {
            return policy;
        }
    }
    return std::nullopt;
}

std::string_view policy_name(Policy policy)
{
    for (const auto& [label, candidate] : policy_names) {
        if (policy == candidate) {
            return label;
        }
    }
    return {};
}

struct CommandOptions {
    SimulationOptions simulation;
    bool compare_exact = false;
};

std::optional<CommandOptions> parse_options(int argc, char* argv[])
{
    CommandOptions options;
    auto& simulation = options.simulation;
    std::optional<std::uint64_t> seed;
    bool policy_seen = false;
    bool wagers_seen = false;
    bool workers_seen = false;

    for (int i = 2; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (flag == "--compare-exact" && !options.compare_exact) {
            options.compare_exact = true;
            continue;
        }
        if (flag == "--reference" && !simulation.reference) {
            simulation.reference = true;
            continue;
        }
        if (++i == argc) {
            return std::nullopt;
        }
        const std::string_view value = argv[i];
        if (flag == "--rounds" && !simulation.rounds) {
            const auto rounds = parse_unsigned(value);
            if (!rounds || *rounds == 0 || *rounds > max_simulation_rounds) {
                return std::nullopt;
            }
            simulation.rounds = *rounds;
        } else if (flag == "--seed" && !seed) {
            seed = parse_unsigned(value);
            if (!seed) {
                return std::nullopt;
            }
        } else if (flag == "--policy" && !policy_seen) {
            const auto policy = parse_policy(value);
            if (!policy) {
                return std::nullopt;
            }
            simulation.policy = *policy;
            policy_seen = true;
        } else if (flag == "--wagers" && !wagers_seen && (value == "main" || value == "all")) {
            simulation.side_wagers = value == "all";
            wagers_seen = true;
        } else if (flag == "--workers" && !workers_seen) {
            const auto workers = parse_unsigned(value);
            if (!workers || *workers == 0 || *workers > max_simulation_workers) {
                return std::nullopt;
            }
            simulation.workers = static_cast<std::uint32_t>(*workers);
            workers_seen = true;
        } else if (flag == "--compare" && !simulation.compare) {
            simulation.compare = parse_policy(value);
            if (!simulation.compare) {
                return std::nullopt;
            }
        } else {
            return std::nullopt;
        }
    }

    if (!simulation.rounds || !seed || (options.compare_exact && simulation.policy != Policy::q64)
        || (simulation.reference && simulation.workers != 1)) {
        return std::nullopt;
    }
    simulation.seed = *seed;
    return options;
}

void print_estimate(std::string_view label, const Estimate& estimate, double scale,
                    std::string_view suffix)
{
    const auto value = scale * estimate.value;
    std::cout << "  " << label << " = " << value << suffix;
    if (estimate.standard_error) {
        const auto se = std::abs(scale) * *estimate.standard_error;
        std::cout << " (SE " << se << suffix << ", approximate 95% CI ["
                  << value - z95 * se << ", " << value + z95 * se << ']' << suffix << ')';
    } else {
        std::cout << " (SE and approximate 95% CI unavailable)";
    }
    std::cout << '\n';
}

void print_event(std::string_view label, std::uint64_t count, std::uint64_t rounds)
{
    std::cout << "  " << label << " = " << count << '/' << rounds;
    if (const auto ci = wilson_interval(count, rounds)) {
        const auto p = static_cast<double>(count) / static_cast<double>(rounds);
        std::cout << " (" << 100 * p << "%, Wilson 95% CI ["
                  << 100 * ci->lower << ", " << 100 * ci->upper << "]%)";
    }
    std::cout << '\n';
}

struct WagerBasis {
    std::string_view title;
    std::string_view initial_edge_label;
    double initial_stake;
};

constexpr WagerBasis main_basis{"Main (Ante, Play and Ante Bonus)", "House edge per Ante", 1};
constexpr WagerBasis pair_basis{"Pair Plus", "House edge per Pair Plus stake", 1};
constexpr WagerBasis six_basis{"6 Card Bonus", "House edge per 6 Card Bonus stake", 1};
constexpr WagerBasis combined_basis{"Combined (main and both side bets)", "House edge per initial stake", 3};

void print_wager(const WagerBasis& basis, const WagerStats& wager, std::uint64_t rounds)
{
    std::cout << "\n" << basis.title << '\n'
              << "  Total stake = " << wager.stake_sum << " units\n"
              << "  Net payoff sum = " << wager.net_sum << " units\n";
    const auto mean = mean_estimate(wager.net_sum, wager.net_squared_sum, rounds);
    print_estimate("Player EV per round", mean, 1, " units");
    print_estimate(basis.initial_edge_label, mean, -100 / basis.initial_stake, "%");
    print_estimate("House edge per amount staked", edge_per_staked(wager, rounds), 1, "%");
    print_event("Profitable rounds", wager.profitable, rounds);
    print_event("Flat rounds", wager.flat, rounds);
    print_event("Losing rounds", wager.losing, rounds);
}

void print_policy(Policy policy, const PolicyStats& stats, std::uint64_t rounds, bool side_wagers)
{
    std::cout << "\nPolicy results = " << policy_name(policy) << '\n';
    print_event("Played", stats.played, rounds);
    print_event("Folded", stats.folded, rounds);
    print_event("Played against nonqualifying dealer", stats.dealer_unqualified, rounds);
    const auto showdowns = stats.player_wins + stats.dealer_wins + stats.showdown_ties;
    print_event("Qualified showdown wins", stats.player_wins, showdowns);
    print_event("Qualified showdown losses", stats.dealer_wins, showdowns);
    print_event("Qualified showdown ties", stats.showdown_ties, showdowns);

    print_wager(main_basis, stats.main, rounds);
    if (side_wagers) {
        print_wager(pair_basis, stats.pair_plus, rounds);
        print_wager(six_basis, stats.six_card_bonus, rounds);
        print_wager(combined_basis, stats.combined, rounds);
    }
}

struct ExactMeans {
    double net;
    double stake;
};

ExactMeans exact_means(const ExactWager& exact)
{
    const auto rounds = static_cast<double>(exact.outcomes);
    return {static_cast<double>(exact.net_sum) / rounds, static_cast<double>(exact.stake_sum) / rounds};
}

void print_exact_delta(std::string_view label, double exact, double simulated,
                       std::string_view suffix, std::string_view delta_suffix)
{
    std::cout << "  Exact " << label << " = " << exact << suffix << " (delta " << std::showpos
              << simulated - exact << std::noshowpos << delta_suffix << ")\n";
}

void compare_exact_wager(const WagerBasis& basis, const WagerStats& simulated,
                         ExactMeans exact, std::uint64_t rounds)
{
    const auto estimated_ev = static_cast<double>(simulated.net_sum) / static_cast<double>(rounds);
    const auto initial_scale = -100 / basis.initial_stake;
    std::cout << basis.title << '\n';
    print_exact_delta("EV per round", exact.net, estimated_ev, " units", " units");
    print_exact_delta(basis.initial_edge_label, initial_scale * exact.net, initial_scale * estimated_ev,
                      "%", " pp");
    print_exact_delta("house edge per amount staked", -100 * exact.net / exact.stake,
                      edge_per_staked(simulated, rounds).value, "%", " pp");
}

void print_exact_comparison(const PolicyStats& simulated, const SimulationOptions& options)
{
    const auto main = exact_means(analyze_main().q64.main);
    std::cout << "\nExact comparison (delta = simulated minus exact)\n";
    compare_exact_wager(main_basis, simulated.main, main, options.rounds);
    if (options.side_wagers) {
        const auto pair = exact_means(analyze_pair_plus());
        const auto six = exact_means(analyze_six_card_bonus());
        compare_exact_wager(pair_basis, simulated.pair_plus, pair, options.rounds);
        compare_exact_wager(six_basis, simulated.six_card_bonus, six, options.rounds);
        compare_exact_wager(combined_basis, simulated.combined,
                            {main.net + pair.net + six.net, main.stake + pair.stake + six.stake},
                            options.rounds);
    }
}

void print_deal_events(const SimulationResult& result, const SimulationOptions& options)
{
    constexpr std::array categories{"Player high card", "Player pair", "Player flush",
                                    "Player straight", "Player three of a kind", "Player straight flush"};
    std::cout << "\nDeal events\n";
    print_event("Dealer qualifies unconditionally", result.dealer_qualifies, options.rounds);
    for (std::size_t category = 0; category < categories.size(); ++category) {
        print_event(categories[category], result.player_categories[category], options.rounds);
    }
    if (options.side_wagers) {
        print_event("Royal flushes (6 Card Bonus)", result.six_card_royals, options.rounds);
        if (result.six_card_royals < 20) {
            std::cout << "  Rare royal flushes can make 6 Card Bonus and combined EV intervals unreliable.\n";
        }
    }
}

} // namespace

int run_simulation_command(int argc, char* argv[])
{
    const auto command = parse_options(argc, argv);
    if (!command) {
        return 2;
    }

    const auto& options = command->simulation;
    const auto start = std::chrono::steady_clock::now();
    const auto result = simulate(options);
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

    std::cout << std::fixed << std::setprecision(9)
              << "Monte Carlo Three Card Poker\n"
              << "Rounds = " << options.rounds << '\n'
              << "Seed = " << options.seed << '\n'
              << "Policy = " << policy_name(options.policy) << '\n'
              << "Wagers = " << (options.side_wagers ? "all" : "main") << '\n'
              << "Workers = " << options.workers << '\n'
              << "Evaluation = " << (options.reference ? "reference" : "cached") << '\n'
              << "RNG = mt19937_64\n"
              << "Deal = partial Fisher-Yates with rejection before modulo\n"
              << "Simulation elapsed = " << elapsed.count() << " s\n";
    if (elapsed.count() > 0) {
        std::cout << "Throughput = " << static_cast<double>(options.rounds) / elapsed.count()
                  << " rounds/s\n";
    }

    print_deal_events(result, options);
    print_policy(options.policy, result.primary, options.rounds, options.side_wagers);
    if (options.compare && result.comparison) {
        print_policy(*options.compare, *result.comparison, options.rounds, options.side_wagers);
        print_estimate("Paired EV difference (primary - comparison)",
                       mean_estimate(result.paired_net_sum, result.paired_net_squared_sum, options.rounds),
                       1, " units");
    }
    if (command->compare_exact) {
        print_exact_comparison(result.primary, options);
    }
    return 0;
}
