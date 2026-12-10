#include "caribbean_stud_poker/exact.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using namespace caribbean_stud_poker;

void check(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::uint64_t player_mask(const FiveCards& player)
{
    std::uint64_t mask = 0;
    for (const auto card : player) {
        mask |= std::uint64_t{1} << card.id();
    }
    return mask;
}

struct BlindRow {
    std::int64_t play_sum{};
    std::int64_t deals{};
};

void test_reduced_deck()
{
    // Repeated ranks in multiple suits create qualifying ties and shared card blockers.
    constexpr std::array deck{
        Card{0}, Card{1}, Card{2}, Card{3}, Card{11}, Card{12},
        Card{13}, Card{14}, Card{15}, Card{16}, Card{24}, Card{25},
    };
    constexpr std::uint64_t player_hands = 792;  // C(12,5)
    constexpr std::uint64_t upcards = 7;
    constexpr std::uint64_t completions = 15;  // C(6,4)
    constexpr auto state_count = player_hands * upcards;
    constexpr auto total_deals = state_count * completions;

    std::map<std::uint64_t, BlindRow> blind;
    std::set<std::pair<std::uint64_t, unsigned>> visible;
    std::int64_t upcard_net = 0;
    std::uint64_t qualifying_ties = 0;
    visit_exact_states([&](const ExactState& state) {
        const auto mask = player_mask(state.player);
        check((mask & (std::uint64_t{1} << state.upcard.id())) == 0,
              "counter emitted an upcard in the player's hand");
        check(visible.emplace(mask, state.upcard.id()).second,
              "counter emitted duplicate visible state");
        const auto counts = count_dealer_reference(VisibleState{state.player, state.upcard}, deck);
        check(state.counts == counts, "sweep differs from the brute-force oracle");
        check(counts.total() == completions, "incorrect reduced-deck completion count");
        check(state.score == evaluate_five(state.player), "incorrect cached player rank");
        qualifying_ties += counts.ties;

        const auto win_payout = 1 + 2 * play_multiplier(state.score.category);
        const auto play_net = static_cast<std::int64_t>(counts.unqualified) +
            win_payout * static_cast<std::int64_t>(counts.wins) -
            3 * static_cast<std::int64_t>(counts.losses);
        const auto fold_net = -static_cast<std::int64_t>(completions);
        check(play_net_sum(state.score, counts) == play_net, "incorrect conditional Play net");
        upcard_net += std::max(play_net, fold_net);
        auto& row = blind[mask];
        row.play_sum += play_net;
        row.deals += static_cast<std::int64_t>(completions);
    }, deck);
    check(visible.size() == state_count && blind.size() == player_hands,
          "reduced-deck coverage mismatch");
    check(qualifying_ties > 0, "reduced deck failed to exercise qualifying ties");

    std::int64_t blind_net = 0;
    for (const auto& entry : blind) {
        const auto& row = entry.second;
        check(row.deals == static_cast<std::int64_t>(upcards * completions),
              "blind policy missed a legal upcard");
        blind_net += std::max(row.play_sum, -row.deals);
    }
    const auto result = analyze_exact(deck);
    check(result.player_hands == player_hands && result.visible_states == state_count &&
              result.deals == total_deals, "incorrect reduced-deck denominators");
    check(result.with_upcard.net_sum == upcard_net, "visible policy EV differs from oracle");
    check(result.without_upcard.net_sum == blind_net, "blind policy EV differs from oracle");
    check(result.with_upcard.net_sum >= result.without_upcard.net_sum,
          "more information reduced the optimal EV");
    check(optimal_action(-15, 15) == Action::fold, "equal EV must Fold");
    check(optimal_action(-14, 15) == Action::play, "Play must maximize conditional EV");
    check(optimal_action(-16, 15) == Action::fold, "Fold must maximize conditional EV");
}

void check_policy_totals(const ExactPolicy& policy, std::uint64_t deals)
{
    check(policy.deals == deals, "policy deal count mismatch");
    check(policy.played + policy.folded == deals, "played/folded do not partition deals");
    check(policy.dealer_unqualified + policy.player_wins + policy.dealer_wins + policy.ties ==
              policy.played, "showdown outcomes do not partition played deals");
    check(policy.stake_sum() == deals + 2 * policy.played, "incorrect total main stake");
    const auto net = -static_cast<std::int64_t>(policy.folded) +
        static_cast<std::int64_t>(policy.dealer_unqualified) + policy.qualifying_win_net -
        3 * static_cast<std::int64_t>(policy.dealer_wins);
    check(policy.net_sum == net, "outcome contributions do not reconcile to total net");
}

void test_full_deck_fixtures()
{
    const std::array fixtures{
        VisibleState{{Card{12}, Card{24}, Card{28}, Card{40}, Card{0}}, Card{25}},
        VisibleState{{Card{12}, Card{24}, Card{28}, Card{40}, Card{0}}, Card{26}},
        VisibleState{{Card{8}, Card{9}, Card{10}, Card{11}, Card{12}}, Card{25}},
        VisibleState{{Card{0}, Card{14}, Card{28}, Card{41}, Card{5}}, Card{45}},
    };
    struct Sample {
        FiveCards player;
        HandScore score;
        DealerCounts counts;
        bool seen{};
    };
    std::array<std::vector<Sample>, Card::deck_size> samples;

    for (const auto& visible : fixtures) {
        const auto expected = count_dealer_reference(visible);
        check(expected.total() == 163'185, "full-deck fixture denominator mismatch");
        if (visible == fixtures.front()) {
            check(expected.ties > 0, "Ace-King fixture must include qualifying ties");
        }
        for (unsigned shift = 0; shift < 4; ++shift) {
            const auto rename_suit = [shift](Card card) {
                return Card{(card.id() + 13U * shift) % Card::deck_size};
            };
            auto player = visible.player();
            std::ranges::transform(player, player.begin(), rename_suit);
            const VisibleState renamed{player, rename_suit(visible.dealer_upcard())};
            const auto counts = count_dealer_reference(renamed);
            check(counts == expected, "renaming suits changed oracle counts");
            samples[renamed.dealer_upcard().id()].push_back(
                {renamed.player(), evaluate_five(renamed.player()), counts});
        }
    }

    // Exercise the same full-deck rank sweep and suit expansion used by the policy solver.
    visit_exact_states([&](const ExactState& state) {
        for (auto& sample : samples[state.upcard.id()]) {
            if (state.player == sample.player) {
                check(!sample.seen, "production sweep emitted the same fixture twice");
                check(state.score == sample.score && state.counts == sample.counts,
                      "production sweep fixture differs from full-deck oracle");
                sample.seen = true;
            }
        }
    });
    for (const auto& upcard_samples : samples) {
        for (const auto& sample : upcard_samples) {
            check(sample.seen, "production sweep did not emit full-deck fixture");
        }
    }
}

void test_full_policy()
{
    test_full_deck_fixtures();
    constexpr std::uint64_t deal_count = 19'933'230'517'200;
    const auto result = analyze_exact();
    check(result.player_hands == 2'598'960 && result.visible_states == 122'151'120 &&
              result.deals == deal_count, "full-deck count mismatch");
    for (const auto* policy : {&result.with_upcard, &result.without_upcard, &result.wizard,
                              &result.pair_or_better, &result.fold_all}) {
        check_policy_totals(*policy, deal_count);
        check(result.with_upcard.net_sum >= policy->net_sum, "optimal policy lost to a baseline");
    }
    check(result.with_upcard.net_sum > result.without_upcard.net_sum,
          "expected positive information value for the dealer upcard");
    check(result.without_upcard.net_sum >= result.pair_or_better.net_sum,
          "optimal blind policy lost to a blind baseline");
    check(result.fold_all.net_sum == -static_cast<std::int64_t>(deal_count),
          "fold-all must lose one Ante every deal");

    // Reprice the independently published U.S. outcome counts at Evolution's
    // higher straight, flush, full-house and quads payouts. The strategy and
    // the counts of these always-play outcomes are the same across the tables.
    // https://wizardofodds.com/games/caribbean-stud-poker/#house-edge
    constexpr std::int64_t evolution_payout_gain = 2 * 43'805'516'100LL +
        4 * 21'856'990'280LL + 6 * 16'624'475'280LL + 10 * 2'832'435'800LL;
    check(result.with_upcard.net_sum == evolution_payout_gain - 1'041'372'912'372LL,
          "optimal net differs from repriced published return table");
    check(result.with_upcard.folded == 9'523'005'974'460LL &&
              result.with_upcard.dealer_unqualified == 4'532'514'033'720LL &&
              result.with_upcard.ties == 321'623'100LL &&
              result.with_upcard.dealer_wins == 2'726'592'727'512LL,
          "optimal outcome counts differ from published return table");
    check(result.wizard.net_sum == evolution_payout_gain - 1'041'417'758'724LL,
          "Wizard net differs from repriced published return table");
    check(result.pair_or_better.net_sum == evolution_payout_gain - 1'090'272'101'460LL,
          "pair-or-better net differs from repriced published return table");

    const auto net = static_cast<double>(result.with_upcard.net_sum);
    const auto ante_rtp = 1 + net / static_cast<double>(deal_count);
    const auto stake_rtp = 1 + net / static_cast<double>(result.with_upcard.stake_sum());
    std::cout << "Exact net sum (with/without upcard): " << result.with_upcard.net_sum
              << "/" << result.without_upcard.net_sum << '\n'
              << "RTP per Ante: " << 100 * ante_rtp << "%, per total stake: "
              << 100 * stake_rtp << "%\n";
    check(std::lround(ante_rtp * 10'000) == 9'630, "Evolution Ante RTP mismatch");
    check(std::lround(stake_rtp * 10'000) == 9'819, "Evolution total-stake RTP mismatch");
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        if (argc != 2) {
            throw std::invalid_argument("expected reduced or full");
        }
        const std::string_view mode{argv[1]};
        if (mode == "reduced") {
            test_reduced_deck();
        } else if (mode == "full") {
            test_full_policy();
        } else {
            throw std::invalid_argument("expected reduced or full");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
