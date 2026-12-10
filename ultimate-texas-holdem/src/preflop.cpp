#include "ultimate_texas_holdem/preflop.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ultimate_texas_holdem {
namespace {

using SuitPermutation = std::array<unsigned, 4>;
constexpr SuitPermutation identity{0, 1, 2, 3};
constexpr unsigned ranks = 13;

template <std::size_t N>
std::array<Card, N> relabel(std::array<Card, N> cards, const SuitPermutation& suits) {
    for (auto& card : cards) {
        card = Card{suits[card.suit()] * ranks + card.rank() - 2};
    }
    std::ranges::sort(cards);
    return cards;
}

void add_totals(RiverActionTotals& target, const RiverActionTotals& source, unsigned weight = 1) {
    target.net += source.net * static_cast<std::int64_t>(weight);
    target.stake += source.stake * weight;
    for (std::size_t i = 0; i < target.outcomes.size(); ++i) {
        target.outcomes[i] += source.outcomes[i] * weight;
        target.qualified_outcomes[i] += source.qualified_outcomes[i] * weight;
    }
    for (const auto& [payoff, count] : source.payoffs) {
        target.payoffs[payoff] += count * weight;
    }
}

void add_flop(PreflopClassTotals& target, const FlopDecision& row, unsigned weight) {
    target.completions += row.completions * weight;
    add_totals(target.check, row.play() ? row.play_2x : row.check, weight);
    add_totals(target.play_3x, row.play_3x, weight);
    add_totals(target.play_4x, row.play_4x, weight);
    add_totals(target.wait_river, row.check, weight);
}

} // namespace

std::vector<FlopOrbit> flop_orbits() {
    std::array<bool, casino_holdem::flop_count> seen{};
    std::vector<FlopOrbit> orbits;
    orbits.reserve(1'755);
    for (unsigned c = 2; c < casino_holdem::deck_size; ++c) {
        for (unsigned b = 1; b < c; ++b) {
            for (unsigned a = 0; a < b; ++a) {
                const Flop flop{Card{a}, Card{b}, Card{c}};
                if (seen[casino_holdem::flop_index(flop)]) {
                    continue;
                }
                unsigned weight = 0;
                auto suits = identity;
                do {
                    auto& visited = seen[casino_holdem::flop_index(relabel(flop, suits))];
                    weight += !std::exchange(visited, true);
                } while (std::ranges::next_permutation(suits).found);
                orbits.push_back({flop, weight});
            }
        }
    }
    return orbits;
}

FlopView canonical_flop_view(const FlopView& view) {
    auto suits = identity;
    auto flop = relabel(view.flop(), suits);
    auto hole = relabel(view.player(), suits);
    auto key = std::pair{casino_holdem::flop_index(flop), casino_holdem::pair_index(hole)};
    while (std::ranges::next_permutation(suits).found) {
        const auto candidate_flop = relabel(view.flop(), suits);
        const auto candidate_hole = relabel(view.player(), suits);
        const auto candidate = std::pair{casino_holdem::flop_index(candidate_flop),
                                         casino_holdem::pair_index(candidate_hole)};
        if (candidate < key) {
            flop = candidate_flop;
            hole = candidate_hole;
            key = candidate;
        }
    }
    return FlopView{hole, flop};
}

std::pair<unsigned, unsigned> flop_policy_key(const FlopView& view) {
    struct Mapping {
        unsigned canonical_index{};
        SuitPermutation to_canonical{};
    };
    static const auto mappings = [] {
        std::vector<Mapping> result(casino_holdem::flop_count);
        for (const auto& orbit : flop_orbits()) {
            const auto canonical = casino_holdem::flop_index(orbit.flop);
            auto suits = identity;
            do {
                const auto concrete = casino_holdem::flop_index(relabel(orbit.flop, suits));
                auto& row = result[concrete];
                row.canonical_index = canonical;
                for (unsigned suit = 0; suit < suits.size(); ++suit) {
                    row.to_canonical[suits[suit]] = suit;
                }
            } while (std::ranges::next_permutation(suits).found);
        }
        return result;
    }();

    auto flop = view.flop();
    std::ranges::sort(flop);
    const auto& mapping = mappings[casino_holdem::flop_index(flop)];
    // The artifact stores all hole pairs on each canonical flop. Alternative
    // suit mappings that fix the flop preserve exact EV and the tie-break.
    const auto hole = relabel(view.player(), mapping.to_canonical);
    return {mapping.canonical_index, casino_holdem::pair_index(hole)};
}

unsigned hole_weight(unsigned type) {
    if (type >= casino_holdem::hole_classes) {
        throw std::invalid_argument("starting-hand class is out of range");
    }
    const auto row = type / ranks;
    const auto col = type % ranks;
    if (row == col) {
        return 6;
    }
    return row < col ? 4 : 12;
}

std::uint64_t class_completions(unsigned type) {
    return hole_weight(type) * full_preflop_completions;
}

Action PreflopClassTotals::action() const {
    // Check wins ties against either wager. Of tied wagers, prefer 3x.
    if (play_3x.net > check.net && play_3x.net >= play_4x.net) {
        return Action::play_3x;
    }
    return play_4x.net > check.net ? Action::play_4x : Action::check;
}

const RiverActionTotals& PreflopClassTotals::optimal() const {
    const auto best = action();
    if (best == Action::check) {
        return check;
    }
    return best == Action::play_3x ? play_3x : play_4x;
}

void accumulate_flop(PreflopTable& table, const FlopOrbit& orbit, std::span<const FlopDecision> decisions) {
    if (orbit.weight == 0 || orbit.weight > 24) {
        throw std::invalid_argument("invalid flop orbit weight");
    }
    for (const auto& row : decisions) {
        add_flop(table[casino_holdem::hole_class(row.player)], row, orbit.weight);
    }
}

PreflopTable solve_partition(const FlopOrbit& orbit, std::span<const Card> deck) {
    if (!deck.empty() && orbit.weight != 1) {
        throw std::invalid_argument("an explicit-deck flop partition requires a concrete flop");
    }
    PreflopTable table{};
    const auto decisions = ultimate_texas_holdem::count_flop(orbit.flop, deck);
    accumulate_flop(table, orbit, decisions);
    return table;
}

void merge(PreflopTable& table, const PreflopTable& other) {
    for (std::size_t i = 0; i < table.size(); ++i) {
        auto& dst = table[i];
        const auto& src = other[i];
        dst.completions += src.completions;
        add_totals(dst.check, src.check);
        add_totals(dst.play_3x, src.play_3x);
        add_totals(dst.play_4x, src.play_4x);
        add_totals(dst.wait_river, src.wait_river);
    }
}

PreflopSummary summarize(const PreflopTable& table) {
    PreflopSummary summary;
    for (const auto& row : table) {
        summary.completions += row.completions;
        add_totals(summary.optimal, row.optimal());
        add_totals(summary.wait_flop, row.check);
        add_totals(summary.wait_river, row.wait_river);
    }
    return summary;
}

const PreflopClassTotals& solve_preflop(const PreflopView& view, const PreflopTable& table) {
    const auto type = casino_holdem::hole_class(view.player());
    const auto& row = table[type];
    if (row.completions != class_completions(type)) {
        throw std::invalid_argument("starting-hand class has incomplete exact coverage");
    }
    return row;
}

PreflopClassTotals solve_preflop(const PreflopView& view, std::span<const Card> deck) {
    casino_holdem::require_distinct(deck);
    const auto& player = view.player();
    if (!std::ranges::all_of(player, [&](Card card) {
            return std::ranges::find(deck, card) != deck.end();
        }) || deck.size() < 9) {
        throw std::invalid_argument("preflop deck requires both hole cards and at least nine cards");
    }
    std::vector<Card> unseen;
    unseen.reserve(deck.size() - player.size());
    std::ranges::copy_if(deck, std::back_inserter(unseen), [&](Card card) {
        return card != player[0] && card != player[1];
    });
    PreflopClassTotals result;
    for (std::size_t c = 2; c < unseen.size(); ++c) {
        for (std::size_t b = 1; b < c; ++b) {
            for (std::size_t a = 0; a < b; ++a) {
                const Flop flop{unseen[a], unseen[b], unseen[c]};
                add_flop(result, solve_flop(FlopView{player, flop}, deck), 1);
            }
        }
    }
    return result;
}

} // namespace ultimate_texas_holdem
