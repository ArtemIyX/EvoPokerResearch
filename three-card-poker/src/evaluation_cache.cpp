#include "evaluation_cache.hpp"
#include "wager_rules.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace three_card_poker::detail {
namespace {

constexpr auto make_binomials()
{
    std::array<std::array<std::uint32_t, 6>, Card::deck_size + 1> values{};
    for (std::size_t n = 0; n < values.size(); ++n) {
        values[n][0] = 1;
        for (std::size_t k = 1; k < values[n].size() && k <= n; ++k) {
            values[n][k] = values[n - 1][k - 1] + values[n - 1][k];
        }
    }
    return values;
}

constexpr auto binomials = make_binomials();
constexpr auto royal_class = static_cast<std::uint8_t>(FiveCardCategory::straight_flush) + 1;

template <std::size_t Size, std::size_t Position = Size, typename Visit>
void visit_in_index_order(std::array<Card, Size>& cards, unsigned end, const Visit& visit)
{
    if constexpr (Position == 0) {
        visit(cards);
    } else {
        // With the largest card changing slowest, combinations are visited in
        // their colexicographic index order: sum of C(card ID, position + 1).
        for (unsigned id = static_cast<unsigned>(Position - 1); id < end; ++id) {
            cards[Position - 1] = Card{id};
            visit_in_index_order<Size, Position - 1>(cards, id, visit);
        }
    }
}

const auto& three_card_scores()
{
    static const auto scores = [] {
        std::vector<ThreeCardScore> result;
        result.reserve(binomials[Card::deck_size][3]);
        ThreeCards cards;
        visit_in_index_order(cards, Card::deck_size, [&result](const ThreeCards& hand) {
            result.push_back(evaluate_three(hand));
        });
        return result;
    }();
    return scores;
}

const auto& five_card_classes()
{
    static const auto classes = [] {
        std::vector<std::uint8_t> result;
        result.reserve(binomials[Card::deck_size][5]);
        FiveCards cards;
        visit_in_index_order(cards, Card::deck_size, [&result](const FiveCards& hand) {
            const auto score = evaluate_five(hand);
            // Within a category only a royal flush changes the bonus payout.
            const auto tag = score.is_royal_flush() ? royal_class : static_cast<unsigned>(score.category);
            result.push_back(static_cast<std::uint8_t>(tag));
        });
        return result;
    }();
    return classes;
}

} // namespace

const ThreeCardScore& cached_three(const ThreeCards& cards)
{
    unsigned first = cards[0].id();
    unsigned second = cards[1].id();
    unsigned third = cards[2].id();
    if (first > second) {
        std::swap(first, second);
    }
    if (second > third) {
        std::swap(second, third);
    }
    if (first > second) {
        std::swap(first, second);
    }

    return three_card_scores()[first + binomials[second][2] + binomials[third][3]];
}

int cached_six_card_bonus(const SixCards& cards)
{
    std::array<unsigned, 6> ids{};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        ids[i] = cards[i].id();
    }
    std::sort(ids.begin(), ids.end());

    const auto& classes = five_card_classes();
    std::uint32_t index = 0;
    for (std::size_t i = 0; i < ids.size() - 1; ++i) {
        index += binomials[ids[i]][i + 1];
    }
    auto best = classes[index];

    // Start by omitting the largest card. Moving the omitted card one slot
    // left changes just one binomial term in the next five-card index.
    for (std::size_t slot = ids.size() - 1; slot > 0; --slot) {
        index += binomials[ids[slot]][slot] - binomials[ids[slot - 1]][slot];
        best = std::max(best, classes[index]);
    }
    if (best == royal_class) {
        return six_card_bonus_multiplier({FiveCardCategory::straight_flush, {14}});
    }
    return six_card_bonus_multiplier({static_cast<FiveCardCategory>(best), {}});
}

} // namespace three_card_poker::detail
