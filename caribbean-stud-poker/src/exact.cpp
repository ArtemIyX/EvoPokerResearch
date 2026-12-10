#include "caribbean_stud_poker/exact.hpp"
#include "caribbean_stud_poker/policy_table.hpp"
#include "hand_index.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace caribbean_stud_poker {
namespace {

using Amount = std::int64_t;
using Count = std::uint64_t;

using detail::HandIndex;

// At most C(47,5) * 5 = 7,669,695 deals contribute to a single player hand.
struct BlindTotals {
    Amount play_net{};
    std::uint32_t unqualified{};
    std::uint32_t wins{};
    std::uint32_t ties{};
    std::uint32_t losses{};
    std::uint8_t play_upcards{};

    DealerCounts counts() const noexcept { return {unqualified, wins, ties, losses}; }
};

Amount win_net(const HandScore& player, const DealerCounts& counts)
{
    return static_cast<Amount>(counts.wins) * (1 + 2 * play_multiplier(player.category));
}

Amount play_net(const DealerCounts& counts, Amount qualifying_win_net)
{
    return static_cast<Amount>(counts.unqualified) + qualifying_win_net
        - 3 * static_cast<Amount>(counts.losses);
}

void record(ExactPolicy& policy, Action action, const DealerCounts& counts, Count deals,
            Amount net, Amount qualifying_win_net) noexcept
{
    policy.deals += deals;
    if (action == Action::fold) {
        policy.folded += deals;
        policy.net_sum -= static_cast<Amount>(deals);
        return;
    }
    policy.played += deals;
    policy.dealer_unqualified += counts.unqualified;
    policy.player_wins += counts.wins;
    policy.ties += counts.ties;
    policy.dealer_wins += counts.losses;
    policy.net_sum += net;
    policy.qualifying_win_net += qualifying_win_net;
}

} // namespace

std::int64_t play_net_sum(const HandScore& player, const DealerCounts& counts)
{
    return play_net(counts, win_net(player, counts));
}

Action optimal_action(std::int64_t play_sum, std::uint64_t deals) noexcept
{
    // A nonnegative numerator wins unless a zero-deal state is tied at zero.
    if (play_sum >= 0) {
        return play_sum != 0 || deals != 0 ? Action::play : Action::fold;
    }
    // Compute the loss magnitude without negating the minimum signed integer.
    const auto loss = static_cast<Count>(-(play_sum + 1)) + 1;
    return loss < deals ? Action::play : Action::fold;
}

Action wizard_action(const HandScore& player, Card upcard) noexcept
{
    if (player.category >= HandCategory::pair) {
        return Action::play;
    }
    if (!dealer_qualifies(player)) {
        return Action::fold;
    }

    const unsigned rank = upcard.rank();
    const auto matches = [&player](unsigned wanted) {
        return std::ranges::find(player.ranks, wanted) != player.ranks.end();
    };

    // Wizard of Odds, Caribbean Stud Poker Strategy.
    const bool matching_upcard = matches(rank);
    if (rank <= 12 && matching_upcard) {
        return Action::play;
    }
    if (rank >= 13 && (matches(12) || matches(11))) {
        return Action::play;
    }
    if (!matching_upcard && matches(12) && rank < player.ranks[3]) {
        return Action::play;
    }
    return Action::fold;
}

ExactResult analyze_exact(std::span<const Card> deck, OptimalPolicyTable* policy)
{
    const HandIndex index{deck};
    OptimalPolicyTable generated;
    if (policy != nullptr) {
        if (index.player_hands() != detail::choose[Card::deck_size][detail::hand_size]) {
            throw std::invalid_argument("the optimal policy table requires a full deck");
        }
        generated.initialize();
    }

    std::vector<BlindTotals> by_hand(index.player_hands());

    ExactResult result;
    result.player_hands = index.player_hands();
    visit_exact_states([&](const ExactState& state) {
        const auto& counts = state.counts;
        const auto deals = counts.total();
        ++result.visible_states;
        result.deals += deals;

        const auto qualifying_win_net = win_net(state.score, counts);
        const auto net = play_net(counts, qualifying_win_net);
        const auto optimal = optimal_action(net, deals);
        const auto wizard = wizard_action(state.score, state.upcard);
        const auto pair_play = state.score.category >= HandCategory::pair ? Action::play : Action::fold;

        result.upcard_equal_ev += net == -static_cast<Amount>(deals);
        result.wizard.decisions_different += wizard != optimal;
        result.pair_or_better.decisions_different += pair_play != optimal;
        result.fold_all.decisions_different += optimal == Action::play;
        record(result.with_upcard, optimal, counts, deals, net, qualifying_win_net);
        record(result.wizard, wizard, counts, deals, net, qualifying_win_net);
        record(result.pair_or_better, pair_play, counts, deals, net, qualifying_win_net);

        const auto hand_index = index(state.player);
        if (policy != nullptr && optimal == Action::play) {
            generated.record_upcard_play(hand_index, state.player, state.upcard);
        }
        auto& blind = by_hand[hand_index];
        blind.play_net += net;
        blind.unqualified += static_cast<std::uint32_t>(counts.unqualified);
        blind.wins += static_cast<std::uint32_t>(counts.wins);
        blind.ties += static_cast<std::uint32_t>(counts.ties);
        blind.losses += static_cast<std::uint32_t>(counts.losses);
        blind.play_upcards += optimal == Action::play;
    }, deck);

    for (std::size_t hand_index = 0; hand_index < by_hand.size(); ++hand_index) {
        const auto& blind = by_hand[hand_index];
        const auto counts = blind.counts();
        const auto deals = counts.total();
        const auto action = optimal_action(blind.play_net, deals);
        const auto qualifying_win_net = blind.play_net - play_net(counts, 0);
        result.blind_equal_ev += blind.play_net == -static_cast<Amount>(deals);
        result.without_upcard.decisions_different += action == Action::play
            ? index.upcards_per_hand() - blind.play_upcards : blind.play_upcards;
        record(result.without_upcard, action, counts, deals, blind.play_net, qualifying_win_net);
        if (policy != nullptr && action == Action::play) {
            generated.record_blind_play(hand_index);
        }
    }

    record(result.fold_all, Action::fold, {}, result.deals, 0, 0);
    if (policy != nullptr) {
        policy->actions_.swap(generated.actions_);
    }
    return result;
}

} // namespace caribbean_stud_poker
