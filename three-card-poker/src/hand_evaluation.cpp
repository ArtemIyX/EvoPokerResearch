#include "three_card_poker/hand_evaluation.hpp"

#include <algorithm>
#include <functional>

namespace three_card_poker {
namespace {

template <std::size_t N>
std::array<std::uint8_t, N> descending_ranks(const std::array<Card, N>& cards)
{
    std::array<std::uint8_t, N> ranks{};
    std::ranges::transform(cards, ranks.begin(), [](Card card) {
        return static_cast<std::uint8_t>(card.rank());
    });
    std::ranges::sort(ranks, std::greater<>{});
    return ranks;
}

template <std::size_t N>
std::uint8_t straight_top(const std::array<std::uint8_t, N>& ranks)
{
    if (std::ranges::adjacent_find(ranks, [](int higher, int lower) {
            return higher != lower + 1;
        }) == ranks.end()) {
        return ranks.front();
    }

    // An ace-low straight has an ace followed by N, N-1, ..., 2.
    if (ranks.front() == 14) {
        for (std::size_t i = 1; i < ranks.size(); ++i) {
            if (ranks[i] != N + 1 - i) {
                return 0;
            }
        }
        return static_cast<std::uint8_t>(N);
    }

    return 0;
}

template <std::size_t N>
bool same_suit(const std::array<Card, N>& cards)
{
    const unsigned suit = cards.front().suit();
    return std::ranges::all_of(cards, [suit](Card card) {
        return card.suit() == suit;
    });
}

FiveCardScore evaluate_five_distinct(const FiveCards& cards)
{
    const auto ranks = descending_ranks(cards);
    const auto top = straight_top(ranks);
    const bool flush = same_suit(cards);
    using Category = FiveCardCategory;

    if (flush && top != 0) {
        return {Category::straight_flush, {top}};
    }

    std::array<unsigned, 15> counts{};
    for (const auto rank : ranks) {
        ++counts[rank];
    }

    std::uint8_t quad = 0;
    std::uint8_t trip = 0;
    std::array<std::uint8_t, 2> pairs{};
    std::size_t pair_count = 0;
    std::array<std::uint8_t, 5> kickers{};
    std::size_t kicker_count = 0;

    for (std::uint8_t rank = 14; rank >= 2; --rank) {
        switch (counts[rank]) {
        case 4:
            quad = rank;
            break;
        case 3:
            trip = rank;
            break;
        case 2:
            pairs[pair_count++] = rank;
            break;
        case 1:
            kickers[kicker_count++] = rank;
            break;
        }
    }

    if (quad != 0) {
        return {Category::four_of_a_kind, {quad, kickers[0]}};
    }
    if (trip != 0 && pair_count != 0) {
        return {Category::full_house, {trip, pairs[0]}};
    }
    if (flush) {
        return {Category::flush, ranks};
    }
    if (top != 0) {
        return {Category::straight, {top}};
    }
    if (trip != 0) {
        return {Category::three_of_a_kind, {trip, kickers[0], kickers[1]}};
    }
    if (pair_count == 2) {
        return {Category::two_pair, {pairs[0], pairs[1], kickers[0]}};
    }
    if (pair_count == 1) {
        return {Category::pair, {pairs[0], kickers[0], kickers[1], kickers[2]}};
    }
    return {Category::high_card, ranks};
}

}

ThreeCardScore evaluate_three(const ThreeCards& cards)
{
    validate_distinct_cards(cards);
    const auto ranks = descending_ranks(cards);
    const auto top = straight_top(ranks);
    const bool flush = same_suit(cards);
    using Category = ThreeCardCategory;

    if (flush && top != 0) {
        return {Category::straight_flush, {top}};
    }
    if (ranks.front() == ranks.back()) {
        return {Category::three_of_a_kind, {ranks.front()}};
    }
    if (top != 0) {
        return {Category::straight, {top}};
    }
    if (flush) {
        return {Category::flush, ranks};
    }
    if (ranks[0] == ranks[1]) {
        return {Category::pair, {ranks[0], ranks[2]}};
    }
    if (ranks[1] == ranks[2]) {
        return {Category::pair, {ranks[1], ranks[0]}};
    }
    return {Category::high_card, ranks};
}

FiveCardScore evaluate_five(const FiveCards& cards)
{
    validate_distinct_cards(cards);
    return evaluate_five_distinct(cards);
}

FiveCardScore best_five_of_six(const SixCards& cards)
{
    validate_distinct_cards(cards);
    FiveCards subset{cards[0], cards[1], cards[2], cards[3], cards[4]};
    auto best = evaluate_five_distinct(subset);

    for (std::size_t i = 0; i < subset.size(); ++i) {
        subset[i] = cards.back();
        best = std::max(best, evaluate_five_distinct(subset));
        subset[i] = cards[i];
    }

    return best;
}

}
