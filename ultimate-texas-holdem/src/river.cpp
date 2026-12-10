#include "ultimate_texas_holdem/river.hpp"

#include "casino_holdem/analysis.hpp"

#include <algorithm>
#include <stdexcept>

namespace ultimate_texas_holdem {
namespace {

constexpr std::array actions{
    Action::fold, Action::play_1x, Action::play_2x, Action::play_3x, Action::play_4x};

struct DealerGroup {
    Score representative{};
    std::uint64_t count{};
};

void observe(RiverActionTotals& totals, const Settlement& settlement, std::uint64_t count) {
    const auto outcome = static_cast<std::size_t>(settlement.outcome);
    const auto payoff = settlement.main_net();
    totals.net += payoff * static_cast<std::int64_t>(count);
    totals.stake += settlement.main_stake() * count;
    totals.outcomes[outcome] += count;
    if (settlement.dealer_qualified) {
        totals.qualified_outcomes[outcome] += count;
    }
    totals.payoffs[payoff] += count;
}

} // namespace

RiverResult solve_river(const RiverView& view, std::span<const Card> deck) {
    const auto standard = casino_holdem::standard_deck();
    if (deck.empty()) {
        deck = standard;
    }
    casino_holdem::require_distinct(deck);

    casino_holdem::Seven player_cards{};
    std::ranges::copy(view.board(), player_cards.begin());
    std::ranges::copy(view.player(), player_cards.begin() + view.board().size());
    if (!std::ranges::all_of(player_cards, [&](Card card) {
            return std::ranges::find(deck, card) != deck.end();
        })) {
        throw std::invalid_argument("river view contains a card outside the deck");
    }
    std::array<Card, casino_holdem::deck_size> available{};
    const auto end = std::ranges::copy_if(deck, available.begin(), [&](Card card) {
        return std::ranges::find(player_cards, card) == player_cards.end();
    }).out;

    const auto count = static_cast<std::size_t>(end - available.begin());
    if (count < 2) {
        throw std::invalid_argument("river view requires at least two unseen cards");
    }

    const auto player = casino_holdem::rank_seven(player_cards);
    auto dealer_cards = player_cards;
    std::array<std::array<DealerGroup, 2>, 4> groups{};
    for (std::size_t i = 0; i + 1 < count; ++i) {
        dealer_cards[5] = available[i];
        for (std::size_t j = i + 1; j < count; ++j) {
            dealer_cards[6] = available[j];
            const auto dealer = casino_holdem::rank_seven(dealer_cards);
            const auto settlement = settle_scores(player, dealer, Action::play_1x);
            auto& group = groups[static_cast<std::size_t>(settlement.outcome)]
                                [settlement.dealer_qualified];
            group.representative = dealer;
            ++group.count;
        }
    }

    RiverResult result{};
    result.dealer_pairs = count * (count - 1) / 2;
    // For a fixed player score, qualification and hand comparison determine every wager.
    for (const auto& outcomes : groups) {
        for (const auto& group : outcomes) {
            if (group.count == 0) {
                continue;
            }
            for (std::size_t play = 0; play < actions.size(); ++play) {
                observe(result.by_play[play], settle_scores(player, group.representative, actions[play]),
                        group.count);
            }
        }
    }
    return result;
}

} // namespace ultimate_texas_holdem
