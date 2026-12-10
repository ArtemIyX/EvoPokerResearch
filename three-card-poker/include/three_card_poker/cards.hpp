#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace three_card_poker {

class Card {
public:
    static constexpr unsigned deck_size = 52;

    constexpr Card() noexcept = default;

    // IDs are grouped by suit, from deuce through ace in each suit.
    constexpr explicit Card(unsigned id)
    {
        if (id >= deck_size) {
            throw std::invalid_argument("card ID must be in [0, 51]");
        }
        id_ = static_cast<std::uint8_t>(id);
    }

    constexpr unsigned id() const noexcept { return id_; }
    constexpr unsigned rank() const noexcept { return id_ % 13U + 2U; }
    constexpr unsigned suit() const noexcept { return id_ / 13U; }

    constexpr bool operator==(const Card&) const noexcept = default;

private:
    std::uint8_t id_{};
};

using ThreeCards = std::array<Card, 3>;
using FiveCards = std::array<Card, 5>;
using SixCards = std::array<Card, 6>;

template <std::size_t N>
constexpr void validate_distinct_cards(const std::array<Card, N>& cards)
{
    std::uint64_t seen = 0;
    for (const Card card : cards) {
        const auto bit = std::uint64_t{1} << card.id();
        if ((seen & bit) != 0) {
            throw std::invalid_argument("duplicate card");
        }
        seen |= bit;
    }
}

}
