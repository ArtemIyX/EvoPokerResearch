#include "caribbean_stud_poker/deal.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace caribbean_stud_poker {
namespace {

constexpr std::uint64_t card_bit(Card card) noexcept
{
    return std::uint64_t{1} << card.id();
}

std::uint64_t accumulate_cards(std::span<const Card> cards, std::uint64_t seen)
{
    for (const Card card : cards) {
        const auto bit = card_bit(card);
        if ((seen & bit) != 0) {
            throw std::invalid_argument("duplicate card in Caribbean Stud Poker deal");
        }
        seen |= bit;
    }
    return seen;
}

} // namespace

VisibleState::VisibleState(FiveCards player, Card dealer_upcard)
    : player_{player}, dealer_upcard_{dealer_upcard}
{
    accumulate_cards(player_, card_bit(dealer_upcard_));
    std::ranges::sort(player_, {}, &Card::id);
}

Deal::Deal(FiveCards player, Card dealer_upcard, FourCards dealer_hidden)
    : visible_state_{player, dealer_upcard}, dealer_hidden_{dealer_hidden}
{
    const auto visible = accumulate_cards(player, card_bit(dealer_upcard));
    accumulate_cards(dealer_hidden_, visible);
    std::ranges::sort(dealer_hidden_, {}, &Card::id);
}

} // namespace caribbean_stud_poker
