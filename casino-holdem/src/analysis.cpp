#include "casino_holdem/analysis.hpp"

#include <atomic>
#include <bit>
#include <chrono>
#include <exception>
#include <mutex>
#include <numeric>
#include <thread>

namespace casino_holdem {
namespace {

constexpr auto fold_index = 1U;
constexpr auto payoff_index = [] {
    std::array<unsigned, returns.back() - returns.front() + 1> result{};
    result.fill(static_cast<unsigned>(returns.size()));
    for (unsigned i = 0; i < returns.size(); ++i) {
        result[static_cast<std::size_t>(returns[i] - returns.front())] = i;
    }
    return result;
}();

constexpr unsigned outcome_index(Outcome outcome) { return static_cast<unsigned>(outcome); }

const auto pay_bins = [] {
    std::array<std::array<unsigned, 10>, 2> bins{};
    for (unsigned rank = 0; rank < category_names.size(); ++rank) {
        const auto odds = ante_odds(rank << 20);
        for (unsigned qualifying = 0; qualifying < bins.size(); ++qualifying) {
            const auto bin = std::ranges::find(returns, odds + 2 * static_cast<int>(qualifying));
            if (bin == returns.end()) {
                throw std::logic_error("ante paytable has no histogram bin");
            }
            bins[qualifying][rank] = static_cast<unsigned>(bin - returns.begin());
        }
    }
    return bins;
}();
const auto& ante_bins = pay_bins[0];
const auto& win_bins = pay_bins[1];

std::vector<Card> without(std::span<const Card> deck, std::span<const Card> excluded) {
    const auto full = standard_deck();
    if (deck.empty()) {
        deck = full;
    }
    require_distinct(deck);
    if (deck.size() < 9 || deck.size() > deck_size) {
        throw std::invalid_argument("exact deck must contain 9 to 52 cards");
    }
    for (const Card card : excluded) {
        if (std::ranges::find(deck, card) == deck.end()) {
            throw std::invalid_argument("visible card missing from exact deck");
        }
    }
    std::vector<Card> result;
    for (const Card card : deck) {
        if (std::ranges::find(excluded, card) == excluded.end()) {
            result.push_back(card);
        }
    }
    std::ranges::sort(result);
    return result;
}

struct RankedPair {
    Score score;
    unsigned index;
    unsigned first;
    unsigned second;
};

void sort_pairs(std::vector<RankedPair>& rows, std::vector<RankedPair>& scratch, bool baseline) {
    if (baseline) {
        std::ranges::sort(rows, {}, &RankedPair::score);
        return;
    }
    scratch.resize(rows.size());
    // Least-significant-byte-first radix sort on the 24-bit score.
    for (unsigned shift : {0U, 8U, 16U}) {
        std::array<unsigned, 256> offsets{};
        for (const auto& pair : rows) {
            ++offsets[(pair.score >> shift) & 255U];
        }
        unsigned next = 0;
        for (auto& offset : offsets) {
            const auto count = offset;
            offset = next;
            next += count;
        }
        for (const auto& pair : rows) {
            scratch[offsets[(pair.score >> shift) & 255U]++] = pair;
        }
        rows.swap(scratch);
    }
}

struct Membership {
    unsigned total{};
    std::array<unsigned, deck_size> card{};
    void add(const RankedPair& pair) {
        ++total;
        ++card[pair.first];
        ++card[pair.second];
    }
    [[nodiscard]] unsigned disjoint(const RankedPair& pair, bool includes_pair) const {
        return total + unsigned{includes_pair} - card[pair.first] - card[pair.second];
    }
};

void count_board(std::vector<RankedPair>& rows, unsigned legal_pairs,
                 std::array<Totals, pair_count>& results) {
    Membership unqualified, weaker;
    std::size_t next = 0;
    while (next < rows.size() && !qualifies(rows[next].score)) {
        unqualified.add(rows[next++]);
    }
    const auto add = [&](const RankedPair& row, unsigned nq, unsigned win, unsigned tie) {
        auto& dst = results[row.index];
        const auto rank = static_cast<std::size_t>(category(row.score));
        const auto lose = legal_pairs - nq - win - tie;
        dst.payoff[ante_bins[rank]] += nq;
        dst.payoff[win_bins[rank]] += win;
        dst.payoff[0] += lose;
        dst.payoff[2] += tie;
        dst.outcome[1] += nq;
        dst.outcome[2] += win;
        dst.outcome[3] += lose;
        dst.outcome[4] += tie;
        dst.unqualified_net += std::int64_t{nq} * returns[ante_bins[rank]];
        dst.win_net += std::int64_t{win} * returns[win_bins[rank]];
    };
    for (std::size_t i = 0; i < next; ++i) {
        add(rows[i], unqualified.disjoint(rows[i], true), 0, 0);
    }
    while (next < rows.size()) {
        const auto start = next;
        const auto rank = rows[start].score;
        Membership equal;
        do {
            equal.add(rows[next++]);
        } while (next < rows.size() && rows[next].score == rank);
        for (std::size_t i = start; i < next; ++i) {
            const auto& row = rows[i];
            add(row, unqualified.disjoint(row, false), weaker.disjoint(row, false),
                equal.disjoint(row, true));
        }
        weaker.total += equal.total;
        if (equal.total < 26) {
            for (std::size_t i = start; i < next; ++i) {
                ++weaker.card[rows[i].first];
                ++weaker.card[rows[i].second];
            }
        } else {
            for (unsigned card = 0; card < deck_size; ++card) {
                weaker.card[card] += equal.card[card];
            }
        }
    }
}

using SuitMap = std::array<unsigned, 4>;
template <std::size_t N> Cards<N> transform(const Cards<N>& cards, const SuitMap& permutation) {
    auto result = cards;
    for (auto& card : result) {
        card = Card{permutation[card.suit()] * 13 + card.rank() - 2};
    }
    std::ranges::sort(result);
    return result;
}

struct Orbit {
    Flop representative;
    std::vector<SuitMap> images;
};

std::vector<Orbit> flop_orbits() {
    std::array<bool, flop_count> seen{};
    std::vector<Orbit> result;
    for (unsigned c = 2; c < deck_size; ++c) {
        for (unsigned b = 1; b < c; ++b) {
            for (unsigned a = 0; a < b; ++a) {
                const Flop flop{Card{a}, Card{b}, Card{c}};
                if (seen[flop_index(flop)]) {
                    continue;
                }
                Orbit orbit{flop, {}};
                SuitMap permutation{0, 1, 2, 3};
                do {
                    const auto index = flop_index(transform(flop, permutation));
                    if (!seen[index]) {
                        seen[index] = true;
                        orbit.images.push_back(permutation);
                    }
                } while (std::ranges::next_permutation(permutation).found);
                result.push_back(std::move(orbit));
            }
        }
    }
    if (result.size() != 1'755 || !std::ranges::all_of(seen, [](bool value) { return value; })) {
        throw std::logic_error("incomplete flop suit orbits");
    }
    return result;
}

struct Partial {
    std::array<Totals, policy_names.size()> totals;
    std::array<std::uint64_t, policy_names.size()> disagreement{};
    std::array<Totals, hole_classes> hole;
    std::array<std::uint64_t, hole_classes> exact_plays{};
    std::array<GroupTotals, hole_classes> by_hole{};
    std::array<GroupTotals, texture_names.size()> by_texture{};
    std::uint64_t ties{};
};

void aggregate(Partial& dst, PolicyTable& table, const Orbit& orbit, bool baseline) {
    const auto decisions = count_flop(orbit.representative, {}, baseline);
    const auto weight = static_cast<unsigned>(orbit.images.size());
    const auto& flop = orbit.representative;
    const auto [a, b, c] = flop;
    const bool paired = a.rank() == b.rank() || a.rank() == c.rank() || b.rank() == c.rank();
    const unsigned suit_split = (a.suit() == b.suit() && a.suit() == c.suit()) ? 2U
        : ((a.suit() == b.suit() || a.suit() == c.suit() || b.suit() == c.suit()) ? 1U : 0U);
    for (const auto& row : decisions) {
        const bool play = optimal_play(row.play);
        const bool simple = simple_play(Visible{row.player, orbit.representative});
        const auto type = hole_class(row.player);
        const auto n = weight * completions;
        const auto play_net = row.play.net();
        const GroupTotals summary{n, play ? n : 0U,
            play ? play_net * weight : -static_cast<std::int64_t>(n)};
        dst.by_hole[type].add(summary);
        dst.by_texture[(paired ? 3U : 0U) + suit_split].add(summary);
        dst.hole[type].add(row.play, weight);
        dst.ties += play_net == -static_cast<std::int64_t>(completions) ? weight : 0U;
        dst.exact_plays[type] += play ? weight : 0U;
        dst.disagreement[2] += play != simple ? weight : 0U;
        dst.disagreement[3] += play ? 0U : weight;
        dst.disagreement[4] += play ? weight : 0U;
        if (play) {
            dst.totals[0].add(row.play, weight);
            for (const auto& suit_map : orbit.images) {
                table.set_flop(Visible{transform(row.player, suit_map),
                                       transform(orbit.representative, suit_map)});
            }
        } else {
            dst.totals[0].fold(n);
        }
        if (simple) {
            dst.totals[2].add(row.play, weight);
        } else {
            dst.totals[2].fold(n);
        }
        dst.totals[3].add(row.play, weight);
        dst.totals[4].fold(n);
    }
}

} // namespace

std::array<Card, deck_size> standard_deck() {
    std::array<Card, deck_size> deck{};
    for (unsigned i = 0; i < deck_size; ++i) {
        deck[i] = Card{i};
    }
    return deck;
}

unsigned hole_class(Hole hole) {
    const auto a = hole[0].rank() - 2;
    const auto b = hole[1].rank() - 2;
    if (hole[0].suit() == hole[1].suit()) {
        return 13 * std::min(a, b) + std::max(a, b);
    }
    return 13 * std::max(a, b) + std::min(a, b);
}

std::string hole_name(unsigned type) {
    constexpr std::string_view ranks = "23456789TJQKA";
    const auto a = type / 13;
    const auto b = type % 13;
    std::string result{ranks.at(std::max(a, b)), ranks.at(std::min(a, b))};
    if (a != b) {
        result += a < b ? 's' : 'o';
    }
    return result;
}

void GroupTotals::add(const GroupTotals& row) {
    rounds += row.rounds;
    played += row.played;
    net += row.net;
}

bool simple_play(const Visible& visible) {
    const auto& h = visible.player();
    const auto& f = visible.flop();
    const Cards<5> cards{h[0], h[1], f[0], f[1], f[2]};
    const auto masks = detail::suit_masks(cards);
    if (category(detail::rank_masks(masks)) >= Category::pair) {
        return true;
    }
    unsigned ranks = 0;
    for (const auto mask : masks) {
        if (std::popcount(mask) >= 4) {
            return true;
        }
        ranks |= mask;
    }
    if (std::popcount(ranks & 0x100fU) >= 4) {
        return true;
    }
    for (unsigned run = 31; run < (1U << 13); run <<= 1) {
        if (std::popcount(ranks & run) >= 4) {
            return true;
        }
    }
    return false;
}

void Totals::observe(Settlement row) {
    const auto net = row.net();
    if (net < returns.front() || net > returns.back()) {
        throw std::logic_error("unrecognized settlement return");
    }
    const auto bin = payoff_index[static_cast<std::size_t>(net - returns.front())];
    if (bin == payoff.size()) {
        throw std::logic_error("unrecognized settlement return");
    }
    ++payoff[bin];
    ++outcome[outcome_index(row.outcome)];
    if (row.outcome == Outcome::dealer_unqualified) {
        unqualified_net += row.net();
    }
    if (row.outcome == Outcome::win) {
        win_net += row.net();
    }
}
void Totals::add(const Totals& other, unsigned multiplicity) {
    for (std::size_t i = 0; i < payoff.size(); ++i) {
        payoff[i] += multiplicity * other.payoff[i];
    }
    for (std::size_t i = 0; i < outcome.size(); ++i) {
        outcome[i] += multiplicity * other.outcome[i];
    }
    unqualified_net += multiplicity * other.unqualified_net;
    win_net += multiplicity * other.win_net;
}
void Totals::fold(std::uint64_t count) {
    payoff[fold_index] += count;
    outcome[0] += count;
}
std::uint64_t Totals::rounds() const {
    return std::accumulate(outcome.begin(), outcome.end(), std::uint64_t{0});
}
std::int64_t Totals::net() const {
    std::int64_t result = 0;
    for (std::size_t i = 0; i < payoff.size(); ++i) {
        result += returns[i] * static_cast<std::int64_t>(payoff[i]);
    }
    return result;
}
std::uint64_t Totals::stake() const { return 3 * rounds() - 2 * outcome[0]; }

bool optimal_play(const Totals& play) {
    return play.net() > -static_cast<std::int64_t>(play.rounds());
}

Totals solve(const Visible& visible, std::span<const Card> deck) {
    const auto& h = visible.player();
    const auto& f = visible.flop();
    const Cards<5> excluded{h[0], h[1], f[0], f[1], f[2]};
    const auto rest = without(deck, excluded);
    const auto flop_masks = detail::suit_masks(f);
    Totals result;
    for (std::size_t x = 0; x < rest.size(); ++x) {
        for (std::size_t y = x + 1; y < rest.size(); ++y) {
            auto board = flop_masks;
            detail::add_card(board, rest[x]);
            detail::add_card(board, rest[y]);
            const auto score = detail::rank_pair(board, h[0], h[1]);
            for (std::size_t a = 0; a < rest.size(); ++a) {
                if (a == x || a == y) {
                    continue;
                }
                for (std::size_t b = a + 1; b < rest.size(); ++b) {
                    if (b != x && b != y) {
                        result.observe(settle_scores(score, detail::rank_pair(board, rest[a], rest[b]), true));
                    }
                }
            }
        }
    }
    return result;
}

std::vector<Decision> count_flop(Flop flop, std::span<const Card> deck, bool baseline,
                                 FlopTiming* timing) {
    using Clock = std::chrono::steady_clock;
    const auto stamp = [&] { return timing ? Clock::now() : Clock::time_point{}; };
    const auto record = [&](double FlopTiming::* field, Clock::time_point start, Clock::time_point end) {
        if (timing) {
            timing->*field += std::chrono::duration<double>(end - start).count();
        }
    };
    require_distinct(flop);
    const auto rest = without(deck, flop);
    const auto seed = detail::suit_masks(flop);
    const auto remaining = static_cast<unsigned>(rest.size());
    const auto legal_pairs = choose(remaining - 4, 2);
    std::array<Totals, pair_count> results{};
    std::vector<RankedPair> rows, scratch;
    rows.reserve(choose(remaining - 2, 2));
    for (unsigned x = 0; x < remaining; ++x) {
        for (unsigned y = x + 1; y < remaining; ++y) {
            const auto start = stamp();
            auto board = seed;
            detail::add_card(board, rest[x]);
            detail::add_card(board, rest[y]);
            rows.clear();
            for (unsigned a = 0; a < remaining; ++a) {
                if (a == x || a == y) {
                    continue;
                }
                for (unsigned b = a + 1; b < remaining; ++b) {
                    if (b != x && b != y) {
                        rows.push_back({detail::rank_pair(board, rest[a], rest[b]),
                                        pair_index({rest[a], rest[b]}), rest[a].id(), rest[b].id()});
                    }
                }
            }
            const auto scored = stamp();
            sort_pairs(rows, scratch, baseline);
            const auto sorted = stamp();
            count_board(rows, legal_pairs, results);
            record(&FlopTiming::score_seconds, start, scored);
            record(&FlopTiming::sort_seconds, scored, sorted);
            record(&FlopTiming::count_seconds, sorted, stamp());
        }
    }
    std::vector<Decision> decisions;
    decisions.reserve(choose(remaining, 2));
    const auto expected = std::uint64_t{choose(remaining - 2, 2)} * legal_pairs;
    for (unsigned a = 0; a < remaining; ++a) {
        for (unsigned b = a + 1; b < remaining; ++b) {
            const Hole hole{rest[a], rest[b]};
            const auto& totals = results[pair_index(hole)];
            if (totals.rounds() != expected ||
                std::accumulate(totals.payoff.begin(), totals.payoff.end(), std::uint64_t{0}) != expected) {
                throw std::logic_error("conditional counts did not reconcile");
            }
            decisions.push_back({hole, totals});
        }
    }
    return decisions;
}

ExactResult exact(unsigned workers, bool baseline) {
    if (workers == 0 || workers > 64) {
        throw std::invalid_argument("exact workers must be in [1, 64]");
    }
    const auto orbits = flop_orbits();
    ExactResult result;
    std::vector<Partial> partials(workers);
    std::atomic_size_t next = 0;
    std::exception_ptr failure;
    std::mutex mutex;
    const auto run = [&](Partial& partial) {
        try {
            for (auto i = next.fetch_add(1); i < orbits.size(); i = next.fetch_add(1)) {
                aggregate(partial, result.table, orbits[i], baseline);
            }
        } catch (...) {
            std::scoped_lock lock(mutex);
            failure = std::current_exception();
            next.store(orbits.size());
        }
    };
    {
        std::vector<std::jthread> threads;
        for (auto& partial : partials) {
            threads.emplace_back(run, std::ref(partial));
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
    Partial merged;
    for (const auto& partial : partials) {
        for (std::size_t i = 0; i < result.totals.size(); ++i) {
            result.totals[i].add(partial.totals[i]);
            result.disagreement[i] += partial.disagreement[i];
        }
        for (unsigned i = 0; i < hole_classes; ++i) {
            merged.hole[i].add(partial.hole[i]);
            merged.exact_plays[i] += partial.exact_plays[i];
            result.by_hole[i].add(partial.by_hole[i]);
        }
        for (std::size_t i = 0; i < texture_names.size(); ++i) {
            result.by_texture[i].add(partial.by_texture[i]);
        }
        result.tied_states += partial.ties;
    }
    for (unsigned type = 0; type < hole_classes; ++type) {
        const auto& row = merged.hole[type];
        const auto states = row.rounds() / completions;
        const auto hole_count = states / 19'600;
        if (row.rounds() % completions || states % 19'600) {
            throw std::logic_error("hole-only states did not reconcile");
        }
        if (optimal_play(row)) {
            result.table.set_hole(type);
            result.totals[1].add(row);
            result.disagreement[1] += states - merged.exact_plays[type];
        } else {
            result.totals[1].fold(row.rounds());
            result.disagreement[1] += merged.exact_plays[type];
        }
        if (row.net() == -static_cast<std::int64_t>(row.rounds())) {
            result.tied_holes += hole_count;
        }
    }
    for (const auto& policy : result.totals) {
        if (policy.rounds() != full_deals || policy.net() > result.totals.front().net()) {
            throw std::logic_error("exact policy totals failed validation");
        }
    }
    return result;
}

std::array<std::uint64_t, category_names.size()> hand_frequencies() {
    std::array<std::uint64_t, category_names.size()> counts{};
    const auto deck = standard_deck();
    const auto visit = [&](auto&& self, detail::SuitMasks masks, unsigned first, unsigned left) -> void {
        if (left == 0) {
            ++counts[static_cast<unsigned>(category(detail::rank_masks(masks)))];
            return;
        }
        for (unsigned i = first; i <= deck_size - left; ++i) {
            auto next = masks;
            detail::add_card(next, deck[i]);
            self(self, next, i + 1, left - 1);
        }
    };
    visit(visit, {}, 0, 7);
    return counts;
}

} // namespace casino_holdem
