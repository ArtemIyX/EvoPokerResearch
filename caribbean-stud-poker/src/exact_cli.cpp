#include "exact_cli.hpp"

#include "caribbean_stud_poker/exact.hpp"
#include "caribbean_stud_poker/hand_counts.hpp"
#include "caribbean_stud_poker/policy_table.hpp"

#include <iomanip>
#include <iostream>
#include <optional>
#include <string_view>

namespace caribbean_stud_poker {
namespace {

double ratio(std::int64_t numerator, std::uint64_t denominator)
{
    return static_cast<double>(numerator) / static_cast<double>(denominator);
}

void print_policy(std::string_view name, const ExactPolicy& policy)
{
    const auto ev = ratio(policy.net_sum, policy.deals);
    const auto play_rate = static_cast<double>(policy.played) / static_cast<double>(policy.deals);
    std::cout << name << '\n'
              << "  Player EV / Ante: " << ev << " (" << policy.net_sum << '/' << policy.deals << ")\n"
              << "  House edge / Ante: " << -100 * ev << "%\n"
              << "  House edge / total main stake: " << -100 * ratio(policy.net_sum, policy.stake_sum()) << "%\n"
              << "  Play rate: " << 100 * play_rate << "%\n"
              << "  Decisions differing from optimal with upcard: " << policy.decisions_different << '\n'
              << "  Outcome counts and net sums (Ante units)\n"
              << "    Folds: " << policy.folded << " (" << -static_cast<std::int64_t>(policy.folded) << ")\n"
              << "    Played, dealer unqualified: " << policy.dealer_unqualified
              << " (" << policy.dealer_unqualified << ")\n"
              << "    Qualifying wins: " << policy.player_wins << " (" << policy.qualifying_win_net << ")\n"
              << "    Qualifying losses: " << policy.dealer_wins
              << " (" << -3 * static_cast<std::int64_t>(policy.dealer_wins) << ")\n"
              << "    Qualifying ties: " << policy.ties << " (0)\n";
}

} // namespace

void print_exact(const std::filesystem::path& policy_path)
{
    std::optional<OptimalPolicyTable> table;
    if (!policy_path.empty()) {
        table.emplace();
    }
    const auto result = analyze_exact({}, table ? &*table : nullptr);
    const auto bonus = count_bonus_hands();
    if (table) {
        table->save(policy_path);
    }
    std::cout << "Caribbean Stud Poker exact results (" << ruleset_id << ")\n"
              << "Player hands: " << result.player_hands << '\n'
              << "Visible states: " << result.visible_states << '\n'
              << "Full deals: " << result.deals << '\n'
              << "Equal-EV visible states: " << result.upcard_equal_ev << '\n'
              << "Equal-EV blind hands: " << result.blind_equal_ev << '\n'
              << std::fixed << std::setprecision(9);
    print_policy("Optimal with dealer upcard", result.with_upcard);
    print_policy("Optimal without dealer upcard", result.without_upcard);
    print_policy("Wizard heuristic", result.wizard);
    print_policy("Pair or better", result.pair_or_better);
    print_policy("Fold all", result.fold_all);
    const auto upcard_gain = result.with_upcard.net_sum - result.without_upcard.net_sum;
    const auto heuristic_cost = result.with_upcard.net_sum - result.wizard.net_sum;
    std::cout << "EV gained from upcard / Ante: " << ratio(upcard_gain, result.deals) << '\n'
              << "Wizard EV cost / Ante: " << ratio(heuristic_cost, result.deals) << '\n'
              << "5+1 Bonus (per Bonus unit)\n"
              << "  Unordered six-card sets: " << bonus.outcomes << '\n'
              << "  Player EV / Bonus unit: " << ratio(bonus.net_sum, bonus.outcomes)
              << " (" << bonus.net_sum << '/' << bonus.outcomes << ")\n"
              << "  House edge / Bonus unit: " << -100 * ratio(bonus.net_sum, bonus.outcomes) << "%\n";
}

void print_solve(const VisibleState& visible)
{
    const auto counts = count_dealer_reference(visible);
    const auto play_sum = play_net_sum(evaluate_five(visible.player()), counts);
    const auto total = counts.total();
    const auto action = optimal_action(play_sum, total);
    std::cout << "Caribbean Stud Poker visible-state result (" << ruleset_id << ")\n"
              << "Dealer completions: " << total << '\n'
              << "Dealer unqualified: " << counts.unqualified << '\n'
              << "Qualifying wins: " << counts.wins << '\n'
              << "Qualifying losses: " << counts.losses << '\n'
              << "Qualifying ties: " << counts.ties << '\n'
              << std::fixed << std::setprecision(9)
              << "Play EV / Ante: " << ratio(play_sum, total) << " (" << play_sum << '/' << total << ")\n"
              << "Fold EV / Ante: -1\n"
              << "Optimal action: " << (action == Action::play ? "Play" : "Fold") << '\n';
}

} // namespace caribbean_stud_poker
