#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <stdexcept>

namespace caribbean_stud_poker {
namespace {

template <std::size_t N>
void validate_distinct(const std::array<Card, N>& cards)
{
    std::uint64_t seen = 0;
    for (const Card card : cards) {
        const auto bit = std::uint64_t{1} << card.id();
        if ((seen & bit) != 0) {
            throw std::invalid_argument("duplicate card in Caribbean Stud Poker hand");
        }
        seen |= bit;
    }
}

using Rank = std::uint8_t;
using Category = HandCategory;

constexpr Rank highest_rank(unsigned rank_mask) noexcept
{
    return static_cast<Rank>(std::bit_width(rank_mask) - 1U);
}

constexpr Rank straight_high(unsigned rank_mask) noexcept
{
    constexpr auto wheel_mask = (1U << 14U) | (0b1111U << 2U);
    if (rank_mask == wheel_mask) {
        return 5;
    }
    const auto high = highest_rank(rank_mask);
    if (high >= 6 && rank_mask == (0b11111U << (high - 4U))) {
        return high;
    }
    return 0;
}

HandScore evaluate_distinct_five(const FiveCards& cards) noexcept
{
    std::array<unsigned, 15> occurrences{};
    unsigned rank_mask = 0;
    const unsigned suit = cards.front().suit();
    bool flush = true;
    for (const Card card : cards) {
        const unsigned rank = card.rank();
        ++occurrences[rank];
        rank_mask |= 1U << rank;
        flush = flush && card.suit() == suit;
    }

    const Rank straight = straight_high(rank_mask);
    if (straight != 0) {
        if (flush) {
            return {straight == 14 ? Category::royal_flush : Category::straight_flush, {straight}};
        }
        return {Category::straight, {straight}};
    }

    Rank quad = 0;
    Rank trip = 0;
    std::array<Rank, 2> pairs{};
    std::size_t pair_count = 0;
    std::array<Rank, 5> singles{};
    std::size_t single_count = 0;
    while (rank_mask != 0) {
        const Rank rank = highest_rank(rank_mask);
        rank_mask ^= 1U << rank;
        switch (occurrences[rank]) {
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
            singles[single_count++] = rank;
            break;
        }
    }

    if (quad != 0) {
        return {Category::four_of_a_kind, {quad, singles[0]}};
    }
    if (trip != 0 && pair_count != 0) {
        return {Category::full_house, {trip, pairs[0]}};
    }
    if (flush) {
        return {Category::flush, singles};
    }
    if (trip != 0) {
        return {Category::three_of_a_kind, {trip, singles[0], singles[1]}};
    }
    if (pair_count == 2) {
        return {Category::two_pair, {pairs[0], pairs[1], singles[0]}};
    }
    if (pair_count == 1) {
        return {Category::pair, {pairs[0], singles[0], singles[1], singles[2]}};
    }
    return {Category::high_card, singles};
}

} // namespace

HandScore evaluate_five(const FiveCards& cards)
{
    validate_distinct(cards);
    return evaluate_distinct_five(cards);
}

HandScore best_five_of_six(const SixCards& cards)
{
    validate_distinct(cards);
    FiveCards subset{cards[0], cards[1], cards[2], cards[3], cards[4]};
    auto best = evaluate_distinct_five(subset);
    for (std::size_t i = 0; i < subset.size(); ++i) {
        // Replace one of the first five cards to visit the subset omitting it.
        subset[i] = cards.back();
        best = std::max(best, evaluate_distinct_five(subset));
        subset[i] = cards[i];
    }
    return best;
}

} // namespace caribbean_stud_poker
