#include "ultimate_texas_holdem/river.hpp"

#include "casino_holdem/analysis.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string_view>

namespace {

using namespace ultimate_texas_holdem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

casino_holdem::Seven holding(const Hole& hole, const Board& board) {
    return {hole[0], hole[1], board[0], board[1], board[2], board[3], board[4]};
}

RiverResult direct(const RiverView& view, std::span<const Card> deck) {
    constexpr std::array actions{
        Action::fold, Action::play_1x, Action::play_2x, Action::play_3x, Action::play_4x};
    const auto visible = holding(view.player(), view.board());
    const auto seen = [&](Card card) {
        return std::ranges::find(visible, card) != visible.end();
    };
    const auto player = casino_holdem::rank_reference(visible);
    RiverResult result{};
    for (const Card first : deck) {
        for (const Card second : deck) {
            if (first >= second || seen(first) || seen(second)) {
                continue;
            }
            const auto dealer = casino_holdem::rank_reference(holding({first, second}, view.board()));
            ++result.dealer_pairs;
            for (std::size_t play = 0; play < actions.size(); ++play) {
                const auto row = settle_scores(player, dealer, actions[play]);
                const auto outcome = static_cast<std::size_t>(row.outcome);
                auto& totals = result.by_play[play];
                totals.net += row.main_net();
                totals.stake += row.main_stake();
                ++totals.outcomes[outcome];
                if (row.dealer_qualified) {
                    ++totals.qualified_outcomes[outcome];
                }
                ++totals.payoffs[row.main_net()];
            }
        }
    }
    return result;
}

void check_totals(const RiverResult& result) {
    for (std::size_t play = 0; play < result.by_play.size(); ++play) {
        const auto& row = result.by_play[play];
        require(std::accumulate(row.outcomes.begin(), row.outcomes.end(), std::uint64_t{0}) ==
                    result.dealer_pairs,
                "outcome count differs from dealer assignments");
        require(row.stake == (4 + 2 * play) * result.dealer_pairs, "incorrect amount staked");
        std::uint64_t observed = 0;
        std::int64_t net = 0;
        for (const auto& [payoff, count] : row.payoffs) {
            observed += count;
            net += payoff * static_cast<std::int64_t>(count);
        }
        require(observed == result.dealer_pairs, "payoff count differs from dealer assignments");
        require(net == row.net, "payoff histogram differs from net sum");
    }
    const auto& play_one = result.by_play[1];
    const auto slope = 2 * (static_cast<std::int64_t>(play_one.outcomes[static_cast<std::size_t>(Outcome::win)])
                        - static_cast<std::int64_t>(play_one.outcomes[static_cast<std::size_t>(Outcome::loss)]));
    for (std::size_t play = 2; play < result.by_play.size(); ++play) {
        require(result.by_play[play].net - result.by_play[play - 1].net == slope,
                "fixed Play-size EV slope differs from showdown counts");
    }
}

void reduced_deck() {
    const Hole player{parse_card("2d"), parse_card("3h")};
    const Board board{
        parse_card("As"), parse_card("Ad"), parse_card("Kc"), parse_card("Qh"), parse_card("Js")};
    const RiverView view(player, board);
    const std::array deck{
        parse_card("Tc"), board[4], player[1], parse_card("5h"), board[0], board[1],
        player[0], board[2], board[3], parse_card("4h")};
    const auto tie = solve_river(view, deck);
    require(tie == direct(view, deck), "reduced deck differs from direct settlement");
    require(tie.dealer_pairs == 3, "reduced deck should have exactly three legal pairs");
    require(tie.by_play[1].payoffs == std::map<int, std::uint64_t>{{-6, 2}, {0, 1}},
            "a ten makes two qualifying losses and the remaining pair ties on the board");
    require(tie.by_play[1].net == tie.by_play[0].net && !tie.play(), "exact EV tie must Fold");
    require(tie.by_play[0].qualified_outcomes[static_cast<std::size_t>(Outcome::fold)] == 3,
            "all three unseen dealers qualify even on Fold");
    check_totals(tie);

    const auto fold = solve_river(view, std::span{deck}.first(9));
    require(fold.by_play[1].net < fold.by_play[0].net && !fold.play(), "single qualifying loss must Fold");
    const auto win = solve_river(view, std::span{deck}.subspan(1));
    require(win.by_play[1].net == 0 && win.play(), "board-only tie must Play instead of losing Ante and Blind");
}

void full_deck() {
    const Hole player{parse_card("As"), parse_card("Ks")};
    const Board board{
        parse_card("Qs"), parse_card("Js"), parse_card("Ts"), parse_card("2h"), parse_card("4c")};
    const RiverView view(player, board);
    const auto deck = casino_holdem::standard_deck();
    const auto result = solve_river(view);
    require(result == direct(view, deck), "full-deck result differs from settlement for each dealer pair");
    require(result.dealer_pairs == full_river_dealer_pairs && result.play(), "royal must Play all 990 pairs");
    require(result.by_play[1].payoffs.contains(1002) && result.by_play[1].payoffs.contains(1004),
            "royal win must distinguish qualifying and unqualified dealer Ante");
    require(result.by_play[0].qualified_outcomes[static_cast<std::size_t>(Outcome::fold)] ==
                result.by_play[1].qualified_outcomes[static_cast<std::size_t>(Outcome::win)],
            "dealer qualification must be independent of choosing Fold or Play");
    check_totals(result);

    const auto permute = [](Card card) {
        return Card(13 * ((card.suit() + 1) % 4) + (card.rank() - 2));
    };
    Hole permuted_player{};
    Board permuted_board{};
    std::ranges::transform(player, permuted_player.begin(), permute);
    std::ranges::transform(board, permuted_board.begin(), permute);
    std::ranges::reverse(permuted_player);
    std::ranges::reverse(permuted_board);
    require(result == solve_river(RiverView(permuted_player, permuted_board)),
            "joint suit relabeling and role reordering must preserve exact totals");

    // On a dry board, a higher high-card may lose the Blind and Play without losing Ante.
    const auto high_view = RiverView({parse_card("3h"), parse_card("2d")},
                                    {parse_card("Ac"), parse_card("Ks"), parse_card("9h"),
                                     parse_card("7s"), parse_card("4c")});
    const auto high = solve_river(high_view);
    require(high == direct(high_view, deck) && !high.play(), "low holding and dry board must agree and Fold");
    require(high.by_play[1].payoffs.contains(-4), "unqualified dealer loss must push player's Ante");
    check_totals(high);
}

template <typename Operation>
void require_invalid(Operation operation, std::string_view message) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(std::string(message));
}

void invalid_deck() {
    const auto deck = casino_holdem::standard_deck();
    const RiverView view({deck[0], deck[1]}, {deck[2], deck[3], deck[4], deck[5], deck[6]});
    require_invalid([&] { (void)solve_river(view, std::span{deck}.first(8)); },
                    "only one unseen card should be rejected");
    require_invalid([&] { (void)solve_river(view, std::span{deck}.subspan(1)); },
                    "deck missing a visible card should be rejected");
    auto duplicate = deck;
    duplicate[51] = duplicate[50];
    require_invalid([&] { (void)solve_river(view, duplicate); }, "duplicate deck card should be rejected");
}

} // namespace

int main() {
    try {
        reduced_deck();
        full_deck();
        invalid_deck();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
