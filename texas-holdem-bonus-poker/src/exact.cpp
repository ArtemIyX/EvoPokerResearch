#include "thbp/exact.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <mutex>
#include <numeric>
#include <thread>

namespace thbp {
namespace {

using casino_holdem::choose;
using casino_holdem::detail::add_card;
using casino_holdem::detail::rank_pair;
using casino_holdem::detail::suit_masks;

constexpr unsigned ranks_per_suit = 13;
constexpr unsigned cards_after_flop = 49;
constexpr unsigned dealer_pairs = 990;
constexpr auto flop_flag = std::uint64_t{1} << 63;
constexpr auto turn_flags = (std::uint64_t{1} << cards_after_flop) - 1;
constexpr std::array<unsigned, 4> identity{0, 1, 2, 3};
using Suits = decltype(identity)::value_type;
using SuitMap = std::array<Suits, 4>;

Card relabel(Card card, const SuitMap& map) {
    return Card{ranks_per_suit * map[card.suit()] + card.id() % ranks_per_suit};
}

struct Orbit {
    Flop flop;
    unsigned weight{};
};

struct Mapping {
    unsigned orbit{};
    SuitMap suits{};
    std::array<unsigned, casino_holdem::deck_size> positions{};
};

struct FlopIndex {
    std::vector<Orbit> orbits;
    std::vector<Mapping> mappings = std::vector<Mapping>(casino_holdem::flop_count);

    FlopIndex() {
        std::vector<bool> seen(mappings.size());
        for (unsigned c = 2; c < casino_holdem::deck_size; ++c) {
            for (unsigned b = 1; b < c; ++b) {
                for (unsigned a = 0; a < b; ++a) {
                    const Flop flop{Card{a}, Card{b}, Card{c}};
                    if (seen[casino_holdem::flop_index(flop)]) continue;
                    Orbit orbit{flop};
                    auto map = identity;
                    do {
                        Flop image{relabel(flop[0], map), relabel(flop[1], map), relabel(flop[2], map)};
                        std::ranges::sort(image);
                        const auto index = casino_holdem::flop_index(image);
                        if (seen[index]) continue;
                        seen[index] = true;
                        auto& entry = mappings[index];
                        entry.orbit = static_cast<unsigned>(orbits.size());
                        for (unsigned suit = 0; suit < map.size(); ++suit) {
                            entry.suits[map[suit]] = suit;
                        }
                        for (const Card card : casino_holdem::standard_deck()) {
                            const auto canonical = relabel(card, entry.suits);
                            entry.positions[card.id()] = canonical.id()
                                - static_cast<unsigned>(std::ranges::lower_bound(flop, canonical) - flop.begin());
                        }
                        ++orbit.weight;
                    } while (std::ranges::next_permutation(map).found);
                    orbits.push_back(orbit);
                }
            }
        }
        if (orbits.size() != canonical_flops) throw std::logic_error("wrong flop orbit count");
    }
};

const FlopIndex& flop_index() {
    static const FlopIndex index;
    return index;
}

const Mapping& mapping(Flop flop) {
    std::ranges::sort(flop);
    return flop_index().mappings[casino_holdem::flop_index(flop)];
}

unsigned pair_position(unsigned a, unsigned b) {
    const auto [low, high] = std::minmax(a, b);
    return low + choose(high, 2);
}

unsigned pair_position(const Mapping& entry, Hole hole) {
    return pair_position(entry.positions[hole[0].id()], entry.positions[hole[1].id()]);
}

template <typename Visible>
auto available(const Visible& visible) {
    std::array<Card, casino_holdem::deck_size - std::tuple_size_v<Visible>> rest;
    std::ranges::copy_if(casino_holdem::standard_deck(), rest.begin(), [&](Card card) {
        return std::ranges::find(visible, card) == visible.end();
    });
    return rest;
}

Showdowns reference_turn(Hole player, Flop flop, Card turn) {
    const auto visible = std::array{player[0], player[1], flop[0], flop[1], flop[2], turn};
    const auto rest = available(visible);
    const auto turn_masks = suit_masks(std::array{flop[0], flop[1], flop[2], turn});
    Showdowns counts;
    for (unsigned river = 0; river < rest.size(); ++river) {
        auto board = turn_masks;
        add_card(board, rest[river]);
        const auto score = rank_pair(board, player[0], player[1]);
        for (unsigned b = 1; b < rest.size(); ++b) {
            if (b == river) continue;
            for (unsigned a = 0; a < b; ++a) {
                if (a == river) continue;
                const auto opponent = rank_pair(board, rest[a], rest[b]);
                auto& wins = casino_holdem::category(score) >= Category::straight
                    ? counts.wins_straight_or_better : counts.wins_below_straight;
                wins += score > opponent;
                counts.losses += score < opponent;
                counts.ties += score == opponent;
            }
        }
    }
    return counts;
}

struct Pair {
    std::uint8_t a;
    std::uint8_t b;
    std::uint16_t position;
    Score score;
};

void sort_pairs(std::vector<Pair>& rows, std::vector<Pair>& scratch) {
    // All evaluator scores occupy at most 24 bits. Sort by their three bytes.
    std::array<std::array<unsigned, 256>, 3> offsets{};
    for (const auto& row : rows) {
        ++offsets[0][row.score & 255U];
        ++offsets[1][(row.score >> 8) & 255U];
        ++offsets[2][row.score >> 16];
    }
    scratch.resize(rows.size());
    for (unsigned byte = 0; byte < offsets.size(); ++byte) {
        unsigned next = 0;
        for (auto& offset : offsets[byte]) {
            const auto count = offset;
            offset = next;
            next += count;
        }
        for (const auto& row : rows) {
            scratch[offsets[byte][(row.score >> (8 * byte)) & 255U]++] = row;
        }
        rows.swap(scratch);
    }
}

struct Membership {
    unsigned total{};
    std::array<unsigned, cards_after_flop> appearances{};
    void add(Pair row) {
        ++total;
        ++appearances[row.a];
        ++appearances[row.b];
    }
    [[nodiscard]] unsigned disjoint(Pair row, bool includes_row) const {
        return total + unsigned{includes_row} - appearances[row.a] - appearances[row.b];
    }
};

using RankCounts = std::array<std::uint32_t, categories>;

struct Partition {
    std::array<Card, cards_after_flop> rest;
    std::vector<Showdowns> turns = std::vector<Showdowns>(pairs_per_flop * cards_after_flop);
    std::vector<RankCounts> ranks = std::vector<RankCounts>(pairs_per_flop);

    explicit Partition(Flop flop, FlopProfile* profile = nullptr) : rest(available(flop)) {
        using Clock = std::chrono::steady_clock;
        const auto mark = [&] { return profile ? Clock::now() : Clock::time_point{}; };
        const auto flop_masks = suit_masks(flop);
        std::vector<Pair> rows, scratch;
        rows.reserve(1081);
        scratch.reserve(1081);

        // Score all hole pairs once per complete board. Each sorted score
        // group counts legal dealer pairs by subtracting shared-card pairs.
        for (unsigned river = 1; river < rest.size(); ++river) {
            auto four = flop_masks;
            add_card(four, rest[river]);
            for (unsigned turn = 0; turn < river; ++turn) {
                auto board = four;
                add_card(board, rest[turn]);
                rows.clear();
                const auto before_scoring = mark();
                for (unsigned b = 1; b < rest.size(); ++b) {
                    if (b == turn || b == river) continue;
                    for (unsigned a = 0; a < b; ++a) {
                        if (a == turn || a == river) continue;
                        rows.push_back({static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
                                        static_cast<std::uint16_t>(pair_position(a, b)),
                                        rank_pair(board, rest[a], rest[b])});
                    }
                }
                const auto before_sort = mark();
                sort_pairs(rows, scratch);
                const auto before_count = mark();
                Membership weaker;
                Membership equal;
                for (auto first = rows.begin(); first != rows.end();) {
                    auto end = first;
                    do {
                        equal.add(*end++);
                    } while (end != rows.end() && end->score == first->score);
                    const auto category = casino_holdem::category(first->score);
                    for (auto row = first; row != end; ++row) {
                        const auto pair = *row;
                        const auto win = weaker.disjoint(pair, false);
                        const auto tie = equal.disjoint(pair, true);
                        const auto loss = dealer_pairs - win - tie;
                        const Showdowns counts{category < Category::straight ? win : 0U,
                                               category >= Category::straight ? win : 0U, loss, tie};
                        auto* turn_counts = turns.data() + pair.position * cards_after_flop;
                        turn_counts[turn].add(counts);
                        turn_counts[river].add(counts);
                        ranks[pair.position][static_cast<unsigned>(category)] += 2 * dealer_pairs;
                    }
                    // Add the entire group after observing every tie.
                    while (first != end) {
                        weaker.add(*first);
                        equal.appearances[first->a] = 0;
                        equal.appearances[first->b] = 0;
                        ++first;
                    }
                    equal.total = 0;
                }
                if (profile) {
                    const auto end = mark();
                    profile->score_seconds += std::chrono::duration<double>(before_sort - before_scoring).count();
                    profile->sort_seconds += std::chrono::duration<double>(before_count - before_sort).count();
                    profile->count_seconds += std::chrono::duration<double>(end - before_count).count();
                }
            }
        }
    }

    [[nodiscard]] std::span<const Showdowns> for_pair(unsigned pair) const {
        return {turns.data() + pair * cards_after_flop, cards_after_flop};
    }
};

template <typename T, typename U, std::size_t N>
void add_counts(std::array<T, N>& dst, const std::array<U, N>& src, unsigned weight = 1) {
    for (unsigned index = 0; index < N; ++index) {
        dst[index] += static_cast<T>(src[index]) * weight;
    }
}

using Hands = std::array<HandResult, hole_classes>;

void solve_partition(ExactResult& result, Hands& hands, unsigned partition) {
    const auto& orbit = flop_index().orbits[partition];
    const Partition counts{orbit.flop};
    const auto weight = orbit.weight;

    for (unsigned b = 1; b < counts.rest.size(); ++b) {
        for (unsigned a = 0; a < b; ++a) {
            const auto hole = Hole{counts.rest[a], counts.rest[b]};
            const auto pair = pair_position(a, b);
            auto& hand = hands[casino_holdem::hole_class(hole)];
            const auto turns = counts.for_pair(pair);
            Showdowns all;
            for (const auto& turn : turns) all.add(turn);
            const bool flop_bet = all.play_net() > 0;

            std::uint64_t mask = flop_bet ? flop_flag : 0;
            std::array<Totals, policy_names.size()> totals{};
            for (unsigned turn = 0; turn < turns.size(); ++turn) {
                if (turn == a || turn == b) continue;
                const auto& showdowns = turns[turn];
                const bool turn_bet = showdowns.play_net() > 0;
                if (turn_bet) mask |= std::uint64_t{1} << turn;
                totals[0].observe(showdowns, flop_bet, turn_bet);
                totals[1].observe(showdowns, false, turn_bet);
            }
            totals[2].observe(all, flop_bet, false);
            totals[3].observe(all, false, false);
            result.set_optional(partition, pair, mask);
            hand.deals += static_cast<std::uint64_t>(flop_deals) * weight;
            add_counts(hand.all_ranks, counts.ranks[pair], weight);
            for (unsigned policy = 0; policy < totals.size(); ++policy) {
                add_counts(totals[policy].ranks, counts.ranks[pair]);
                hand.continuation[policy].add(totals[policy], weight);
            }
        }
    }
}

constexpr std::string_view policy_magic = "THBP/EVO2.7.4/52/FOLD-CHECK-TIES/1\n";

void write_word(std::ostream& out, std::uint64_t word) {
    for (unsigned shift = 0; shift < 64; shift += 8) out.put(static_cast<char>(word >> shift));
}

std::uint64_t read_word(std::istream& in) {
    std::uint64_t word = 0;
    for (unsigned shift = 0; shift < 64; shift += 8) {
        const auto byte = in.get();
        if (byte == EOF) throw std::runtime_error("truncated policy");
        word |= static_cast<std::uint64_t>(byte) << shift;
    }
    return word;
}

std::uint64_t policy_digest(const std::array<std::uint8_t, hole_classes>& preflop,
                            const std::vector<std::uint64_t>& optional) {
    auto hash = std::uint64_t{14695981039346656037ULL};
    const auto add = [&](std::uint64_t word) {
        hash ^= word;
        hash *= 1099511628211ULL;
    };
    for (const auto value : preflop) add(value);
    for (const auto value : optional) add(value);
    return hash;
}

} // namespace

std::uint32_t Showdowns::deals() const {
    return wins_below_straight + wins_straight_or_better + losses + ties;
}

int Showdowns::play_net() const {
    return static_cast<int>(wins_below_straight + wins_straight_or_better) - static_cast<int>(losses);
}

int Showdowns::base_net() const {
    return 2 * play_net() + static_cast<int>(wins_straight_or_better) - static_cast<int>(losses);
}

void Showdowns::add(const Showdowns& other) {
    wins_below_straight += other.wins_below_straight;
    wins_straight_or_better += other.wins_straight_or_better;
    losses += other.losses;
    ties += other.ties;
}

int FlopDecision::continue_net(unsigned restriction) const {
    int result = counts.base_net();
    if (!(restriction & 1U)) result += std::max(0, counts.play_net());
    if (!(restriction & 2U)) {
        for (const auto& turn : turns) result += std::max(0, turn.counts.play_net());
    }
    return result;
}

Showdowns solve_turn(Hole player, Flop flop, Card turn) {
    casino_holdem::require_distinct(player, flop, std::array{turn});
    return reference_turn(player, flop, turn);
}

FlopDecision solve_flop(Hole player, Flop flop) {
    casino_holdem::require_distinct(player, flop);
    const auto rest = available(std::array{player[0], player[1], flop[0], flop[1], flop[2]});
    FlopDecision result;
    for (const auto turn : rest) {
        auto counts = reference_turn(player, flop, turn);
        result.counts.add(counts);
        result.turns.push_back({turn, counts});
    }
    return result;
}

FlopDecision solve_flop_grouped(Hole player, Flop flop, FlopProfile* profile) {
    casino_holdem::require_distinct(player, flop);
    const Partition partition{flop, profile};
    const auto first = std::ranges::find(partition.rest, player[0]) - partition.rest.begin();
    const auto second = std::ranges::find(partition.rest, player[1]) - partition.rest.begin();
    const auto turns = partition.for_pair(pair_position(static_cast<unsigned>(first),
                                                        static_cast<unsigned>(second)));
    FlopDecision result;
    for (unsigned i = 0; i < turns.size(); ++i) {
        if (turns[i].deals() == 0) continue;
        result.counts.add(turns[i]);
        result.turns.push_back({partition.rest[i], turns[i]});
    }
    return result;
}

std::uint64_t Totals::deals() const {
    return std::accumulate(outcomes.begin(), outcomes.end(), std::uint64_t{});
}

std::int64_t Totals::net() const {
    return std::accumulate(wager_nets.begin(), wager_nets.end(), std::int64_t{});
}

std::uint64_t Totals::stake() const {
    return std::accumulate(wager_stakes.begin(), wager_stakes.end(), std::uint64_t{});
}

void Totals::observe(const Showdowns& counts, bool flop_bet, bool turn_bet) {
    const auto stake = 3 + flop_bet + turn_bet;
    const auto rounds = counts.deals();
    const auto wins = counts.wins_below_straight + counts.wins_straight_or_better;
    outcomes[1] += wins;
    outcomes[2] += counts.losses;
    outcomes[3] += counts.ties;
    wager_stakes[0] += rounds;
    wager_stakes[1] += 2 * rounds;
    wager_stakes[2] += flop_bet * rounds;
    wager_stakes[3] += turn_bet * rounds;
    wager_nets[0] += static_cast<int>(counts.wins_straight_or_better) - static_cast<int>(counts.losses);
    const auto play_net = counts.play_net();
    wager_nets[1] += 2 * play_net;
    wager_nets[2] += flop_bet * play_net;
    wager_nets[3] += turn_bet * play_net;
    payoffs[maximum_stake + stake - 1] += counts.wins_below_straight;
    payoffs[maximum_stake + stake] += counts.wins_straight_or_better;
    payoffs[maximum_stake - stake] += counts.losses;
    payoffs[maximum_stake] += counts.ties;
}

std::pair<int, unsigned> Totals::observe(const Settlement& settlement, Category category) {
    ++outcomes[static_cast<unsigned>(settlement.outcome)];
    if (settlement.outcome != Outcome::fold) ++ranks[static_cast<unsigned>(category)];
    int net = 0;
    unsigned stake = 0;
    for (unsigned i = 0; i < settlement.wagers.size(); ++i) {
        const auto wager = settlement.wagers[i];
        wager_stakes[i] += wager.stake;
        wager_nets[i] += wager.net;
        net += wager.net;
        stake += wager.stake;
    }
    ++payoffs[maximum_stake + net];
    return {net, stake};
}

void Totals::add(const Totals& other, unsigned weight) {
    add_counts(outcomes, other.outcomes, weight);
    add_counts(wager_stakes, other.wager_stakes, weight);
    add_counts(wager_nets, other.wager_nets, weight);
    add_counts(payoffs, other.payoffs, weight);
    add_counts(ranks, other.ranks, weight);
}

bool HandResult::play(unsigned policy) const {
    return continuation.at(policy).net() > fold_net * static_cast<std::int64_t>(deals);
}

Policy::Policy() : optional_(canonical_flops * pairs_per_flop) {}

bool Policy::play(Hole player, unsigned restriction) const {
    if (restriction >= policy_names.size()) throw std::out_of_range("unknown restriction");
    return (preflop_mask(player) & (1U << restriction)) != 0;
}

unsigned Policy::preflop_mask(Hole player) const {
    casino_holdem::require_distinct(player);
    return preflop_[casino_holdem::hole_class(player)];
}

bool Policy::bet_flop(Hole player, Flop flop) const {
    casino_holdem::require_distinct(player, flop);
    const auto& entry = mapping(flop);
    return (optional_[entry.orbit * pairs_per_flop + pair_position(entry, player)] & flop_flag) != 0;
}

bool Policy::bet_turn(Hole player, Flop flop, Card turn) const {
    return decisions(player, flop, turn).turn;
}

Policy::Decisions Policy::decisions(Hole player, Flop flop, Card turn) const {
    casino_holdem::require_distinct(player, flop, std::array{turn});
    const auto& entry = mapping(flop);
    const auto mask = optional_[entry.orbit * pairs_per_flop + pair_position(entry, player)];
    return {(mask & flop_flag) != 0, (mask & (std::uint64_t{1} << entry.positions[turn.id()])) != 0};
}

void Policy::save(const std::filesystem::path& path) const {
    std::ofstream out{path, std::ios::binary};
    if (!out) throw std::runtime_error("cannot open policy output");
    out << policy_magic;
    for (const auto value : preflop_) out.put(static_cast<char>(value));
    for (const auto value : optional_) write_word(out, value);
    write_word(out, policy_digest(preflop_, optional_));
    out.close();
    if (!out) throw std::runtime_error("cannot write policy");
}

Policy Policy::load(const std::filesystem::path& path) {
    std::ifstream in{path, std::ios::binary};
    std::string magic(policy_magic.size(), '\0');
    in.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    if (magic != policy_magic) throw std::runtime_error("incompatible policy");
    Policy result;
    for (auto& value : result.preflop_) {
        const auto byte = in.get();
        if (byte < 0 || byte > 15) throw std::runtime_error("invalid preflop decision mask");
        value = static_cast<std::uint8_t>(byte);
    }
    for (auto& value : result.optional_) {
        value = read_word(in);
        if (value & ~(flop_flag | turn_flags)) throw std::runtime_error("invalid optional decision mask");
    }
    if (read_word(in) != policy_digest(result.preflop_, result.optional_) || in.get() != EOF) {
        throw std::runtime_error("corrupt policy");
    }
    return result;
}

std::uint64_t ExactResult::deals() const {
    return static_cast<std::uint64_t>(concrete_flops) * pairs_per_flop * flop_deals;
}

void ExactResult::set_optional(unsigned orbit, unsigned pair, std::uint64_t mask) {
    policy.optional_[orbit * pairs_per_flop + pair] = mask;
}

void ExactResult::finish_preflop() {
    for (unsigned type = 0; type < hands.size(); ++type) {
        const auto& hand = hands[type];
        Totals folded;
        folded.outcomes[0] = hand.deals;
        folded.payoffs[maximum_stake + fold_net] = hand.deals;
        folded.wager_stakes[0] = hand.deals;
        folded.wager_nets[0] = fold_net * static_cast<std::int64_t>(hand.deals);
        for (unsigned restriction = 0; restriction < totals.size(); ++restriction) {
            const auto& continued = hand.continuation[restriction];
            const bool play = hand.play(restriction);
            if (play) policy.preflop_[type] |= static_cast<std::uint8_t>(1U << restriction);
            totals[restriction].add(play ? continued : folded);
            frozen_preflop[restriction].add(hand.play(0) ? continued : folded);
        }
    }
}

ExactResult solve_exact(unsigned workers, unsigned partitions) {
    if (workers == 0 || partitions == 0 || partitions > canonical_flops) {
        throw std::invalid_argument("expected workers > 0 and partitions from 1 to 1755");
    }
    const auto start = std::chrono::steady_clock::now();
    const auto& orbits = flop_index().orbits;
    ExactResult result{};
    result.partitions = partitions;
    for (unsigned index = 0; index < partitions; ++index) result.concrete_flops += orbits[index].weight;
    std::atomic<unsigned> next{};
    std::mutex failure_lock;
    std::exception_ptr failure;
    std::vector<Hands> partials(std::min(workers, partitions));
    std::vector<std::jthread> threads;
    threads.reserve(partials.size());
    for (auto& hands : partials) {
        threads.emplace_back([&] {
            try {
                for (unsigned index = next++; index < partitions; index = next++) {
                    solve_partition(result, hands, index);
                }
            } catch (...) {
                next.store(partitions);
                const std::lock_guard lock{failure_lock};
                if (!failure) failure = std::current_exception();
            }
        });
    }
    for (auto& thread : threads) thread.join();
    if (failure) std::rethrow_exception(failure);
    for (const auto& partial : partials) {
        for (unsigned type = 0; type < hole_classes; ++type) {
            auto& dst = result.hands[type];
            const auto& src = partial[type];
            dst.deals += src.deals;
            add_counts(dst.all_ranks, src.all_ranks);
            for (unsigned restriction = 0; restriction < policy_names.size(); ++restriction) {
                dst.continuation[restriction].add(src.continuation[restriction]);
            }
        }
    }
    result.finish_preflop();
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return result;
}

} // namespace thbp
