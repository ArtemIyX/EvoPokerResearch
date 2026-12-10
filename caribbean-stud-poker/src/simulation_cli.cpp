#include "simulation_cli.hpp"

#include "caribbean_stud_poker/policy_table.hpp"
#include "caribbean_stud_poker/simulation.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace caribbean_stud_poker {
namespace {

struct CommandOptions {
    std::uint64_t rounds;
    std::uint64_t seed;
    std::filesystem::path policy_path;
};

std::uint64_t parse_unsigned(std::string_view text, std::string_view flag)
{
    std::uint64_t value{};
    const auto end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || parsed != end) {
        throw std::invalid_argument(std::string{flag} + " requires an unsigned 64-bit integer");
    }
    return value;
}

CommandOptions parse_options(int argc, char* argv[])
{
    std::optional<std::uint64_t> rounds;
    std::optional<std::uint64_t> seed;
    std::filesystem::path policy_path;
    for (int i = 2; i < argc; ++i) {
        const std::string_view flag{argv[i]};
        if (flag != "--rounds" && flag != "--seed" && flag != "--policy-file") {
            throw std::invalid_argument("unknown option " + std::string{flag});
        }
        if (++i == argc) {
            throw std::invalid_argument("missing value for " + std::string{flag});
        }
        const std::string_view value{argv[i]};
        if (value.empty() || value.starts_with("--")) {
            throw std::invalid_argument("missing value for " + std::string{flag});
        }
        if (flag == "--rounds" && !rounds) {
            rounds = parse_unsigned(value, flag);
        } else if (flag == "--seed" && !seed) {
            seed = parse_unsigned(value, flag);
        } else if (flag == "--policy-file" && policy_path.empty()) {
            policy_path = value;
        } else {
            throw std::invalid_argument("duplicate option " + std::string{flag});
        }
    }
    if (!rounds || !seed || policy_path.empty()) {
        throw std::invalid_argument("requires --policy-file PATH, --rounds N and --seed U64");
    }
    if (*rounds == 0 || *rounds > max_simulation_rounds) {
        throw std::invalid_argument("--rounds must be between 1 and " +
                                    std::to_string(max_simulation_rounds));
    }
    return {*rounds, *seed, policy_path};
}

void print_estimate(std::string_view label, const Estimate& estimate, double scale = 1,
                    std::string_view suffix = {})
{
    std::cout << "  " << label << ": " << estimate.value * scale << suffix;
    if (estimate.uncertainty) {
        const auto& uncertainty = *estimate.uncertainty;
        const double lower = scale >= 0 ? uncertainty.lower : uncertainty.upper;
        const double upper = scale >= 0 ? uncertainty.upper : uncertainty.lower;
        const double magnitude = scale >= 0 ? scale : -scale;
        std::cout << " (variance " << uncertainty.variance * scale * scale
                  << ", SE " << uncertainty.standard_error * magnitude << suffix
                  << ", 95% CI [" << lower * scale << suffix << ", " << upper * scale << suffix << "])";
    } else {
        std::cout << " (variance and 95% CI require at least two rounds)";
    }
    std::cout << '\n';
}

void print_sign_counts(const WagerStats& wager)
{
    std::cout << "  Profitable rounds: " << wager.profitable << '\n'
              << "  Break-even rounds: " << wager.even << '\n'
              << "  Losing rounds: " << wager.losing << '\n';
}

void print_simulation(const SimulationResult& result)
{
    constexpr std::array names{
        "Optimal with dealer upcard",
        "Optimal without dealer upcard",
        "Wizard heuristic",
        "Pair or better",
        "Fold all",
    };
    constexpr std::array categories{
        "High card", "Pair", "Two pair", "Three of a kind", "Straight",
        "Flush", "Full house", "Four of a kind", "Straight flush", "Royal flush",
    };
    static_assert(names.size() == std::tuple_size_v<decltype(result.policies)>);
    static_assert(categories.size() == std::tuple_size_v<decltype(result.player_categories)>);
    std::cout << "Caribbean Stud Poker Monte Carlo (" << ruleset_id << ")\n"
              << "Rounds: " << result.rounds << '\n'
              << "Seed: " << result.seed << '\n'
              << "Deal stream: mt19937_64, serial partial Fisher-Yates\n"
              << "Dealer qualifying rounds across all deals: " << result.dealer_qualifies << '\n'
              << std::fixed << std::setprecision(9);
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto& policy = result.policies[i];
        const auto ev = mean_estimate(policy.main, result.rounds);
        std::cout << names[i] << '\n'
                  << "  Main net sum: " << policy.main.net_sum << '\n'
                  << "  Main total stake: " << policy.main.stake_sum << '\n';
        print_estimate("Player EV / Ante", ev);
        print_estimate("House edge / Ante", ev, -100, "%");
        print_estimate("House edge / total main stake",
                       stake_edge_estimate(policy.main, result.rounds), 100, "%");
        if (i != static_cast<std::size_t>(SimulationPolicy::with_upcard)) {
            print_estimate("Paired EV gain from optimal with upcard / Ante",
                           mean_estimate(result.paired_vs_optimal[i], result.rounds));
        }
        std::cout << "  Played: " << policy.played << '\n'
                  << "  Folds: " << policy.folded << '\n'
                  << "  Played, dealer unqualified: " << policy.dealer_unqualified << '\n'
                  << "  Qualifying wins: " << policy.player_wins << '\n'
                  << "  Qualifying losses: " << policy.dealer_wins << '\n'
                  << "  Qualifying ties: " << policy.ties << '\n';
        print_sign_counts(policy.main);
    }
    std::cout << "5+1 Bonus (per Bonus unit)\n"
              << "  Bonus net sum: " << result.bonus.net_sum << '\n'
              << "  Bonus total stake: " << result.bonus.stake_sum << '\n';
    const auto bonus_ev = mean_estimate(result.bonus, result.rounds);
    print_estimate("Player EV / Bonus unit", bonus_ev);
    print_estimate("House edge / Bonus unit", bonus_ev, -100, "%");
    print_sign_counts(result.bonus);

    std::cout << "Hand category counts (player, 5+1 best-of-six)\n";
    for (std::size_t i = 0; i < categories.size(); ++i) {
        std::cout << "  " << categories[i] << ": " << result.player_categories[i]
                  << ", " << result.bonus_categories[i] << '\n';
    }
}

} // namespace

int run_simulation_command(int argc, char* argv[])
{
    CommandOptions options{};
    try {
        options = parse_options(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Invalid simulate arguments: " << error.what() << '\n';
        return 2;
    }
    try {
        const auto policy = OptimalPolicyTable::load(options.policy_path);
        print_simulation(simulate(options.rounds, options.seed, &policy));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Simulation failed: " << error.what() << '\n';
        return 1;
    }
}

} // namespace caribbean_stud_poker
