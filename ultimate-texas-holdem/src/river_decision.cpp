#include "ultimate_texas_holdem/river_decision.hpp"

#include "ultimate_texas_holdem/river.hpp"
#include "casino_holdem/analysis.hpp"

#include <array>
#include <bit>

namespace ultimate_texas_holdem {
namespace {

struct DealerCardGroup {
    Card first;
    Card second;
    int count{};

    void add(Card card) {
        if (count++ == 0) first = card;
        else second = card;
    }
};

} // namespace

bool play_river(const RiverView& view) {
    using casino_holdem::detail::add_card;
    constexpr int pairs = static_cast<int>(full_river_dealer_pairs);
    constexpr int worst_swing = -ante_units;
    constexpr unsigned ranks = 13;
    constexpr unsigned rank_mask = (1U << ranks) - 1;
    static const auto deck = casino_holdem::standard_deck();

    const auto board = casino_holdem::detail::suit_masks(view.board());
    auto blocked = board;
    for (const auto card : view.player()) add_card(blocked, card);

    // With only two dealer hole cards, flushes can use only a suit already
    // present at least three times on the board. There can be at most one.
    unsigned flush_suit = static_cast<unsigned>(board.size());
    for (unsigned suit = 0; suit < board.size(); ++suit) {
        if (std::popcount(board[suit]) >= 3) flush_suit = suit;
    }

    // Within a group, rank and flush eligibility are identical. A
    // representative pair has the same score as every pair it stands for.
    std::array<DealerCardGroup, 2 * ranks> groups{};
    for (unsigned suit = 0; suit < board.size(); ++suit) {
        auto available = rank_mask & ~blocked[suit];
        while (available != 0) {
            const auto rank = static_cast<unsigned>(std::countr_zero(available));
            groups[rank + (suit == flush_suit ? ranks : 0)].add(deck[suit * ranks + rank]);
            available &= available - 1;
        }
    }

    const auto group_count = flush_suit < board.size() ? 2 * ranks : ranks;
    const auto player = casino_holdem::detail::rank_pair(board, view.player()[0], view.player()[1]);
    // A real high-card score exceeds zero. Settling against zero supplies the
    // player's exact Blind win amount without duplicating the paytable.
    const auto blind = settle_scores(player, 0, Action::play_1x).blind.net;
    const auto winning_swing = blind + ante_units - fold_net;
    const auto best_swing = winning_swing + (dealer_qualifies(player) ? ante_units : 0);

    auto remaining = pairs;
    int advantage = 0;
    const auto accumulate = [&](auto board_with_first, Card second, int weight) {
        add_card(board_with_first, second);
        const auto dealer = casino_holdem::detail::rank_masks(board_with_first);
        const auto qualification = dealer_qualifies(dealer) ? ante_units : 0;
        if (player > dealer) {
            advantage += (winning_swing + qualification) * weight;
        } else if (player < dealer) {
            advantage -= qualification * weight;
        } else {
            advantage -= fold_net * weight;
        }
        remaining -= weight;
    };

    for (unsigned first = 0; first < group_count; ++first) {
        const auto& left = groups[first];
        if (left.count == 0) continue;
        auto board_with_first = board;
        add_card(board_with_first, left.first);
        if (left.count > 1) {
            accumulate(board_with_first, left.second, left.count * (left.count - 1) / 2);
        }
        for (auto second = first + 1; second < group_count; ++second) {
            const auto& right = groups[second];
            if (right.count != 0) {
                accumulate(board_with_first, right.first, left.count * right.count);
            }
        }
        // The unvisited physical pairs may take any payout within these bounds.
        if (advantage + worst_swing * remaining > 0) return true;
        if (advantage + best_swing * remaining <= 0) return false;
    }
    return advantage > 0;
}

} // namespace ultimate_texas_holdem
