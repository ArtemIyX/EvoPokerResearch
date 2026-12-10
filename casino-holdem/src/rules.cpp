#include "casino_holdem/rules.hpp"

#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <bit>

namespace casino_holdem {
namespace {

constexpr unsigned high_rank(unsigned mask) { return std::bit_width(mask) + 1U; }
constexpr unsigned remove_high(unsigned& mask) {
    const auto rank = high_rank(mask);
    mask ^= 1U << (rank - 2);
    return rank;
}
constexpr unsigned straight_high(unsigned ranks) {
    const unsigned runs = ranks & (ranks >> 1) & (ranks >> 2) & (ranks >> 3) & (ranks >> 4);
    if (runs != 0) {
        return high_rank(runs) + 4;
    }
    return (ranks & 0x100fU) == 0x100fU ? 5U : 0U;
}
constexpr Score key(Category type, unsigned a, unsigned b = 0, unsigned c = 0,
                    unsigned d = 0, unsigned e = 0) {
    return (static_cast<Score>(type) << 20) | (a << 16) | (b << 12) | (c << 8) | (d << 4) | e;
}
Score with_kickers(Category type, unsigned first, unsigned mask, unsigned places) {
    auto result = key(type, first);
    for (unsigned i = 0; i < places; ++i) {
        result |= remove_high(mask) << (12 - 4 * i);
    }
    return result;
}
Score top_five(Category type, unsigned ranks) {
    const auto first = remove_high(ranks);
    return with_kickers(type, first, ranks, 4);
}
Seven combine(const Board& board, const Hole& hole) {
    return {board[0], board[1], board[2], board[3], board[4], hole[0], hole[1]};
}

} // namespace

Visible::Visible(Hole player, Flop flop) : player_(player), flop_(flop) {
    require_distinct(player_, flop_);
    std::ranges::sort(player_);
    std::ranges::sort(flop_);
}
Deal::Deal(Visible visible, Hole dealer, Hole runout)
    : visible_(visible), dealer_(dealer), runout_(runout) {
    require_distinct(visible_.player(), visible_.flop(), dealer_, runout_);
    std::ranges::sort(dealer_);
}
Board Deal::board() const {
    const auto& flop = visible_.flop();
    return {flop[0], flop[1], flop[2], runout_[0], runout_[1]};
}
Card parse_card(std::string_view name) {
    if (name.size() != 2) {
        throw std::invalid_argument("expected card like As, Td or 2c");
    }
    const auto rank = std::string_view{"23456789TJQKA"}.find(name.front());
    const auto suit = std::string_view{"cdhs"}.find(name.back());
    if (rank == std::string_view::npos || suit == std::string_view::npos) {
        throw std::invalid_argument("invalid rank or suit");
    }
    return Card{static_cast<unsigned>(13 * suit + rank)};
}

Score detail::rank_masks(const SuitMasks& masks) {
    for (const auto suit : masks) {
        if (std::popcount(suit) >= 5) {
            const auto straight = straight_high(suit);
            if (straight != 0) {
                return key(straight == 14 ? Category::royal : Category::straight_flush, straight);
            }
            // With seven cards a flush cannot coexist with quads or a full house.
            return top_five(Category::flush, suit);
        }
    }
    const auto [a, b, c, d] = masks;
    const unsigned ranks = a | b | c | d;
    const unsigned quad = a & b & c & d;
    if (quad != 0) {
        return key(Category::quads, high_rank(quad), high_rank(ranks ^ quad));
    }
    const unsigned trips = (a & b & (c | d)) | (c & d & (a | b));
    const unsigned pairs = (a & b) | (c & d) | ((a | b) & (c | d));
    if (trips != 0) {
        const auto trip = high_rank(trips);
        const auto others = pairs & ~(1U << (trip - 2));
        if (others != 0) {
            return key(Category::full_house, trip, high_rank(others));
        }
    }
    const auto straight = straight_high(ranks);
    if (straight != 0) {
        return key(Category::straight, straight);
    }
    if (trips != 0) {
        return with_kickers(Category::trips, high_rank(trips), ranks ^ trips, 2);
    }
    if (pairs != 0) {
        unsigned rest = pairs;
        const auto first = remove_high(rest);
        if (rest != 0) {
            const auto second = high_rank(rest);
            const auto kicker_mask = ranks & ~((1U << (first - 2)) | (1U << (second - 2)));
            return key(Category::two_pair, first, second, high_rank(kicker_mask));
        }
        return with_kickers(Category::pair, first, ranks ^ pairs, 3);
    }
    return top_five(Category::high, ranks);
}

Score detail::rank_pair(const SuitMasks& board_masks, Card first, Card second) {
    auto masks = board_masks;
    add_card(masks, first);
    add_card(masks, second);
    return rank_masks(masks);
}
Score rank_seven(const Seven& cards) {
    require_distinct(cards);
    return detail::rank_masks(detail::suit_masks(cards));
}
Score rank_reference(const Seven& cards) {
    require_distinct(cards);
    Score best = 0;
    for (std::size_t a = 0; a < cards.size(); ++a) {
        for (std::size_t b = a + 1; b < cards.size(); ++b) {
            caribbean_stud_poker::FiveCards subset{};
            std::size_t next = 0;
            for (std::size_t i = 0; i < cards.size(); ++i) {
                if (i != a && i != b) {
                    subset[next++] = caribbean_stud_poker::Card{cards[i].id()};
                }
            }
            const auto score = caribbean_stud_poker::evaluate_five(subset);
            const auto [k1, k2, k3, k4, k5] = score.ranks;
            best = std::max(best, key(static_cast<Category>(score.category), k1, k2, k3, k4, k5));
        }
    }
    return best;
}
int ante_odds(Score score) {
    constexpr std::array odds{1, 1, 1, 1, 1, 2, 3, 10, 20, 100};
    return odds.at(static_cast<std::size_t>(category(score)));
}
Settlement settle_scores(Score player, Score dealer, bool play) {
    if (!play) {
        return {Outcome::fold, -1, 0};
    }
    if (!qualifies(dealer)) {
        return {Outcome::dealer_unqualified, ante_odds(player), 0};
    }
    if (player > dealer) {
        return {Outcome::win, ante_odds(player), 2};
    }
    if (player < dealer) {
        return {Outcome::loss, -1, -2};
    }
    return {Outcome::tie, 0, 0};
}
Settlement settle(const Deal& deal, bool play) {
    if (!play) {
        return {Outcome::fold, -1, 0};
    }
    const auto board = deal.board();
    return settle_scores(rank_seven(combine(board, deal.visible().player())),
                         rank_seven(combine(board, deal.dealer())), true);
}

} // namespace casino_holdem
