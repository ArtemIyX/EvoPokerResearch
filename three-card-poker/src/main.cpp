#include "three_card_poker/exact.hpp"
#include "report_cli.hpp"
#include "simulation_cli.hpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <ranges>
#include <string_view>

namespace {

using namespace three_card_poker;

struct ExactOptions {
    bool optimal = false;
    bool all_wagers = false;
    bool reference = false;
};

void print_help()
{
    std::cout << "Three Card Poker\n"
                 "Usage: three_card_poker [--help]\n"
                 "       three_card_poker exact [--policy q64|optimal] [--wagers main|all] [--reference]\n"
                 "       three_card_poker solve [--objective main-ev]\n"
                 "       three_card_poker simulate --rounds N --seed S\n"
                 "           [--policy q64|always-fold|always-play|dealer-mimic]\n"
                 "           [--wagers main|all] [--compare POLICY] [--compare-exact]\n"
                 "           [--workers N] [--reference]\n"
                 "       three_card_poker report --rounds N --seed S\n"
                 "           [--format markdown|json|csv] [--workers N] [--revision ID]\n";
}

int invalid_arguments()
{
    std::cerr << "Invalid arguments. Run three_card_poker --help for usage.\n";
    return 2;
}

bool parse_exact_options(int argc, char* argv[], ExactOptions& options)
{
    bool policy_seen = false;
    bool wagers_seen = false;
    for (int i = 2; i < argc; ++i) {
        const std::string_view name = argv[i];
        if (name == "--reference" && !options.reference) {
            options.reference = true;
            continue;
        }
        if (++i == argc) {
            return false;
        }
        const std::string_view value = argv[i];
        if (name == "--policy" && !policy_seen && (value == "q64" || value == "optimal")) {
            options.optimal = value == "optimal";
            policy_seen = true;
        } else if (name == "--wagers" && !wagers_seen && (value == "main" || value == "all")) {
            options.all_wagers = value == "all";
            wagers_seen = true;
        } else {
            return false;
        }
    }
    return true;
}

double ratio(std::int64_t numerator, std::uint64_t denominator)
{
    return static_cast<double>(numerator) / static_cast<double>(denominator);
}

void print_wager(const ExactWager& wager, std::string_view basis)
{
    const double ev = ratio(wager.net_sum, wager.outcomes);
    std::cout << "  Outcomes = " << wager.outcomes << '\n'
              << "  Total stake = " << wager.stake_sum << " units\n"
              << "  Net payoff sum = " << wager.net_sum << " units\n"
              << "  Player EV per " << basis << " = " << ev << " units\n"
              << "  House edge per " << basis << " = " << -100 * ev << "%\n"
              << "  House edge per amount staked = "
              << -100 * ratio(wager.net_sum, wager.stake_sum) << "%\n";
}

void print_event(std::string_view label, std::uint64_t count, std::uint64_t outcomes)
{
    const double rate = 100.0 * static_cast<double>(count) / static_cast<double>(outcomes);
    std::cout << "  " << label << " = " << count << " (" << rate << "%)\n";
}

void print_policy(std::string_view label, const ExactPolicy& policy)
{
    std::cout << label << " (Ante, Play and Ante Bonus)\n";
    print_wager(policy.main, "Ante");
    std::cout << "  Counts and percentages of all assignments\n";
    print_event("Played", policy.played, policy.main.outcomes);
    print_event("Folded", policy.folded, policy.main.outcomes);
    print_event("Played against nonqualifying dealer", policy.dealer_unqualified, policy.main.outcomes);
    print_event("Qualified showdown wins", policy.player_wins, policy.main.outcomes);
    print_event("Qualified showdown losses", policy.dealer_wins, policy.main.outcomes);
    print_event("Qualified showdown ties", policy.showdown_ties, policy.main.outcomes);
}

void print_histogram(const ExactWager& wager)
{
    std::cout << "  Net payoff (units)       Outcomes\n";
    for (const auto& [net, count] : wager.payoffs) {
        std::cout << "  " << std::setw(18) << net << std::setw(15) << count << '\n';
    }
}

void print_sides(bool reference)
{
    const auto pair_plus = analyze_pair_plus();
    std::cout << "\nPair Plus (one-unit stake)\n";
    print_wager(pair_plus, "Pair Plus stake");
    print_histogram(pair_plus);

    const auto six_card_bonus = analyze_six_card_bonus(reference);
    std::cout << "\n6 Card Bonus (one-unit stake)\n";
    print_wager(six_card_bonus, "6 Card Bonus stake");
    print_histogram(six_card_bonus);
}

void print_card(Card card)
{
    constexpr std::string_view ranks = "23456789TJQKA";
    constexpr std::string_view suits = "cdhs";
    std::cout << ranks[card.rank() - 2] << suits[card.suit()];
}

std::string_view action_name(Action action)
{
    return action == Action::play ? "Play" : "Fold";
}

void print_comparison(const ExactMain& result)
{
    const auto disagrees = [](const ExactDecision& decision) {
        return decision.optimal != decision.q64;
    };
    const auto differing_hands = std::ranges::count_if(result.decisions, disagrees);

    std::cout << "Exact Play/Fold strategy (maximize main-game EV)\n";
    print_policy("Optimal", result.optimal);
    std::cout << '\n';
    print_policy("Q-6-4", result.q64);
    print_event("Dealer qualifies unconditionally", result.dealer_qualifies, result.optimal.main.outcomes);

    std::cout << "\nConcrete player hands = " << result.decisions.size() << '\n'
              << "Equal-EV hands (optimal chooses Fold) = " << result.equal_ev_hands << '\n'
              << "Action disagreements = " << differing_hands << '\n';
    for (const auto& decision : result.decisions | std::views::filter(disagrees)) {
        std::cout << "  ";
        for (const auto card : decision.player) {
            print_card(card);
            std::cout << ' ';
        }
        std::cout << "optimal " << action_name(decision.optimal)
                  << ", Q-6-4 " << action_name(decision.q64)
                  << ", Play EV " << ratio(decision.play_net_sum, decision.dealer_hands)
                  << " (" << decision.play_net_sum << '/' << decision.dealer_hands
                  << "), Fold EV -1\n";
    }
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
        print_help();
        return 0;
    }

    const std::string_view command = argv[1];
    if (command == "report") {
        const auto status = run_report_command(argc, argv);
        return status == 2 ? invalid_arguments() : status;
    }
    if (command == "simulate") {
        const auto status = run_simulation_command(argc, argv);
        return status == 2 ? invalid_arguments() : status;
    }
    if (command == "exact") {
        ExactOptions options;
        if (!parse_exact_options(argc, argv, options)) {
            return invalid_arguments();
        }
        const auto result = options.reference ? analyze_main_reference() : analyze_main();
        std::cout << std::fixed << std::setprecision(9) << "Exact Three Card Poker\n";
        const auto& policy = options.optimal ? result.optimal : result.q64;
        print_policy(options.optimal ? "Optimal" : "Q-6-4", policy);
        print_event("Dealer qualifies unconditionally", result.dealer_qualifies, policy.main.outcomes);
        print_histogram(policy.main);
        if (options.all_wagers) {
            print_sides(options.reference);
        }
        return 0;
    }

    if (command == "solve"
        && (argc == 2 || (argc == 4 && std::string_view{argv[2]} == "--objective"
                                     && std::string_view{argv[3]} == "main-ev"))) {
        std::cout << std::fixed << std::setprecision(9);
        print_comparison(analyze_main());
        return 0;
    }

    return invalid_arguments();
}
