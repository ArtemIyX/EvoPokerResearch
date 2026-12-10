#include "ultimate_texas_holdem/preflop.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using namespace ultimate_texas_holdem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <std::size_t N, typename Function>
void combinations(std::span<const Card> cards, Function visit) {
    std::array<Card, N> chosen{};
    const auto select = [&](const auto& self, std::size_t index, std::size_t first) -> void {
        if (index == N) {
            visit(chosen);
            return;
        }
        for (auto i = first; i + N - index <= cards.size(); ++i) {
            chosen[index] = cards[i];
            self(self, index + 1, i + 1);
        }
    };
    select(select, 0, 0);
}

std::vector<Card> without(std::span<const Card> cards, std::span<const Card> used) {
    std::vector<Card> remaining;
    for (const auto card : cards) {
        if (std::ranges::find(used, card) == used.end()) {
            remaining.push_back(card);
        }
    }
    return remaining;
}

void record(RiverActionTotals& result, const Settlement& settlement) {
    result.net += settlement.main_net();
    result.stake += settlement.main_stake();
    ++result.payoffs[settlement.main_net()];
    const auto outcome = static_cast<std::size_t>(settlement.outcome);
    ++result.outcomes[outcome];
    result.qualified_outcomes[outcome] += settlement.dealer_qualified;
}

void add(RiverActionTotals& target, const RiverActionTotals& source) {
    target.net += source.net;
    target.stake += source.stake;
    for (std::size_t i = 0; i < source.outcomes.size(); ++i) {
        target.outcomes[i] += source.outcomes[i];
        target.qualified_outcomes[i] += source.qualified_outcomes[i];
    }
    for (const auto& [payoff, count] : source.payoffs) {
        target.payoffs[payoff] += count;
    }
}

struct Reference {
    PreflopClassTotals totals;
    std::int64_t dealer_visible_river_net{};
};

Reference exhaustive(const Hole& player, std::span<const Card> deck) {
    const auto rest = without(deck, player);
    Reference result;
    combinations<3>(rest, [&](const Flop& flop) {
        const auto after_flop = without(rest, flop);
        RiverActionTotals flop_play;
        RiverActionTotals river_policy;
        combinations<2>(after_flop, [&](const Hole& runout) {
            const Board board{flop[0], flop[1], flop[2], runout[0], runout[1]};
            RiverActionTotals fold;
            RiverActionTotals play;
            combinations<2>(without(after_flop, runout), [&](const Hole& dealer) {
                const Deal deal{player, dealer, board};
                const auto fold_row = settle(deal, Action::fold);
                const auto play_row = settle(deal, Action::play_1x);
                record(fold, fold_row);
                record(play, play_row);
                result.dealer_visible_river_net += std::max(fold_row.main_net(), play_row.main_net());
                record(flop_play, settle(deal, Action::play_2x));
                record(result.totals.play_3x, settle(deal, Action::play_3x));
                record(result.totals.play_4x, settle(deal, Action::play_4x));
                ++result.totals.completions;
            });
            add(river_policy, play.net > fold.net ? play : fold);
        });
        add(result.totals.wait_river, river_policy);
        add(result.totals.check, flop_play.net > river_policy.net ? flop_play : river_policy);
    });
    return result;
}

void reduced_reference() {
    const Hole player{parse_card("2d"), parse_card("3h")};
    const std::array deck{parse_card("Tc"), player[0], parse_card("Js"), parse_card("As"),
                        parse_card("5h"), player[1], parse_card("Kc"), parse_card("Qh"),
                        parse_card("Ad"), parse_card("4h")};
    const auto expected = exhaustive(player, deck);
    const auto actual = solve_preflop(PreflopView{player}, std::span{deck});
    require(actual == expected.totals, "fixed-hand reduced-deck candidates differ from direct enumeration");
    require(actual.completions == 1'680, "wrong reduced-deck denominator");
    require(actual.wait_river.net < expected.dealer_visible_river_net,
            "fixture must detect incorrectly maximizing with hidden dealer cards");
    require(actual.optimal().net >= actual.check.net && actual.check.net >= actual.wait_river.net,
            "forcing either wait must not improve EV");
}

void preflop_choice() {
    PreflopClassTotals tie;
    tie.check.net = 4;
    tie.play_3x.net = tie.play_4x.net = 4;
    require(tie.action() == Action::check, "preflop check must win an exact tie");
    tie.play_3x.net = tie.play_4x.net = 5;
    require(tie.action() == Action::play_3x, "of tied preferred raises, 3x must win");
    tie.play_4x.net++;
    require(tie.action() == Action::play_4x, "preflop 4x must win when strictly preferred");

    const Hole player{parse_card("As"), parse_card("Ks")};
    const unsigned type = casino_holdem::hole_class(player);
    const FlopOrbit first{{parse_card("2c"), parse_card("3c"), parse_card("4c")}, 1};
    const FlopOrbit second{{parse_card("2h"), parse_card("3h"), parse_card("4h")}, 1};
    FlopDecision row;
    row.player = player;
    row.completions = 10;
    row.check.net = 10;
    row.play_2x.net = 20;
    row.play_3x.net = 30;
    row.play_4x.net = 40;
    PreflopTable left{};
    accumulate_flop(left, first, std::span(&row, 1));
    row.play_2x.net = -20;
    row.play_3x.net = -30;
    row.play_4x.net = -40;
    PreflopTable right{};
    accumulate_flop(right, second, std::span(&row, 1));
    require(left[type].action() == Action::play_4x && right[type].action() == Action::check,
            "opposite hypothetical partitions expose premature preflop maximization");
    auto reversed = right;
    merge(reversed, left);
    merge(left, right);
    require(left == reversed, "merge order must preserve exact totals");
    const auto summary = summarize(left);
    require(summary.completions == 20 && summary.optimal.net == 30 &&
                summary.wait_flop.net == 30 && summary.wait_river.net == 20,
            "preflop action must be selected only after the two candidate rows are added");
    try {
        static_cast<void>(solve_preflop(PreflopView{player}, left));
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("full-deck preflop lookup must reject an incomplete class");
}

void suit_orbits() {
    const auto orbits = flop_orbits();
    require(orbits.size() == 1'755, "wrong number of full flop orbit representatives");
    const auto deck = casino_holdem::standard_deck();
    std::array<unsigned, casino_holdem::hole_classes> weights{};
    combinations<2>(deck, [&](const Hole& hole) { ++weights[casino_holdem::hole_class(hole)]; });
    std::uint64_t full_coverage = 0;
    for (unsigned i = 0; i < weights.size(); ++i) {
        require(weights[i] == hole_weight(i), "starting-hand weights disagree with concrete holds");
        full_coverage += class_completions(i);
    }
    require(full_coverage == casino_holdem::full_deals, "all classes must cover the labeled deal space");
    require(std::accumulate(orbits.begin(), orbits.end(), 0U,
                [](unsigned sum, const FlopOrbit& row) { return sum + row.weight; }) == casino_holdem::flop_count,
            "flop orbit weights must cover all concrete flops");

    const FlopView same_suit{{parse_card("As"), parse_card("Ks")},
                             {parse_card("2s"), parse_card("3s"), parse_card("4s")}};
    const FlopView relabeled{{parse_card("Kc"), parse_card("Ac")},
                             {parse_card("4c"), parse_card("2c"), parse_card("3c")}};
    const FlopView different_suit{same_suit.player(), relabeled.flop()};
    require(canonical_flop_view(same_suit) == canonical_flop_view(relabeled),
            "flop replay key must ignore joint suit labels and order within each role");
    require(canonical_flop_view(same_suit) != canonical_flop_view(different_suit),
            "flop replay key must preserve suits shared by hole and flop");

    // This deck is closed under all suit permutations.
    const std::array reduced{parse_card("2c"), parse_card("3c"), parse_card("4c"),
                             parse_card("2d"), parse_card("3d"), parse_card("4d"),
                             parse_card("2h"), parse_card("3h"), parse_card("4h"),
                             parse_card("2s"), parse_card("3s"), parse_card("4s")};
    PreflopTable concrete{};
    std::set<unsigned> seen;
    using Key = std::pair<unsigned, unsigned>;
    std::vector<std::pair<Key, bool>> replay;
    combinations<3>(reduced, [&](const Flop& flop) {
        const auto decisions = ultimate_texas_holdem::count_flop(flop, reduced);
        accumulate_flop(concrete, FlopOrbit{flop, 1}, decisions);
        const auto rest = without(reduced, flop);
        const auto view = canonical_flop_view(FlopView{{rest[0], rest[1]}, flop});
        seen.insert(casino_holdem::flop_index(view.flop()));
        for (const auto& decision : decisions) {
            replay.emplace_back(flop_policy_key(FlopView{decision.player, flop}), decision.play());
        }
    });
    PreflopTable weighted{};
    std::map<Key, bool> canonical_actions;
    for (const auto& orbit : orbits) {
        if (!std::ranges::all_of(orbit.flop, [&](Card card) {
                return std::ranges::find(reduced, card) != reduced.end();
            })) {
            continue;
        }
        require(seen.erase(casino_holdem::flop_index(orbit.flop)) == 1,
                "every weighted flop must have the same canonical key as concrete flops");
        const auto decisions = ultimate_texas_holdem::count_flop(orbit.flop, reduced);
        accumulate_flop(weighted, orbit, decisions);
        for (const auto& decision : decisions) {
            auto hole = decision.player;
            std::ranges::sort(hole);
            canonical_actions.emplace(Key{casino_holdem::flop_index(orbit.flop), casino_holdem::pair_index(hole)},
                                      decision.play());
        }
    }
    for (const auto& [key, play] : replay) {
        require(canonical_actions.at(key) == play, "cached flop suit map changed a concrete action");
    }
    require(seen.empty() && weighted == concrete,
            "canonical flop weighting must equal exhaustive concrete reduced-deck results");
    const auto summary = summarize(weighted);
    require(summary.completions == 1'663'200, "incorrect orbit-weighted reduced denominator");
}

} // namespace

int main() {
    try {
        reduced_reference();
        preflop_choice();
        suit_orbits();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
