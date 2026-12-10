#include "two_hand/research.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <numeric>

namespace {
using namespace two_hand;
using casino_holdem::parse_card;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}
const State first{{parse_card("As"), parse_card("Ks")}, {parse_card("Ad"), parse_card("7c")},
                  {parse_card("Qs"), parse_card("Js"), parse_card("2d")}};

void rules() {
    const Deal board_tie{State{{parse_card("2h"), parse_card("3h")},
        {parse_card("4h"), parse_card("5h")}, {parse_card("As"), parse_card("Ks"), parse_card("Qs")}},
        {parse_card("2d"), parse_card("3d")}, {parse_card("Js"), parse_card("Ts")}};
    const auto input = board_tie.view({2, 0}, 1);
    check(input.players[0].has_value() && !input.players[1], "hidden pair leaked");
    const auto tie = settle(board_tie.scores(), {1, 1}, 3);
    check(tie.hands[0]->outcome == Outcome::tie && tie.hands[1]->outcome == Outcome::tie &&
          tie.stake == 6, "board-only tie");
    const auto folded = settle(board_tie.scores(), {2, 0}, 0);
    check(folded.net[0] == -2 && !folded.hands[1] && folded.stake == 2, "fold and inactive distinction");
    const auto score = [](casino_holdem::Category category, unsigned rank) {
        return (static_cast<Score>(category) << 20) | (rank << 16);
    };
    using enum casino_holdem::Category;
    const auto pair_a = score(pair, 14);
    const auto pair_b = score(pair, 11);
    const auto pairs = score(two_pair, 12);
    check(settle({pairs, pair_a, pair_b}, {1, 1}, 3).net == std::array{3, 3}, "both wins");
    check(settle({pair_b, pair_a, pairs}, {1, 1}, 3).net == std::array{-3, -3}, "both losses");
    check(settle({pairs, pair_b, pair_a}, {1, 1}, 3).net == std::array{3, -3}, "mixed results");
    check(settle({score(flush, 14), pair_b, score(pair, 3)}, {1, 1}, 3).net ==
          std::array{2, 1}, "nonqualifying dealer payouts");
    check(settle({pairs, pair_b, pair_a}, {1, 1}, 1).net == std::array{3, -1}, "one fold");
    try {
        static_cast<void>(Deal{first, {parse_card("As"), parse_card("8s")},
                              {parse_card("9d"), parse_card("2c")}});
        check(false, "overlap accepted");
    } catch (const std::invalid_argument&) {
    }
    std::mt19937_64 a(42), b(42);
    for (unsigned i = 0; i < 50; ++i) {
        const auto one = sample_deal(a);
        const auto two = sample_deal(b);
        check(one.state() == two.state() && one.scores() == two.scores(), "seeded deal changed");
    }
    Metrics metrics;
    metrics.joint[0][0] = 1;
    metrics.joint[3][3] = 1;
    check(correlation(metrics, {1, 1}, 2) == 1, "joint correlation");
    check(std::abs(covariance(metrics, {1, 1}, 2) - 8) < 1e-14, "joint covariance");
}

void reduced() {
    const Cards<11> deck{parse_card("As"), parse_card("Ks"), parse_card("Ad"), parse_card("7c"),
        parse_card("Qs"), parse_card("Js"), parse_card("2d"), parse_card("Ts"), parse_card("3c"),
        parse_card("4d"), parse_card("5h")};
    const auto flop = first.flop();
    const std::array<Card, 8> holes{deck[0], deck[1], deck[2], deck[3], deck[7], deck[8], deck[9], deck[10]};
    unsigned count = 0;
    for (std::size_t a = 0; a < holes.size(); ++a) {
        for (std::size_t b = a + 1; b < holes.size(); ++b) {
            for (std::size_t c = 0; c < holes.size(); ++c) {
                for (std::size_t d = c + 1; d < holes.size(); ++d) {
                    if (a == c || a == d || b == c || b == d) {
                        continue;
                    }
                    const State state{{holes[a], holes[b]}, {holes[c], holes[d]}, flop};
                    const auto baseline = solve(state, deck, true);
                    check(solve(state, deck) == baseline && baseline.count == 6, "reduced oracle parity");
                    std::vector<Card> rest;
                    for (auto card : holes) {
                        if (card != holes[a] && card != holes[b] && card != holes[c] && card != holes[d]) {
                            rest.push_back(card);
                        }
                    }
                    Joint joint{};
                    for (std::size_t x = 0; x < rest.size(); ++x) {
                        for (std::size_t y = x + 1; y < rest.size(); ++y) {
                            const auto board = prefix_board({flop[0], flop[1], flop[2], rest[x], rest[y]},
                                                            state, deck);
                            check(board.count == 1, "dealer count per reduced board");
                            for (std::size_t r = 0; r < bins; ++r) {
                                for (std::size_t s = 0; s < bins; ++s) {
                                    joint[r][s] += board.joint[r][s];
                                }
                            }
                        }
                    }
                    check(joint == baseline.joint, "prefix production parity");
                    for (Plays p = 0; p < 4; ++p) {
                        check(baseline.net(baseline.optimal()) >= baseline.net(p), "joint action argmax");
                    }
                    check(baseline.optimal({1, 1}, 4) != 3, "balance constraint ignored");
                    ++count;
                }
            }
        }
    }
    check(count == 420, "all labeled reduced states");
}

void full(const std::filesystem::path& path) {
    const auto policy = Policy::build(16);
    check(policy.baseline_net() == -600'123'513'880LL, "single-hand exact policy numerator");
    const auto baseline = solve(first, {}, true);
    check(baseline.count == completions && baseline == solve(first), "full oracle parity");
    const State swapped{first.players()[1], first.players()[0], first.flop()};
    check(solve(swapped).play_net()[0] == baseline.play_net()[1], "seat symmetry");
    check(solve(canonical(first)) == baseline, "suit invariance");
    const auto blind = casino_holdem::solve(casino_holdem::Visible{first.players()[0], first.flop()});
    const auto deck = casino_holdem::standard_deck();
    std::array<Card, 47> rest{};
    std::size_t next = 0;
    for (auto card : deck) {
        if (std::ranges::find(first.players()[0], card) == first.players()[0].end() &&
            std::ranges::find(first.flop(), card) == first.flop().end()) {
            rest[next++] = card;
        }
    }
    check(blind.rounds() == casino_holdem::completions &&
          blind.net() == policy.hidden_sum(first.players()[0], first.flop()) && next == 47,
          "hidden pair marginal oracle parity");
    check(completions * casino_holdem::choose(47, 2) ==
          blind.rounds() * casino_holdem::choose(43, 2), "hidden pair marginal multiplicity");
    policy.save(path);
    const auto restored = Policy::load(path);
    check(restored.hidden_sum(first.players()[0], first.flop()) == blind.net(), "policy round trip");
    const auto visible = DecisionView{{first.players()[0], first.players()[1]}, first.flop(), {1, 1}};
    const auto swapped_view = DecisionView{{swapped.players()[0], swapped.players()[1]}, swapped.flop(), {1, 1}};
    const auto action = restored.informed(visible);
    check(restored.informed(swapped_view) == ((action & 1U) << 1 | (action >> 1)), "policy seat swap");
    const auto one = simulate(restored, 10'000, 42);
    check(one == simulate(restored, 10'000, 42), "integer stream parity");
    check(one.metrics[0].net.sum == 2 * one.metrics[4].net.sum, "same deal stake scaling");
    for (const auto& row : one.metrics) {
        std::uint64_t total = 0;
        for (const auto& counts : row.joint) {
            total += std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
        }
        check(total == one.rounds, "joint histogram total");
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view{argv[1]} == "reduced") {
            reduced();
        } else if (argc == 3 && std::string_view{argv[1]} == "full") {
            full(argv[2]);
        } else {
            rules();
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
