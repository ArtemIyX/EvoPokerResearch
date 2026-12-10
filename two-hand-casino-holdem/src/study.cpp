#include "two_hand/study.hpp"

#include <tuple>

namespace two_hand {
namespace {

using casino_holdem::require_distinct;
using casino_holdem::detail::add_card;
using casino_holdem::detail::rank_pair;
using casino_holdem::detail::suit_masks;
using casino_holdem::qualifies;
using casino_holdem::settle_scores;
using casino_holdem::standard_deck;

constexpr unsigned outcomes_index(Outcome outcome) {
    return static_cast<unsigned>(outcome);
}

template <std::size_t N> Cards<N> draw(std::mt19937_64& rng) {
    auto deck = standard_deck();
    Cards<N> selected;
    for (std::size_t i = 0; i < N; ++i) {
        const auto choice = i + bounded(rng, deck.size() - i);
        std::swap(deck[i], deck[choice]);
        selected[i] = deck[i];
    }
    return selected;
}

std::vector<Card> remaining(std::span<const Card> deck, std::span<const Card> blocked,
                            std::size_t minimum_deck) {
    const auto full = standard_deck();
    if (deck.empty()) {
        deck = full;
    }
    require_distinct(deck);
    if (deck.size() < minimum_deck) {
        throw std::invalid_argument("deck too small for this analysis");
    }
    for (const auto card : blocked) {
        if (std::ranges::find(deck, card) == deck.end()) {
            throw std::invalid_argument("known cards must all appear in the deck");
        }
    }
    std::vector<Card> result;
    for (const auto card : deck) {
        if (std::ranges::find(blocked, card) == blocked.end()) {
            result.push_back(card);
        }
    }
    return result;
}

template <typename Visitor> void pairs(std::span<const Card> cards, Visitor&& visitor) {
    for (std::size_t a = 0; a < cards.size(); ++a) {
        for (std::size_t b = a + 1; b < cards.size(); ++b) {
            visitor(cards[a], cards[b]);
        }
    }
}

using Boundaries = std::array<Score, 5>;
Boundaries boundaries(Score a, Score b) {
    const auto low = std::min(a, b);
    const auto high = std::max(a, b);
    constexpr Score qualifying_minimum = (1U << 20) | (4U << 16);
    return {qualifying_minimum, std::max(qualifying_minimum, low),
            std::max(qualifying_minimum, low + 1), std::max({qualifying_minimum, low + 1, high}),
            std::max(qualifying_minimum, high + 1)};
}

void accumulate_ranges(Conditional& out, Score a, Score b, const Boundaries& edges,
                       const std::array<unsigned, 6>& counts) {
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (counts[i] != 0) {
            const Score representative = i == 0 ? 0 : edges[i - 1];
            out.add(settle_scores(a, representative, true), settle_scores(b, representative, true), counts[i]);
        }
    }
}

} // namespace

State::State(Hole first, Hole second, Flop board) : players_{first, second}, flop_(board) {
    require_distinct(first, second, board);
    std::ranges::sort(players_[0]);
    std::ranges::sort(players_[1]);
    std::ranges::sort(flop_);
}
Deal::Deal(State state, Hole dealer, Hole runout)
    : state_(state), dealer_(dealer), runout_(runout) {
    require_distinct(state_.players()[0], state_.players()[1], state_.flop(), dealer_, runout_);
}
DecisionView Deal::view(Antes antes, unsigned visible_mask) const {
    if (visible_mask > 3 || (antes[0] == 0 && antes[1] == 0) ||
        (antes[0] != 0 && !(visible_mask & 1)) || (antes[1] != 0 && !(visible_mask & 2))) {
        throw std::invalid_argument("active position must be visible");
    }
    return {{{(visible_mask & 1) ? std::optional{state_.players()[0]} : std::nullopt,
              (visible_mask & 2) ? std::optional{state_.players()[1]} : std::nullopt}}, state_.flop(), antes};
}
std::array<Score, 3> Deal::scores() const {
    auto board = suit_masks(state_.flop());
    add_card(board, runout_[0]);
    add_card(board, runout_[1]);
    const auto& [a, b] = state_.players();
    return {rank_pair(board, a[0], a[1]), rank_pair(board, b[0], b[1]),
            rank_pair(board, dealer_[0], dealer_[1])};
}

Result settle(std::array<Score, 3> scores, Antes antes, Plays play) {
    if (play > 3 || (antes[0] == 0 && antes[1] == 0) ||
        (antes[0] == 0 && (play & 1)) || (antes[1] == 0 && (play & 2)) ||
        antes[0] > 2 || antes[1] > 2) {
        throw std::invalid_argument("invalid active position, Ante or action");
    }
    Result result;
    for (unsigned i = 0; i < 2; ++i) {
        if (antes[i] != 0) {
            const bool call = (play & (1U << i)) != 0;
            const auto wager = settle_scores(scores[i], scores[2], call);
            result.hands[i] = wager;
            result.net[i] = wager.net() * static_cast<int>(antes[i]);
            result.stake += antes[i] * (call ? 3U : 1U);
        }
    }
    return result;
}

State canonical(const State& state) {
    std::array<unsigned, 4> suits{0, 1, 2, 3};
    auto best_a = state.players()[0];
    auto best_b = state.players()[1];
    auto best_flop = state.flop();
    do {
        const auto rename = [&](auto cards) {
            for (auto& card : cards) {
                card = Card{suits[card.suit()] * 13 + card.rank() - 2};
            }
            std::ranges::sort(cards);
            return cards;
        };
        auto a = rename(state.players()[0]);
        auto b = rename(state.players()[1]);
        auto f = rename(state.flop());
        if (std::tie(a, b, f) < std::tie(best_a, best_b, best_flop)) {
            best_a = a;
            best_b = b;
            best_flop = f;
        }
    } while (std::ranges::next_permutation(suits).found);
    return State{best_a, best_b, best_flop};
}

std::uint64_t bounded(std::mt19937_64& rng, std::uint64_t bound) {
    const auto reject = (std::uint64_t{0} - bound) % bound;
    auto word = rng();
    while (word < reject) {
        word = rng();
    }
    return word % bound;
}
Deal sample_deal(std::mt19937_64& rng) {
    const auto c = draw<11>(rng);
    return Deal{{{c[0], c[1]}, {c[2], c[3]}, {c[4], c[5], c[6]}}, {c[7], c[8]}, {c[9], c[10]}};
}
State sample_state(std::mt19937_64& rng) {
    const auto c = draw<7>(rng);
    return State{{c[0], c[1]}, {c[2], c[3]}, {c[4], c[5], c[6]}};
}

std::size_t bin(int net) {
    constexpr auto table = [] {
        std::array<std::size_t, 106> out{};
        out.fill(bins);
        for (std::size_t i = 0; i < bins; ++i) {
            out[static_cast<std::size_t>(payoffs[i] + 3)] = i;
        }
        return out;
    }();
    const auto offset = net + 3;
    if (offset < 0 || offset >= static_cast<int>(table.size()) ||
        table[static_cast<std::size_t>(offset)] == bins) {
        throw std::invalid_argument("unknown main-game net payoff");
    }
    return table[static_cast<std::size_t>(offset)];
}

void Conditional::add(Settlement a, Settlement b, std::uint64_t weight) {
    joint[bin(a.net())][bin(b.net())] += weight;
    outcomes[0][outcomes_index(a.outcome)] += weight;
    outcomes[1][outcomes_index(b.outcome)] += weight;
    count += weight;
}
std::array<std::int64_t, 2> Conditional::play_net() const {
    std::array<std::int64_t, 2> out{};
    for (std::size_t a = 0; a < bins; ++a) {
        for (std::size_t b = 0; b < bins; ++b) {
            const auto weight = static_cast<std::int64_t>(joint[a][b]);
            out[0] += payoffs[a] * weight;
            out[1] += payoffs[b] * weight;
        }
    }
    return out;
}
std::int64_t Conditional::net(Plays play, Antes antes) const {
    const auto n = static_cast<std::int64_t>(count);
    const auto expected = play_net();
    return antes[0] * ((play & 1) ? expected[0] : -n) +
           antes[1] * ((play & 2) ? expected[1] : -n);
}
Joint Conditional::with_folds(Plays play) const {
    Joint result{};
    for (std::size_t a = 0; a < bins; ++a) {
        for (std::size_t b = 0; b < bins; ++b) {
            result[(play & 1) ? a : 1][(play & 2) ? b : 1] += joint[a][b];
        }
    }
    return result;
}
Plays Conditional::optimal(Antes antes, unsigned bankroll) const {
    if (antes[0] > 2 || antes[1] > 2 || !(antes[0] || antes[1]) || bankroll < antes[0] + antes[1]) {
        throw std::invalid_argument("insufficient funds or invalid Ante");
    }
    const auto expected = play_net();
    const auto n = static_cast<std::int64_t>(count);
    Plays best = 0;
    std::int64_t best_gain = 0;
    for (Plays candidate = 1; candidate <= 3; ++candidate) {
        if (((candidate & 1) && antes[0] == 0) || ((candidate & 2) && antes[1] == 0)) {
            continue;
        }
        const unsigned a = (candidate & 1) ? antes[0] : 0;
        const unsigned b = (candidate & 2) ? antes[1] : 0;
        if (antes[0] + antes[1] + 2 * (a + b) > bankroll) {
            continue;
        }
        const auto gain = a * (expected[0] + n) + b * (expected[1] + n);
        if (gain > best_gain) {
            best = candidate;
            best_gain = gain;
        }
    }
    return best;
}

Conditional solve(const State& state, std::span<const Card> deck, bool baseline) {
    const auto& [a, b] = state.players();
    const auto& f = state.flop();
    const Cards<7> blocked{a[0], a[1], b[0], b[1], f[0], f[1], f[2]};
    const auto cards = remaining(deck, blocked, 11);
    const auto flop = suit_masks(f);
    Conditional out;
    for (std::size_t x = 0; x < cards.size(); ++x) {
        for (std::size_t y = x + 1; y < cards.size(); ++y) {
            auto board = flop;
            add_card(board, cards[x]);
            add_card(board, cards[y]);
            const auto ra = rank_pair(board, a[0], a[1]);
            const auto rb = rank_pair(board, b[0], b[1]);
            const auto edges = boundaries(ra, rb);
            std::array<unsigned, 6> counts{};
            for (std::size_t d1 = 0; d1 < cards.size(); ++d1) {
                if (d1 == x || d1 == y) {
                    continue;
                }
                for (std::size_t d2 = d1 + 1; d2 < cards.size(); ++d2) {
                    if (d2 == x || d2 == y) {
                        continue;
                    }
                    const auto dealer = rank_pair(board, cards[d1], cards[d2]);
                    if (baseline) {
                        out.add(settle_scores(ra, dealer, true), settle_scores(rb, dealer, true));
                    } else {
                        const auto i = static_cast<unsigned>(dealer >= edges[0]) +
                            static_cast<unsigned>(dealer >= edges[1]) + static_cast<unsigned>(dealer >= edges[2]) +
                            static_cast<unsigned>(dealer >= edges[3]) + static_cast<unsigned>(dealer >= edges[4]);
                        ++counts[i];
                    }
                }
            }
            if (!baseline) {
                accumulate_ranges(out, ra, rb, edges, counts);
            }
        }
    }
    return out;
}

BoardPrefix::BoardPrefix(Board board, std::span<const Card> deck) : board_(board) {
    require_distinct(board);
    std::ranges::sort(board_);
    available_ = remaining(deck, board_, 11);
    for (auto card : available_) {
        mask_ |= std::uint64_t{1} << card.id();
    }
    const auto masks = suit_masks(board_);
    struct Row { Score score; Hole hole; };
    std::vector<Row> rows;
    pairs(available_, [&](Card x, Card y) {
        const auto score = rank_pair(masks, x, y);
        const Hole hole{std::min(x, y), std::max(x, y)};
        pair_scores_[casino_holdem::pair_index(hole)] = score;
        rows.push_back({score, hole});
    });
    std::ranges::sort(rows, {}, &Row::score);
    scores_.reserve(rows.size());
    for (const auto& row : rows) {
        scores_.push_back(row.score);
        for (auto card : row.hole) {
            member_scores_[card.id()].push_back(row.score);
        }
    }
}

Conditional BoardPrefix::count(const State& state) const {
    if (!std::ranges::includes(board_, state.flop())) {
        throw std::invalid_argument("final board does not contain flop");
    }
    const auto& [a, b] = state.players();
    const Cards<4> blocked{a[0], a[1], b[0], b[1]};
    for (const auto card : blocked) {
        if ((mask_ & (std::uint64_t{1} << card.id())) == 0) {
            throw std::invalid_argument("hole card missing from board's remaining deck");
        }
    }
    const auto score = [&](Card x, Card y) {
        return pair_scores_[casino_holdem::pair_index({std::min(x, y), std::max(x, y)})];
    };
    const auto ra = score(a[0], a[1]);
    const auto rb = score(b[0], b[1]);
    const auto edges = boundaries(ra, rb);
    const auto below = [](const auto& sorted, Score rank) {
        return static_cast<int>(std::ranges::lower_bound(sorted, rank) - sorted.begin());
    };
    const auto prefix = [&](Score threshold) {
        auto disjoint = below(scores_, threshold);
        for (auto card : blocked) {
            disjoint -= below(member_scores_[card.id()], threshold);
        }
        // A two-card dealer has at most two intersections with the blocked
        // four cards, so inclusion-exclusion stops at pairs.
        pairs(blocked, [&](Card x, Card y) { disjoint += score(x, y) < threshold; });
        return static_cast<unsigned>(disjoint);
    };
    std::array<unsigned, 6> counts{};
    unsigned previous = 0;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto next = i && edges[i] == edges[i - 1] ? previous : prefix(edges[i]);
        counts[i] = next - previous;
        previous = next;
    }
    counts.back() = casino_holdem::choose(static_cast<unsigned>(available_.size()) - 4, 2) - previous;
    Conditional out;
    accumulate_ranges(out, ra, rb, edges, counts);
    return out;
}

Conditional prefix_board(const Board& board, const State& state, std::span<const Card> deck) {
    return BoardPrefix(board, deck).count(state);
}

} // namespace two_hand
