#include "ultimate_texas_holdem/flop.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace ultimate_texas_holdem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename... Names>
auto cards(Names... names) {
    return std::array{parse_card(names)...};
}

void check_totals(const RiverActionTotals& result, std::uint64_t expected) {
    require(std::accumulate(result.outcomes.begin(), result.outcomes.end(), std::uint64_t{0}) == expected,
            "outcome counts must reconcile");
    std::uint64_t observed = 0;
    std::int64_t net = 0;
    for (const auto& [payoff, count] : result.payoffs) {
        observed += count;
        net += payoff * static_cast<std::int64_t>(count);
    }
    require(observed == expected && net == result.net, "payoff histogram must reconcile");
}

void check_row(const FlopDecision& row) {
    check_totals(row.check, row.completions);
    check_totals(row.play_2x, row.completions);
    check_totals(row.play_3x, row.completions);
    check_totals(row.play_4x, row.completions);
    require(row.play_2x.stake == 8 * row.completions, "2x stake");
    require(row.play_3x.stake == 10 * row.completions, "3x stake");
    require(row.play_4x.stake == 12 * row.completions, "4x stake");
    const auto folds = row.check.outcomes[static_cast<std::size_t>(Outcome::fold)];
    require(row.check.stake == 4 * folds + 6 * (row.completions - folds), "Check uses river distribution");
    const auto win = row.play_2x.outcomes[static_cast<std::size_t>(Outcome::win)];
    const auto loss = row.play_2x.outcomes[static_cast<std::size_t>(Outcome::loss)];
    const auto slope = 2 * (static_cast<std::int64_t>(win) - static_cast<std::int64_t>(loss));
    require(row.play_4x.net - row.play_3x.net == slope && row.play_3x.net - row.play_2x.net == slope,
            "earlier commitment EV slope follows showdown win/loss counts");
}

void reduced_deck() {
    const auto deck = cards("As", "Ad", "Kc", "2d", "3h", "Qh", "Js", "Tc", "5h", "4h", "7d");
    const auto flop = cards("As", "Ad", "Kc");
    const auto rows = count_flop(flop, deck);
    require(rows.size() == 28, "reduced deck covers every legal hole pair");
    for (const auto& row : rows) {
        require(row.completions == 90, "reduced deck has 15 runouts times six dealer pairs");
        require(row == solve_flop(FlopView{row.player, flop}, deck), "batch must match direct river oracle");
        check_row(row);
    }

    const auto player = cards("2d", "3h");
    const auto runout = cards("Qh", "Js", "Tc", "5h", "4h", "7d");
    std::int64_t clairvoyant = 0;
    for (std::size_t x = 0; x + 1 < runout.size(); ++x) {
        for (auto y = x + 1; y < runout.size(); ++y) {
            const auto river = solve_river(RiverView{player, {flop[0], flop[1], flop[2], runout[x], runout[y]}}, deck);
            for (const auto& [payoff, count] : river.by_play[1].payoffs) {
                clairvoyant += std::max(payoff, fold_net) * static_cast<std::int64_t>(count);
            }
        }
    }
    const auto visible = solve_flop(FlopView{player, flop}, deck);
    require(clairvoyant > visible.check.net, "choosing after learning dealer cards would inflate EV");
}

void full_deck() {
    const auto flop = cards("Qc", "9s", "7d");
    const auto rows = count_flop(flop);
    require(rows.size() == 1176, "full deck covers all hole pairs off the flop");
    for (const auto& row : rows) {
        require(row.completions == 1'070'190, "full deck has 1081 runouts times 990 dealer pairs");
        check_row(row);
    }
    for (auto player : {cards("As", "Ks"), cards("3c", "2d")}) {
        std::ranges::sort(player);
        const auto row = std::ranges::find(rows, player, &FlopDecision::player);
        require(row != rows.end(), "missing legal hole pair");
        require(*row == solve_flop(FlopView{player, flop}), "full deck count differs from river oracle");
    }
}

void minimum_deck() {
    const auto flop = cards("As", "Ks", "Qs");
    const auto deck = cards("2c", "Js", "As", "Ks", "Qs", "4d", "Ts", "5h", "3c");
    const auto rows = count_flop(flop, deck);
    require(rows.size() == 15, "nine-card deck has 15 legal hole pairs");
    for (const auto& row : rows) {
        require(row.completions == 6, "nine-card deck has six runout/dealer assignments");
        require(row == solve_flop(FlopView{row.player, flop}, deck), "minimum deck differs from the direct oracle");
        check_row(row);
    }
}

void input_validation() {
    const auto deck = cards("As", "Ad", "Kc", "2d", "3h", "Qh", "Js", "Tc", "5h");
    const auto flop = cards("As", "Ad", "Kc");
    const auto rejects = [](auto callback) {
        try {
            callback();
        } catch (const std::invalid_argument&) {
            return;
        }
        throw std::runtime_error("invalid deck accepted");
    };
    rejects([&] { (void)count_flop(flop, std::span{deck}.subspan(1)); });
    rejects([&] { (void)count_flop(cards("As", "As", "Kc"), deck); });
    rejects([&] { (void)solve_flop(FlopView{cards("2d", "4c"), flop}, deck); });
    auto duplicate = deck;
    duplicate.back() = duplicate.front();
    rejects([&] { (void)count_flop(flop, duplicate); });
}

} // namespace

int main() {
    try {
        reduced_deck();
        full_deck();
        minimum_deck();
        input_validation();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
