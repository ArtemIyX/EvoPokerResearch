#pragma once

#include "caribbean_stud_poker/cards.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace caribbean_stud_poker::detail {

constexpr std::size_t hand_size = FiveCards{}.size();

constexpr auto subset_counts()
{
    std::array<std::array<std::uint32_t, hand_size + 1>, Card::deck_size + 1> counts{};
    for (std::size_t n = 0; n < counts.size(); ++n) {
        counts[n][0] = 1;
        for (std::size_t k = 1; k <= std::min(n, hand_size); ++k) {
            counts[n][k] = counts[n - 1][k - 1] + counts[n - 1][k];
        }
    }
    return counts;
}

constexpr auto choose = subset_counts();

// The ascending player cards give a dense colexicographic index within the deck.
class HandIndex {
public:
    explicit HandIndex(std::span<const Card> deck)
        : deck_size_{deck.empty() ? Card::deck_size : deck.size()}
    {
        if (deck_size_ < 10 || deck_size_ > Card::deck_size) {
            throw std::invalid_argument("exact analysis requires a deck of 10 to 52 cards");
        }
        if (deck.empty()) {
            for (std::size_t id = 0; id < ordinals_.size(); ++id) {
                ordinals_[id] = id;
            }
        } else {
            std::array<bool, Card::deck_size> present{};
            for (Card card : deck) {
                if (present[card.id()]) {
                    throw std::invalid_argument("duplicate card in exact analysis deck");
                }
                present[card.id()] = true;
            }
            std::size_t ordinal = 0;
            for (std::size_t id = 0; id < present.size(); ++id) {
                if (present[id]) {
                    ordinals_[id] = ordinal++;
                }
            }
        }
    }

    std::size_t player_hands() const noexcept { return choose[deck_size_][hand_size]; }
    std::size_t upcards_per_hand() const noexcept { return deck_size_ - hand_size; }

    std::size_t operator()(const FiveCards& hand) const noexcept
    {
        std::size_t index = 0;
        for (std::size_t i = 0; i < hand_size; ++i) {
            index += choose[ordinals_[hand[i].id()]][i + 1];
        }
        return index;
    }

private:
    std::size_t deck_size_;
    std::array<std::size_t, Card::deck_size> ordinals_{};
};

} // namespace caribbean_stud_poker::detail
