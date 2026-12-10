#include "ultimate_texas_holdem/flop.hpp"

#include "casino_holdem/analysis.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <stdexcept>

namespace ultimate_texas_holdem {
namespace {

using casino_holdem::detail::add_card;
using casino_holdem::detail::rank_pair;
using casino_holdem::detail::suit_masks;

constexpr std::array plays{Action::play_1x, Action::play_2x, Action::play_3x, Action::play_4x};
constexpr auto categories = casino_holdem::category_names.size();

std::vector<Card> validated_deck(std::span<const Card> deck, Flop flop) {
    const auto standard = casino_holdem::standard_deck();
    if (deck.empty()) {
        deck = standard;
    }
    casino_holdem::require_distinct(flop);
    casino_holdem::require_distinct(deck);
    if (deck.size() < 9 || !std::ranges::all_of(flop, [&](Card card) {
            return std::ranges::find(deck, card) != deck.end();
        })) {
        throw std::invalid_argument("flop requires a deck of at least nine cards containing the flop");
    }
    std::vector<Card> sorted(deck.begin(), deck.end());
    std::ranges::sort(sorted);
    return sorted;
}

template <typename Visible>
std::vector<Card> without(const std::vector<Card>& deck, const Visible& visible) {
    std::vector<Card> result;
    result.reserve(deck.size() - visible.size());
    std::ranges::copy_if(deck, std::back_inserter(result), [&](Card card) {
        return std::ranges::find(visible, card) == visible.end();
    });
    return result;
}

void add_totals(RiverActionTotals& into, const RiverActionTotals& from) {
    into.net += from.net;
    into.stake += from.stake;
    for (std::size_t outcome = 0; outcome < into.outcomes.size(); ++outcome) {
        into.outcomes[outcome] += from.outcomes[outcome];
        into.qualified_outcomes[outcome] += from.qualified_outcomes[outcome];
    }
    for (const auto& [payoff, count] : from.payoffs) {
        into.payoffs[payoff] += count;
    }
}

using DealerCounts = std::array<unsigned, 2>; // Unqualified, qualified.

struct Showdowns {
    std::array<DealerCounts, categories> wins{};
    DealerCounts losses{}, ties{}, folds{};

    void observe(std::size_t category, DealerCounts won, DealerCounts lost, DealerCounts tied) {
        for (std::size_t q = 0; q < 2; ++q) {
            wins[category][q] += won[q];
            losses[q] += lost[q];
            ties[q] += tied[q];
        }
    }
};

struct CandidateCounts {
    Showdowns committed;
    Showdowns check;
};

// Only rank order and category can affect main-game settlement. These boundary
// scores supply those two properties to the shared settlement routine.
constexpr Score high = 0;
constexpr Score low_pair = static_cast<Score>(Category::pair) << 20;
constexpr std::array qualification_scores{high, low_pair};

Score winning_score(std::size_t category) {
    return (static_cast<Score>(category) << 20) + 1;
}

void observe(RiverActionTotals& totals, Settlement settlement, unsigned count) {
    if (count == 0) {
        return;
    }
    const auto outcome = static_cast<std::size_t>(settlement.outcome);
    const auto payoff = settlement.main_net();
    totals.net += payoff * static_cast<std::int64_t>(count);
    totals.stake += settlement.main_stake() * static_cast<std::uint64_t>(count);
    totals.outcomes[outcome] += count;
    if (settlement.dealer_qualified) {
        totals.qualified_outcomes[outcome] += count;
    }
    totals.payoffs[payoff] += count;
}

RiverActionTotals settle_counts(const Showdowns& groups, Action action) {
    RiverActionTotals result;
    for (std::size_t q = 0; q < 2; ++q) {
        const auto dealer = qualification_scores[q];
        observe(result, settle_scores(high, dealer, Action::fold), groups.folds[q]);
        observe(result, settle_scores(high, dealer + 1, action), groups.losses[q]);
        observe(result, settle_scores(dealer, dealer, action), groups.ties[q]);
        for (std::size_t category = 0; category < categories; ++category) {
            observe(result, settle_scores(winning_score(category), dealer, action), groups.wins[category][q]);
        }
    }
    return result;
}

struct PairIndices {
    std::uint8_t first;
    std::uint8_t second;
};

struct RankedPair {
    Score score;
    std::uint16_t index; // At most C(49, 2) - 1.
    PairIndices cards;
};

void sort_pairs(std::vector<RankedPair>& rows, std::vector<RankedPair>& scratch) {
    scratch.resize(rows.size());
    // Digit populations depend on scores, so collect them in one pass before permuting rows.
    std::array<std::array<unsigned, 256>, 3> digits{};
    for (const auto& row : rows) {
        ++digits[0][row.score & 255U];
        ++digits[1][(row.score >> 8) & 255U];
        ++digits[2][(row.score >> 16) & 255U];
    }
    for (unsigned shift : {0U, 8U, 16U}) {
        auto& offsets = digits[shift / 8];
        unsigned next = 0;
        for (auto& offset : offsets) {
            const auto count = offset;
            offset = next;
            next += count;
        }
        for (const auto& row : rows) {
            scratch[offsets[(row.score >> shift) & 255U]++] = row;
        }
        rows.swap(scratch);
    }
}

struct Membership {
    unsigned total{};
    std::array<unsigned, casino_holdem::deck_size> card{};

    void add(PairIndices pair) {
        ++total;
        ++card[pair.first];
        ++card[pair.second];
    }

    [[nodiscard]] unsigned disjoint(PairIndices pair, bool includes_pair) const {
        return total + unsigned{includes_pair} - card[pair.first] - card[pair.second];
    }
};

struct RiverPlayPayoffs {
    std::array<std::array<int, 2>, categories> win{};
    std::array<int, 2> loss{};

    RiverPlayPayoffs() {
        for (std::size_t q = 0; q < 2; ++q) {
            const auto dealer = qualification_scores[q];
            loss[q] = settle_scores(high, dealer + 1, Action::play_1x).main_net();
            for (std::size_t i = 0; i < categories; ++i) {
                win[i][q] = settle_scores(winning_score(i), dealer, Action::play_1x).main_net();
            }
        }
    }
};

void count_board(const std::vector<RankedPair>& rows, unsigned legal_pairs,
                 std::vector<CandidateCounts>& totals) {
    static const RiverPlayPayoffs payoffs;
    Membership unqualified;
    for (const auto& row : rows) {
        if (dealer_qualifies(row.score)) {
            break;
        }
        unqualified.add(row.cards);
    }
    Membership weaker;
    Membership equal;
    for (std::size_t start = 0; start < rows.size();) {
        const auto score = rows[start].score;
        const auto qualifies = dealer_qualifies(score);
        const auto category = static_cast<std::size_t>(casino_holdem::category(score));
        auto end = start;
        do {
            equal.add(rows[end++].cards);
        } while (end < rows.size() && rows[end].score == score);
        for (auto i = start; i < end; ++i) {
            const auto& row = rows[i];
            const unsigned nq = unqualified.disjoint(row.cards, !qualifies);
            const unsigned win = weaker.disjoint(row.cards, false);
            const unsigned tie = equal.disjoint(row.cards, true);
            const unsigned nq_win = qualifies ? nq : win;
            const unsigned nq_tie = qualifies ? 0 : tie;
            const unsigned nq_loss = nq - nq_win - nq_tie;
            const DealerCounts won{nq_win, win - nq_win};
            const DealerCounts tied{nq_tie, tie - nq_tie};
            const DealerCounts lost{nq_loss, legal_pairs - win - tie - nq_loss};

            auto& dst = totals[row.index];
            dst.committed.observe(category, won, lost, tied);
            // The higher EV is picked for the whole river information set.
            const int play_net = static_cast<int>(won[0]) * payoffs.win[category][0]
                               + static_cast<int>(won[1]) * payoffs.win[category][1]
                               + static_cast<int>(lost[0]) * payoffs.loss[0]
                               + static_cast<int>(lost[1]) * payoffs.loss[1];
            if (play_net > fold_net * static_cast<int>(legal_pairs)) {
                dst.check.observe(category, won, lost, tied);
            } else {
                dst.check.folds[0] += nq;
                dst.check.folds[1] += legal_pairs - nq;
            }
        }
        for (auto i = start; i < end; ++i) {
            const auto cards = rows[i].cards;
            weaker.add(cards);
            equal.card[cards.first] = 0;
            equal.card[cards.second] = 0;
        }
        equal.total = 0;
        start = end;
    }
}

} // namespace

std::vector<FlopDecision> count_flop(Flop flop, std::span<const Card> deck) {
    const auto rest = without(validated_deck(deck, flop), flop);
    const auto remaining = static_cast<unsigned>(rest.size());
    const auto legal_pairs = casino_holdem::choose(remaining - 4, 2);
    const auto completions = std::uint64_t{casino_holdem::choose(remaining - 2, 2)} * legal_pairs;
    std::array<unsigned, casino_holdem::deck_size> pair_offsets{};
    std::vector<PairIndices> pairs;
    pairs.reserve(casino_holdem::choose(remaining, 2));
    for (unsigned a = 0; a < remaining; ++a) {
        pair_offsets[a] = static_cast<unsigned>(pairs.size());
        for (auto b = a + 1; b < remaining; ++b) {
            pairs.push_back({static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b)});
        }
    }

    const auto flop_masks = suit_masks(flop);
    std::vector<CandidateCounts> totals(pairs.size());
    std::vector<RankedPair> rows, scratch;
    rows.reserve(casino_holdem::choose(remaining - 2, 2));
    scratch.reserve(rows.capacity());
    struct SuitRank {
        unsigned suit;
        unsigned rank_bit;
    };
    std::array<SuitRank, casino_holdem::deck_size> card_masks{};
    for (unsigned i = 0; i < remaining; ++i) {
        card_masks[i] = {rest[i].suit(), 1U << (rest[i].rank() - 2)};
    }
    std::array<unsigned, casino_holdem::deck_size> available{};
    for (const auto runout : pairs) {
        auto board = flop_masks;
        add_card(board, rest[runout.first]);
        add_card(board, rest[runout.second]);
        // Compact off-board indices once per runout. The hot pair loop needs no
        // exclusions and can reuse the rank masks containing the first card.
        unsigned available_count = 0;
        for (unsigned i = 0; i < remaining; ++i) {
            if (i != runout.first && i != runout.second) {
                available[available_count++] = i;
            }
        }
        rows.clear();
        for (unsigned a = 0; a + 1 < available_count; ++a) {
            const auto first = available[a];
            auto with_first = board;
            with_first[card_masks[first].suit] |= card_masks[first].rank_bit;
            for (auto b = a + 1; b < available_count; ++b) {
                const auto second = available[b];
                const auto index = pair_offsets[first] + second - first - 1;
                auto complete = with_first;
                complete[card_masks[second].suit] |= card_masks[second].rank_bit;
                rows.push_back({casino_holdem::detail::rank_masks(complete),
                                static_cast<std::uint16_t>(index),
                                {static_cast<std::uint8_t>(first), static_cast<std::uint8_t>(second)}});
            }
        }
        sort_pairs(rows, scratch);
        count_board(rows, legal_pairs, totals);
    }

    std::vector<FlopDecision> decisions;
    decisions.reserve(pairs.size());
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        const auto pair = pairs[i];
        const auto& counts = totals[i];
        decisions.push_back({{rest[pair.first], rest[pair.second]}, completions,
                             settle_counts(counts.check, plays[0]),
                             settle_counts(counts.committed, plays[1]),
                             settle_counts(counts.committed, plays[2]),
                             settle_counts(counts.committed, plays[3])});
    }
    return decisions;
}

FlopDecision solve_flop(const FlopView& view, std::span<const Card> deck) {
    const auto sorted = validated_deck(deck, view.flop());
    auto player = view.player();
    std::ranges::sort(player);
    if (!std::ranges::all_of(player, [&](Card card) { return std::ranges::binary_search(sorted, card); })) {
        throw std::invalid_argument("player card outside the flop deck");
    }
    const auto& flop = view.flop();
    const std::array known{player[0], player[1], flop[0], flop[1], flop[2]};
    const auto rest = without(sorted, known);
    FlopDecision result{};
    result.player = player;
    for (std::size_t x = 0; x + 1 < rest.size(); ++x) {
        for (auto y = x + 1; y < rest.size(); ++y) {
            const Board board{flop[0], flop[1], flop[2], rest[x], rest[y]};
            const auto river = solve_river(RiverView{player, board}, sorted);
            result.completions += river.dealer_pairs;
            add_totals(result.check, river.by_play[river.play() ? 1 : 0]);
            add_totals(result.play_2x, river.by_play[2]);
            add_totals(result.play_3x, river.by_play[3]);
            add_totals(result.play_4x, river.by_play[4]);
        }
    }
    return result;
}

} // namespace ultimate_texas_holdem
