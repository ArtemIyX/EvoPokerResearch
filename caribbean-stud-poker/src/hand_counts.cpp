#include "caribbean_stud_poker/hand_counts.hpp"

#include "caribbean_stud_poker/settlement.hpp"

namespace caribbean_stud_poker {
namespace {

// Visit each unordered hand once using increasing card IDs.
template<std::size_t Size, typename Visit>
void visit_hands(Visit visit)
{
    static_assert(Size > 0 && Size <= Card::deck_size);
    std::array<unsigned, Size> ids{};
    for (std::size_t i = 0; i < Size; ++i) {
        ids[i] = static_cast<unsigned>(i);
    }

    for (;;) {
        std::array<Card, Size> hand;
        for (std::size_t i = 0; i < Size; ++i) {
            hand[i] = Card{ids[i]};
        }
        visit(hand);

        // Advance the rightmost ID with room to grow, then reset its suffix.
        auto prefix = Size;
        while (prefix > 0 &&
               ids[prefix - 1] == Card::deck_size - (Size - prefix + 1)) {
            --prefix;
        }
        if (prefix == 0) {
            return;
        }

        ++ids[prefix - 1];
        for (std::size_t i = prefix; i < Size; ++i) {
            ids[i] = ids[i - 1] + 1;
        }
    }
}

} // namespace

FiveCardCounts count_five_card_hands()
{
    FiveCardCounts result;
    visit_hands<5>([&result](const FiveCards& hand) {
        const auto score = evaluate_five(hand);
        ++result.categories[static_cast<std::size_t>(score.category)];
        result.dealer_qualifying += dealer_qualifies(score);
    });
    return result;
}

BonusCounts count_bonus_hands()
{
    BonusCounts result;
    visit_hands<6>([&result](const SixCards& hand) {
        const auto category = best_five_of_six(hand).category;
        ++result.categories[static_cast<std::size_t>(category)];
    });
    for (std::size_t i = 0; i < result.categories.size(); ++i) {
        const auto count = result.categories[i];
        result.outcomes += count;
        result.net_sum += static_cast<std::int64_t>(count) *
                          bonus_net(static_cast<HandCategory>(i));
    }
    return result;
}

} // namespace caribbean_stud_poker
