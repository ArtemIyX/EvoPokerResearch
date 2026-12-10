#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace casino_holdem {

inline constexpr std::string_view ruleset = "evolution-casino-holdem-v2.7.4-main";
inline constexpr unsigned deck_size = 52;

class Card {
public:
    constexpr Card() = default;
    constexpr explicit Card(unsigned id) {
        if (id >= deck_size) {
            throw std::invalid_argument("card ID must be in [0, 51]");
        }
        id_ = static_cast<std::uint8_t>(id);
    }
    [[nodiscard]] constexpr unsigned id() const { return id_; }
    [[nodiscard]] constexpr unsigned rank() const { return id_ % 13 + 2; }
    [[nodiscard]] constexpr unsigned suit() const { return id_ / 13; }
    constexpr auto operator<=>(const Card&) const = default;
private:
    std::uint8_t id_{};
};

template <std::size_t N> using Cards = std::array<Card, N>;
using Hole = Cards<2>;
using Flop = Cards<3>;
using Board = Cards<5>;
using Seven = Cards<7>;

template <typename... Groups>
void require_distinct(const Groups&... groups) {
    std::uint64_t used = 0;
    const auto add = [&](const auto& group) {
        for (const Card card : group) {
            const auto bit = std::uint64_t{1} << card.id();
            if ((used & bit) != 0) {
                throw std::invalid_argument("duplicate card");
            }
            used |= bit;
        }
    };
    (add(groups), ...);
}

class Visible {
public:
    Visible(Hole player, Flop flop);
    [[nodiscard]] const Hole& player() const { return player_; }
    [[nodiscard]] const Flop& flop() const { return flop_; }
private:
    Hole player_;
    Flop flop_;
};

class Deal {
public:
    Deal(Visible visible, Hole dealer, Hole runout);
    [[nodiscard]] const Visible& visible() const { return visible_; }
    [[nodiscard]] const Hole& dealer() const { return dealer_; }
    [[nodiscard]] Board board() const;
private:
    Visible visible_;
    Hole dealer_;
    Hole runout_;
};

[[nodiscard]] Card parse_card(std::string_view name);

enum class Category { high, pair, two_pair, trips, straight, flush, full_house, quads,
                      straight_flush, royal };
inline constexpr std::array<std::string_view, 10> category_names{
    "High card", "Pair", "Two pair", "Three of a kind", "Straight", "Flush",
    "Full house", "Four of a kind", "Straight flush", "Royal flush"};

using Score = std::uint32_t;
[[nodiscard]] constexpr Category category(Score score) { return static_cast<Category>(score >> 20); }
[[nodiscard]] Score rank_seven(const Seven& cards);
[[nodiscard]] Score rank_reference(const Seven& cards);
[[nodiscard]] int ante_odds(Score score);

enum class Outcome { fold, dealer_unqualified, win, loss, tie };
inline constexpr std::array<std::string_view, 5> outcome_names{
    "Fold", "Dealer unqualified", "Qualifying win", "Qualifying loss", "Qualifying tie"};

struct Settlement {
    Outcome outcome;
    int ante_net;
    int play_net;
    [[nodiscard]] int net() const { return ante_net + play_net; }
};

[[nodiscard]] constexpr bool qualifies(Score score) {
    return category(score) >= Category::two_pair ||
        (category(score) == Category::pair && ((score >> 16) & 15U) >= 4);
}

[[nodiscard]] Settlement settle_scores(Score player, Score dealer, bool play);
[[nodiscard]] Settlement settle(const Deal& deal, bool play);

namespace detail {

// Each distinct card contributes one bit to its suit's 13-bit rank mask.
using SuitMasks = std::array<unsigned, 4>;
constexpr void add_card(SuitMasks& masks, Card card) {
    masks[card.suit()] |= 1U << (card.rank() - 2);
}
template <std::size_t N> constexpr SuitMasks suit_masks(const Cards<N>& cards) {
    SuitMasks result{};
    for (const auto card : cards) {
        add_card(result, card);
    }
    return result;
}
[[nodiscard]] Score rank_masks(const SuitMasks& masks);
[[nodiscard]] Score rank_pair(const SuitMasks& board_masks, Card first, Card second);

} // namespace detail
} // namespace casino_holdem
