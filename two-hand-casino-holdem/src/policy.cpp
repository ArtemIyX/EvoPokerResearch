#include "two_hand/policy.hpp"

#include <atomic>
#include <bit>
#include <chrono>
#include <fstream>
#include <limits>
#include <mutex>
#include <thread>

namespace two_hand {
namespace {

using casino_holdem::pair_index;
using casino_holdem::flop_index;
using casino_holdem::pair_count;
using casino_holdem::flop_count;
using casino_holdem::count_flop;
using casino_holdem::detail::suit_masks;
using casino_holdem::detail::add_card;
using casino_holdem::detail::rank_pair;
using Permutation = std::array<unsigned, 4>;
constexpr auto hidden_completions = static_cast<std::int64_t>(casino_holdem::completions);
constexpr auto excluded_completions = hidden_completions - static_cast<std::int64_t>(completions);
constexpr auto unavailable = std::numeric_limits<std::int32_t>::min();
constexpr std::size_t keys = std::size_t{flop_count} * pair_count;
const std::string header = "two-hand-holdem-hidden-numerators-v1\n" + std::string(ruleset) + "\n" +
    std::string(visibility) + "\ncolex-22100x1326-le32/fold-on-tie\n" +
    std::to_string(blocker_samples) + "/" + std::to_string(gate_tenths) + "/" + std::to_string(policy_seed) + "\n";

template <std::size_t N> Cards<N> transform(Cards<N> cards, const Permutation& suits) {
    for (auto& card : cards) {
        card = Card{suits[card.suit()] * 13 + card.rank() - 2};
    }
    std::ranges::sort(cards);
    return cards;
}

struct Orbit {
    Flop flop;
    std::vector<std::pair<unsigned, Permutation>> images;
};
std::vector<Orbit> orbits() {
    std::array<bool, flop_count> seen{};
    std::vector<Orbit> result;
    for (unsigned c = 2; c < 52; ++c) {
        for (unsigned b = 1; b < c; ++b) {
            for (unsigned a = 0; a < b; ++a) {
                const Flop flop{Card{a}, Card{b}, Card{c}};
                if (seen[flop_index(flop)]) {
                    continue;
                }
                Orbit orbit{flop, {}};
                Permutation suits{0, 1, 2, 3};
                do {
                    const auto index = flop_index(transform(flop, suits));
                    if (!seen[index]) {
                        seen[index] = true;
                        orbit.images.emplace_back(index, suits);
                    }
                } while (std::ranges::next_permutation(suits).found);
                result.push_back(std::move(orbit));
            }
        }
    }
    if (result.size() != 1'755) {
        throw std::logic_error("unexpected flop suit partition count");
    }
    return result;
}

std::uint64_t checksum(std::span<const std::int32_t> data) {
    auto hash = std::uint64_t{14695981039346656037ULL};
    for (const auto byte : std::as_bytes(data)) {
        hash ^= std::to_integer<unsigned>(byte);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::int64_t excluded_sum(const State& raw) {
    const auto state = canonical(raw);
    const auto& [own, dead] = state.players();
    const auto& f = state.flop();
    const Cards<7> known{own[0], own[1], dead[0], dead[1], f[0], f[1], f[2]};
    std::uint64_t used = 0;
    auto seed = policy_seed;
    for (const auto card : known) {
        used |= std::uint64_t{1} << card.id();
        seed = (seed ^ card.id()) * 1099511628211ULL;
    }
    std::mt19937_64 random(seed);
    std::array<Card, 45> deck{};
    unsigned at = 0;
    for (const auto card : casino_holdem::standard_deck()) {
        if ((used & (std::uint64_t{1} << card.id())) == 0) {
            deck[at++] = card;
        }
    }
    const auto flop = suit_masks(f);
    std::int64_t sum = 0;
    constexpr auto both = casino_holdem::choose(45, 2);
    constexpr auto either = 2 * casino_holdem::choose(45, 3);
    for (unsigned d = 0; d < blocker_samples; ++d) {
        const bool include_both = bounded(random, both + either) < both;
        Cards<4> cards{dead[bounded(random, 2)], Card{}, Card{}, Card{}};
        unsigned next = 1;
        if (include_both) {
            cards[1] = cards[0] == dead[0] ? dead[1] : dead[0];
            ++next;
        }
        // A fresh sequence of prefix swaps produces another uniform partial draw
        // from the same permutation, so the deck need not be reset between samples.
        for (unsigned k = 0; next < cards.size(); ++k, ++next) {
            std::swap(deck[k], deck[k + bounded(random, deck.size() - k)]);
            cards[next] = deck[k];
        }
        for (unsigned i = 0; i < cards.size() - 1; ++i) {
            std::swap(cards[i], cards[i + bounded(random, cards.size() - i)]);
        }
        auto board = flop;
        add_card(board, cards[2]);
        add_card(board, cards[3]);
        sum += casino_holdem::settle_scores(rank_pair(board, own[0], own[1]),
                                           rank_pair(board, cards[0], cards[1]), true).net();
    }
    return sum;
}

} // namespace

Policy::Policy() : hidden_(keys, unavailable) {
    static_assert(std::endian::native == std::endian::little, "policy file uses little-endian integers");
}

Policy Policy::build(unsigned workers) {
    if (workers == 0 || workers > 64) {
        throw std::invalid_argument("worker count must be in [1,64]");
    }
    Policy policy;
    const auto partitions = orbits();
    std::atomic_size_t next = 0;
    std::mutex lock;
    std::exception_ptr failure;
    const auto run = [&] {
        try {
            for (auto i = next.fetch_add(1); i < partitions.size(); i = next.fetch_add(1)) {
                const auto& orbit = partitions[i];
                const auto rows = count_flop(orbit.flop);
                for (const auto& [index, suits] : orbit.images) {
                    const auto base = std::size_t{index} * pair_count;
                    for (const auto& row : rows) {
                        policy.hidden_[base + pair_index(transform(row.player, suits))] =
                            static_cast<std::int32_t>(row.play.net());
                    }
                }
            }
        } catch (...) {
            std::scoped_lock guard(lock);
            failure = std::current_exception();
            next.store(partitions.size());
        }
    };
    {
        std::vector<std::jthread> threads;
        for (unsigned i = 0; i < workers; ++i) {
            threads.emplace_back(run);
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
    if (std::ranges::count_if(policy.hidden_, [](auto x) { return x != unavailable; }) !=
        static_cast<std::ptrdiff_t>(casino_holdem::visible_states)) {
        throw std::logic_error("hidden-pair policy coverage mismatch");
    }
    return policy;
}

std::int32_t Policy::hidden_sum(const Hole& hole, const Flop& flop) const {
    // Normal callers pass canonical-order cards from a validated State.
    if (!std::ranges::is_sorted(hole) || !std::ranges::is_sorted(flop)) {
        const casino_holdem::Visible ordered{hole, flop};
        return hidden_sum(ordered.player(), ordered.flop());
    }
    const auto sum = hidden_.at(std::size_t{flop_index(flop)} * pair_count + pair_index(hole));
    if (sum == unavailable) {
        throw std::invalid_argument("invalid visible cards in policy");
    }
    return sum;
}

std::int64_t Policy::baseline_net() const {
    std::int64_t result = 0;
    for (const auto sum : hidden_) {
        if (sum != unavailable) {
            result += std::max(static_cast<std::int64_t>(sum), -hidden_completions);
        }
    }
    return result;
}

Plays Policy::hidden(const DecisionView& visible) const {
    Plays play = 0;
    for (unsigned i = 0; i < 2; ++i) {
        if (visible.antes[i] != 0 &&
            hidden_sum(visible.players[i].value(), visible.flop) > -hidden_completions) {
            play |= 1U << i;
        }
    }
    return play;
}

Plays Policy::informed(const DecisionView& visible) const {
    auto play = hidden(visible);
    if (!visible.players[0] || !visible.players[1]) {
        return play;
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (visible.antes[i] == 0) {
            continue;
        }
        const auto own = visible.players[i].value();
        const auto base = static_cast<std::int64_t>(hidden_sum(own, visible.flop));
        if (10 * std::abs(base + hidden_completions) > gate_tenths * hidden_completions) {
            continue;
        }
        const auto sum = excluded_sum(State{own, visible.players[1 - i].value(), visible.flop});
        const auto numerator = base * blocker_samples - excluded_completions * sum;
        const auto fold = -static_cast<std::int64_t>(completions) * blocker_samples;
        play &= ~(1U << i);
        if (numerator > fold) {
            play |= 1U << i;
        }
    }
    return play;
}

void Policy::save(const std::filesystem::path& path) const {
    if (path.empty() || !path.has_filename()) {
        throw std::invalid_argument("policy path must name a file");
    }
    auto temporary = path;
    temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if (!std::filesystem::create_directory(temporary)) {
        throw std::runtime_error("could not reserve policy temp directory");
    }
    const auto pending = temporary / "policy";
    const auto clean = [&] {
        std::error_code ignored;
        std::filesystem::remove(pending, ignored);
        std::filesystem::remove(temporary, ignored);
    };
    try {
        std::ofstream out(pending, std::ios::binary);
        out << header << checksum(hidden_) << '\n';
        out.write(reinterpret_cast<const char*>(hidden_.data()),
                  static_cast<std::streamsize>(hidden_.size() * sizeof(hidden_[0])));
        out.close();
        if (!out) {
            throw std::runtime_error("policy write failed");
        }
        std::filesystem::rename(pending, path);
    } catch (...) {
        clean();
        throw;
    }
    clean();
}

Policy Policy::load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string actual(header.size(), '\0');
    in.read(actual.data(), static_cast<std::streamsize>(header.size()));
    std::uint64_t hash = 0;
    if (actual != header || !(in >> hash) || in.get() != '\n') {
        throw std::invalid_argument("incompatible policy ruleset, visibility, version or dimensions");
    }
    Policy result;
    in.read(reinterpret_cast<char*>(result.hidden_.data()),
            static_cast<std::streamsize>(result.hidden_.size() * sizeof(result.hidden_[0])));
    if (!in || in.peek() != std::char_traits<char>::eof() || checksum(result.hidden_) != hash) {
        throw std::invalid_argument("corrupt policy data");
    }
    return result;
}

} // namespace two_hand
