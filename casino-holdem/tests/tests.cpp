#include "casino_holdem/research.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>

namespace {
using namespace casino_holdem;
void check(bool valid, const char* message) {
    if (!valid) {
        throw std::runtime_error(message);
    }
}
Seven seven(std::array<std::string_view, 7> names) {
    Seven result{};
    std::ranges::transform(names, result.begin(), parse_card);
    return result;
}
void rules_test() {
    const auto score = [](std::array<std::string_view, 7> names) {
        const auto cards = seven(names);
        const auto fast = rank_seven(cards);
        check(fast == rank_reference(cards), "rank fixture differs from subset oracle");
        return fast;
    };
    const auto royal = score({"As", "Ks", "Qs", "Js", "Ts", "3d", "2h"});
    const auto wheel = score({"As", "2d", "3s", "4s", "5h", "Kd", "Jh"});
    const auto six = score({"2d", "3s", "4s", "5h", "6h", "Kd", "Jh"});
    const auto full = score({"As", "Ac", "Ah", "Ks", "Kc", "Kh", "2d"});
    const auto quads = score({"3s", "3h", "3d", "3c", "Ah", "Kd", "2d"});
    const auto quads_low = score({"3s", "3h", "3d", "3c", "Qh", "Kd", "2d"});
    const auto flush = score({"As", "Qs", "9s", "6s", "2s", "Kd", "Jh"});
    const auto three = score({"3s", "3h", "As", "Kd", "Jh", "9c", "2d"});
    const auto four = score({"4s", "4h", "As", "Kd", "Jh", "9c", "2d"});
    const auto low_pairs = score({"3s", "3h", "2s", "2d", "Jh", "9c", "5d"});
    check(category(royal) == Category::royal && ante_odds(royal) == 100, "royal payout");
    check(category(full) == Category::full_house && category(quads) == Category::quads,
          "ranked full house or quads incorrectly");
    check(six > wheel && flush > six && quads > quads_low, "ranking and kickers");
    check(!qualifies(three) && qualifies(four) && qualifies(low_pairs), "qualification boundary");
    check(settle_scores(royal, three, true).net() == 100, "unqualified payout");
    check(settle_scores(royal, four, true).net() == 102, "qualifying win");
    check(settle_scores(three, four, true).net() == -3, "qualifying loss");
    check(settle_scores(three, four, false).play_net == 0, "fold stake");
    check(settle_scores(three, three, true).outcome == Outcome::dealer_unqualified,
          "qualification must precede comparison");
    const Visible visible{{parse_card("2c"), parse_card("3c")},
                          {parse_card("As"), parse_card("Ks"), parse_card("Qs")}};
    const Deal board_only{visible, {parse_card("2d"), parse_card("3d")},
                          {parse_card("Js"), parse_card("Ts")}};
    check(settle(board_only, true).outcome == Outcome::tie, "board-only tie");
    try {
        static_cast<void>(Deal{visible, {parse_card("As"), parse_card("3d")},
                              {parse_card("Js"), parse_card("Ts")}});
        check(false, "overlap accepted");
    } catch (const std::invalid_argument&) {
    }
    std::mt19937_64 random{42};
    for (unsigned sample = 0; sample < 20'000; ++sample) {
        Seven cards{};
        std::uint64_t used = 0;
        for (auto& card : cards) {
            unsigned id;
            do {
                id = static_cast<unsigned>(random() % deck_size);
            } while ((used & (std::uint64_t{1} << id)) != 0);
            used |= std::uint64_t{1} << id;
            card = Card{id};
        }
        check(rank_seven(cards) == rank_reference(cards), "random rank differs from subset oracle");
    }
}
void reduced_test() {
    const Cards<10> deck{parse_card("2c"), parse_card("3c"), parse_card("4c"), parse_card("5c"),
        parse_card("6c"), parse_card("2d"), parse_card("3d"), parse_card("4d"),
        parse_card("5d"), parse_card("6d")};
    unsigned checked = 0;
    for (unsigned a = 0; a < deck.size(); ++a) {
        for (unsigned b = a + 1; b < deck.size(); ++b) {
            for (unsigned c = b + 1; c < deck.size(); ++c) {
                const Flop flop{deck[a], deck[b], deck[c]};
                const auto rows = count_flop(flop, deck);
                const auto baseline = count_flop(flop, deck, true);
                check(rows.size() == 21 && baseline.size() == rows.size(), "reduced decision count");
                for (std::size_t i = 0; i < rows.size(); ++i) {
                    const auto& row = rows[i];
                    check(row.play.rounds() == 30, "reduced completion denominator");
                    check(row.play == solve(Visible{row.player, flop}, deck), "reduced oracle mismatch");
                    check(row.play == baseline[i].play && row.player == baseline[i].player,
                          "reduced sort parity");
                    ++checked;
                }
            }
        }
    }
    check(checked == 2520, "missing reduced-deck state");
}

void frequencies_test() {
    constexpr Frequencies expected{23'294'460, 58'627'800, 31'433'400, 6'461'620,
        6'180'020, 4'047'644, 3'473'184, 224'848, 37'260, 4'324};
    check(hand_frequencies() == expected, "complete seven-card histogram differs from reference");
}

void full_test(const std::filesystem::path& path) {
    // Includes suited, offsuit, made hands, board ties and suit-relabelled cases.
    const std::array flops{
        Flop{parse_card("Qs"), parse_card("Js"), parse_card("2d")},
        Flop{parse_card("Qc"), parse_card("Jc"), parse_card("2s")},
        Flop{parse_card("2h"), parse_card("3h"), parse_card("4h")},
        Flop{parse_card("3s"), parse_card("4s"), parse_card("3c")}};
    const std::array holes{Hole{parse_card("As"), parse_card("Ks")},
        Hole{parse_card("Ac"), parse_card("Kc")}, Hole{parse_card("As"), parse_card("5d")},
        Hole{parse_card("Ac"), parse_card("Kd")}};
    const auto result = exact(12);
    check(result.totals.front().net() == -600'123'513'880LL,
          "optimal net differs from published table 3");
    check(result.totals.front().rounds() == 27'813'810'024'000ULL, "exact deal denominator");
    check(result.totals.front().net() > result.totals[1].net(), "flop should improve EV");
    const auto sum_groups = [](const auto& groups) {
        GroupTotals result;
        for (const auto& group : groups) {
            result.add(group);
        }
        return result;
    };
    const auto& optimal = result.totals.front();
    const GroupTotals expected{optimal.rounds(), optimal.rounds() - optimal.outcome[0], optimal.net()};
    check(sum_groups(result.by_hole) == expected && sum_groups(result.by_texture) == expected,
          "strategy groups do not reconcile");
    check(result.by_hole[hole_class({parse_card("As"), parse_card("Ks")})].rounds ==
          4ULL * 19'600 * completions, "suited hole multiplicity mismatch");
    check(result.by_hole[hole_class({parse_card("As"), parse_card("Kd")})].rounds ==
          12ULL * 19'600 * completions, "offsuit hole multiplicity mismatch");
    check(result.totals.front().outcome[0] == 5'009'067'102'600ULL + result.tied_states * completions,
          "published fold count does not reconcile with tie-break");
    check(result.totals.back().net() == -static_cast<std::int64_t>(full_deals), "always fold EV");
    for (std::size_t i = 0; i < flops.size(); ++i) {
        const Visible visible{holes[i], flops[i]};
        const auto brute = solve(visible);
        const auto rows = count_flop(flops[i]);
        const auto row = std::ranges::find(rows, visible.player(), &Decision::player);
        check(row != rows.end() && row->play == brute && brute.rounds() == completions,
              "full-deck conditional oracle parity");
        check(result.table.play_flop(visible) == optimal_play(brute),
              "production suit expansion or policy indexing mismatch");
    }
    result.table.save(path);
    check(PolicyTable::load(path) == result.table, "policy round trip");
    auto corrupt = path;
    corrupt += ".corrupt";
    {
        std::ofstream out(corrupt, std::ios::binary);
        out << "wrong version";
    }
    try {
        static_cast<void>(PolicyTable::load(corrupt));
        check(false, "corrupt policy accepted");
    } catch (const std::invalid_argument&) {
    }
    std::filesystem::copy_file(path, corrupt, std::filesystem::copy_options::overwrite_existing);
    {
        std::fstream payload(corrupt, std::ios::in | std::ios::out | std::ios::binary);
        payload.seekg(-1, std::ios::end);
        const auto old = payload.get();
        payload.seekp(-1, std::ios::end);
        payload.put(static_cast<char>(old ^ 1));
    }
    try {
        static_cast<void>(PolicyTable::load(corrupt));
        check(false, "policy checksum accepted a mutated payload");
    } catch (const std::invalid_argument&) {
    }
    std::filesystem::remove(corrupt);
    const auto sample = simulate(result.table, 10'000, 42);
    check(sample.totals[0].net() == 29 && sample.totals[0].stake() == 26'332 &&
          sample.totals[1].net() == -539, "seed-42 golden totals");
    check(simulate(result.table, 10'000, 42) == sample, "seeded integer parity");
    for (std::size_t i = 0; i < sample.totals.size(); ++i) {
        check(sample.totals[i].rounds() == 10'000, "simulation outcome count");
        check(std::accumulate(sample.totals[i].payoff.begin(), sample.totals[i].payoff.end(),
                  std::uint64_t{0}) == 10'000, "simulation payoff count");
        check(sample.paired[i].sum == sample.totals.front().net() - sample.totals[i].net(),
              "paired profit does not match marginal totals");
    }
}

void stats_test() {
    Totals sample;
    sample.observe({Outcome::fold, -1, 0});
    sample.observe({Outcome::win, 1, 2});
    const auto mean = ev_interval(sample);
    const auto ratio = stake_edge_interval(sample);
    check(mean.estimate == 1 && mean.se == 2, "sample EV moments");
    check(ratio.estimate == -.5 && std::abs(ratio.se - .75) < 1e-14, "ratio covariance");
    check(paired_interval({2, 10}, 2).se == 2, "paired interval");
    try {
        static_cast<void>(simulate(PolicyTable{}, 0, 0));
        check(false, "zero simulations accepted");
    } catch (const std::invalid_argument&) {
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            throw std::invalid_argument("missing test mode");
        }
        const std::string_view mode{argv[1]};
        if (mode == "rules") {
            rules_test();
        } else if (mode == "reduced") {
            reduced_test();
        } else if (mode == "frequencies") {
            frequencies_test();
        } else if (mode == "statistics") {
            stats_test();
        } else if (mode == "full" && argc == 3) {
            full_test(argv[2]);
        } else {
            throw std::invalid_argument("unknown test");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
