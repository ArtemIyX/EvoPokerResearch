#include "caribbean_stud_poker/exact_count.hpp"
#include "caribbean_stud_poker/settlement.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace caribbean_stud_poker {
namespace {

constexpr auto make_binomials()
{
    std::array<std::array<unsigned, 6>, Card::deck_size + 1> table{};
    for (unsigned n = 0; n <= Card::deck_size; ++n) {
        table[n][0] = 1;
        for (unsigned k = 1; k <= std::min(n, 5U); ++k) {
            table[n][k] = table[n - 1][k - 1] + table[n - 1][k];
        }
    }
    return table;
}

constexpr auto binomials = make_binomials();

constexpr auto subset_offsets = [] {
    std::array<unsigned, 6> offsets{};
    for (unsigned size = 1; size < offsets.size(); ++size) {
        offsets[size] = offsets[size - 1] + binomials[Card::deck_size][size - 1];
    }
    return offsets;
}();

std::vector<Card> normalized_deck(std::span<const Card> deck)
{
    if (deck.empty()) {
        std::vector<Card> full;
        full.reserve(Card::deck_size);
        for (unsigned id = 0; id < Card::deck_size; ++id) {
            full.emplace_back(id);
        }
        return full;
    }
    if (deck.size() < 10 || deck.size() > Card::deck_size) {
        throw std::invalid_argument("the exact deck must contain 10 to 52 distinct cards");
    }
    std::vector<Card> sorted(deck.begin(), deck.end());
    std::ranges::sort(sorted, {}, &Card::id);
    if (std::ranges::adjacent_find(sorted) != sorted.end()) {
        throw std::invalid_argument("duplicate card in exact deck");
    }
    return sorted;
}

template <std::size_t N, typename Visitor>
void for_each_hand(std::span<const Card> deck, const Visitor& visit)
{
    if (deck.size() < N) {
        return;
    }
    std::array<std::size_t, N> indices{};
    for (std::size_t i = 0; i < N; ++i) {
        indices[i] = i;
    }
    for (;;) {
        std::array<Card, N> hand;
        for (std::size_t i = 0; i < N; ++i) {
            hand[i] = deck[indices[i]];
        }
        visit(hand);
        auto position = N;
        while (position != 0 && indices[position - 1] == deck.size() - N + position - 1) {
            --position;
        }
        if (position == 0) {
            break;
        }
        ++indices[position - 1];
        for (auto i = position; i < N; ++i) {
            indices[i] = indices[i - 1] + 1;
        }
    }
}

template <std::size_t N, typename Visitor>
void for_each_subset_key(const std::array<Card, N>& cards, const Visitor& visit)
{
    // The rank of sorted IDs c1 through ck is sum(C(ci, i)). Size offsets keep
    // different subset lengths disjoint in a contiguous counter array.
    // The player's size-five term is zero because the dealer hides four cards.
    visit(0U, 1);
    for (std::size_t a = 0; a < N; ++a) {
        const auto key_a = binomials[cards[a].id()][1];
        visit(subset_offsets[1] + key_a, -1);
        for (auto b = a + 1; b < N; ++b) {
            const auto key_b = key_a + binomials[cards[b].id()][2];
            visit(subset_offsets[2] + key_b, 1);
            for (auto c = b + 1; c < N; ++c) {
                const auto key_c = key_b + binomials[cards[c].id()][3];
                visit(subset_offsets[3] + key_c, -1);
                for (auto d = c + 1; d < N; ++d) {
                    const auto key_d = key_c + binomials[cards[d].id()][4];
                    visit(subset_offsets[4] + key_d, 1);
                }
            }
        }
    }
}

struct PrefixEntry {
    std::uint32_t unqualified{};
    std::uint32_t wins{};
    std::uint32_t ties{};
};

class DealerPrefixes {
public:
    using Field = std::uint32_t PrefixEntry::*;

    void record(const FourCards& hidden, Field field)
    {
        for_each_subset_key(hidden, [&](unsigned key, int) {
            ++(entries_[key].*field);
        });
    }

    void advance(const FourCards& hidden)
    {
        for_each_subset_key(hidden, [&](unsigned key, int) {
            ++entries_[key].wins;
            --entries_[key].ties;
        });
    }

    [[nodiscard]] DealerCounts disjoint_from(const FiveCards& player,
                                             std::int64_t completions) const
    {
        std::int64_t unqualified = 0;
        std::int64_t wins = 0;
        std::int64_t ties = 0;
        for_each_subset_key(player, [&](unsigned key, int sign) {
            const auto& entry = entries_[key];
            unqualified += sign * std::int64_t{entry.unqualified};
            wins += sign * std::int64_t{entry.wins};
            ties += sign * std::int64_t{entry.ties};
        });
        const auto losses = completions - unqualified - wins - ties;
        if (unqualified < 0 || wins < 0 || ties < 0 || losses < 0) {
            throw std::logic_error("inclusion-exclusion produced an invalid outcome count");
        }
        return {static_cast<std::uint64_t>(unqualified), static_cast<std::uint64_t>(wins),
                static_cast<std::uint64_t>(ties), static_cast<std::uint64_t>(losses)};
    }

private:
    std::vector<PrefixEntry> entries_ = std::vector<PrefixEntry>(subset_offsets[5]);
};

bool contains(std::span<const Card> cards, Card card)
{
    return std::ranges::find(cards, card) != cards.end();
}

void require_visible_cards(std::span<const Card> deck, const VisibleState& visible)
{
    if (!contains(deck, visible.dealer_upcard())) {
        throw std::invalid_argument("dealer upcard is absent from the exact deck");
    }
    for (const Card card : visible.player()) {
        if (!contains(deck, card)) {
            throw std::invalid_argument("player card is absent from the exact deck");
        }
    }
}

FourCards hidden_cards(const FiveCards& dealer, Card upcard)
{
    FourCards hidden;
    std::ranges::copy_if(dealer, hidden.begin(), [upcard](Card card) { return card != upcard; });
    return hidden;
}

HandScore dealer_score(Card upcard, const FourCards& hidden)
{
    return evaluate_five({upcard, hidden[0], hidden[1], hidden[2], hidden[3]});
}

struct ScoredHand {
    FiveCards cards;
    HandScore score;
};

std::vector<ScoredHand> sorted_hands(std::span<const Card> deck)
{
    std::vector<ScoredHand> hands;
    hands.reserve(binomials[deck.size()][5]);
    for_each_hand<5>(deck, [&](const FiveCards& cards) {
        hands.push_back({cards, evaluate_five(cards)});
    });
    std::ranges::sort(hands, {}, &ScoredHand::score);
    return hands;
}

FiveCards rotate_suits(const FiveCards& cards, unsigned shift)
{
    const auto offset = shift * 13U;
    const auto first_wrap = std::ranges::lower_bound(cards, Card::deck_size - offset,
                                                    {}, &Card::id);
    // Wrapped card IDs precede the rest, preserving order within each range.
    FiveCards rotated;
    auto output = rotated.begin();
    for (auto card = first_wrap; card != cards.end(); ++card) {
        *output++ = Card{card->id() + offset - Card::deck_size};
    }
    for (auto card = cards.begin(); card != first_wrap; ++card) {
        *output++ = Card{card->id() + offset};
    }
    return rotated;
}

void sweep_upcard(std::span<const ScoredHand> hands, Card upcard, unsigned completions,
                  unsigned suit_count, const std::function<void(const ExactState&)>& visitor)
{
    const auto first_qualifying = std::ranges::partition_point(hands, [](const ScoredHand& hand) {
        return !dealer_qualifies(hand.score);
    });
    DealerPrefixes prefixes;
    for (auto hand = hands.begin(); hand != first_qualifying; ++hand) {
        if (contains(hand->cards, upcard)) {
            prefixes.record(hidden_cards(hand->cards, upcard), &PrefixEntry::unqualified);
        }
    }

    const auto emit = [&](const ScoredHand& player) {
        const auto counts = prefixes.disjoint_from(player.cards, completions);
        visitor({player.cards, upcard, player.score, counts});
        for (unsigned shift = 1; shift < suit_count; ++shift) {
            visitor({rotate_suits(player.cards, shift), Card{upcard.id() + 13U * shift},
                     player.score, counts});
        }
    };
    for (auto player = hands.begin(); player != first_qualifying; ++player) {
        if (!contains(player->cards, upcard)) {
            emit(*player);
        }
    }

    auto group_begin = first_qualifying;
    while (group_begin != hands.end()) {
        auto group_end = group_begin + 1;
        while (group_end != hands.end() && group_end->score == group_begin->score) {
            ++group_end;
        }
        for (auto dealer = group_begin; dealer != group_end; ++dealer) {
            if (contains(dealer->cards, upcard)) {
                prefixes.record(hidden_cards(dealer->cards, upcard), &PrefixEntry::ties);
            }
        }
        for (auto player = group_begin; player != group_end; ++player) {
            if (!contains(player->cards, upcard)) {
                emit(*player);
            }
        }
        // Once the sweep passes this rank, these ties become player wins.
        for (auto dealer = group_begin; dealer != group_end; ++dealer) {
            if (contains(dealer->cards, upcard)) {
                prefixes.advance(hidden_cards(dealer->cards, upcard));
            }
        }
        group_begin = group_end;
    }
}

} // namespace

std::uint64_t DealerCounts::total() const noexcept
{
    return unqualified + wins + ties + losses;
}

DealerCounts count_dealer_reference(const VisibleState& visible, std::span<const Card> deck)
{
    const auto full_deck = normalized_deck(deck);
    require_visible_cards(full_deck, visible);
    const auto player = visible.player();
    const auto upcard = visible.dealer_upcard();
    const auto score = evaluate_five(player);
    std::vector<Card> available;
    for (const Card card : full_deck) {
        if (card != upcard && !contains(player, card)) {
            available.push_back(card);
        }
    }

    DealerCounts counts;
    for_each_hand<4>(available, [&](const FourCards& hidden) {
        const auto dealer = dealer_score(upcard, hidden);
        if (!dealer_qualifies(dealer)) {
            ++counts.unqualified;
        } else if (score > dealer) {
            ++counts.wins;
        } else if (score == dealer) {
            ++counts.ties;
        } else {
            ++counts.losses;
        }
    });
    return counts;
}

void visit_exact_states(const std::function<void(const ExactState&)>& visitor,
                        std::span<const Card> deck)
{
    if (!visitor) {
        throw std::invalid_argument("an exact-state visitor is required");
    }
    const auto sorted = normalized_deck(deck);
    const auto hands = sorted_hands(sorted);
    const auto completions = binomials[sorted.size() - 6][4];
    if (sorted.size() == Card::deck_size) {
        for (unsigned rank = 0; rank < 13; ++rank) {
            sweep_upcard(hands, Card{rank}, completions, 4, visitor);
        }
    } else {
        for (const Card upcard : sorted) {
            sweep_upcard(hands, upcard, completions, 1, visitor);
        }
    }
}

} // namespace caribbean_stud_poker
