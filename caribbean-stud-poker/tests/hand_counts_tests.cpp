#include "caribbean_stud_poker/hand_counts.hpp"
#include "caribbean_stud_poker/settlement.hpp"

#include <array>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace caribbean_stud_poker;

constexpr std::array<std::string_view, HandCounts{}.size()> category_names{
    "high card", "pair", "two pair", "three of a kind", "straight", "flush",
    "full house", "four of a kind", "straight flush", "royal flush",
};

void check(bool condition, std::string_view message)
{
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

void check_counts(const HandCounts& actual, const HandCounts& expected)
{
    for (std::size_t i = 0; i < actual.size(); ++i) {
        std::cout << category_names[i] << ": " << actual[i] << '\n';
        if (actual[i] != expected[i]) {
            throw std::runtime_error(std::string{category_names[i]} + " count mismatch: expected " +
                                     std::to_string(expected[i]));
        }
    }
}

void verify_five_card_counts()
{
    constexpr HandCounts expected{
        1'302'540, 1'098'240, 123'552, 54'912, 10'200, 5'108, 3'744, 624, 36, 4,
    };
    const auto result = count_five_card_hands();
    check_counts(result.categories, expected);

    const auto total = std::accumulate(result.categories.begin(), result.categories.end(),
                                       std::uint64_t{0});
    std::cout << "total: " << total << '\n'
              << "dealer qualifying: " << result.dealer_qualifying << '\n';
    check(total == 2'598'960, "five-card total must equal C(52, 5)");

    // Add every pair-or-better hand and the ace-king high-card hands.
    // Omit A-K-Q-J-T and subtract four flushes from each remaining rank set.
    constexpr auto ace_king_high = (165 - 1) * (1'024 - 4);
    check(result.dealer_qualifying == total - expected[0] + ace_king_high,
          "dealer qualifying count mismatch");
}

void check_all_upcards(const SixCards& cards, HandCategory category, int expected_net)
{
    const auto score = best_five_of_six(cards);
    check(score.category == category, "six-card sample category mismatch");

    for (std::size_t upcard = 0; upcard < cards.size(); ++upcard) {
        FiveCards player;
        std::size_t player_index = 0;
        for (std::size_t i = 0; i < cards.size(); ++i) {
            if (i != upcard) {
                player[player_index++] = cards[i];
            }
        }

        const VisibleState visible{player, cards[upcard]};
        check(evaluate_bonus(visible) == score, "Bonus score changed with the upcard choice");
        const auto wager = settle_bonus(visible, 1);
        check(wager.stake == 1 && wager.net == expected_net, "Bonus sample payout mismatch");
    }
}

void verify_bonus_counts()
{
    // Five-to-ten-card stud counts from https://wizardofodds.com/games/poker/.
    constexpr HandCounts expected{
        6'612'900, 9'730'740, 2'532'816, 732'160, 361'620, 205'792,
        165'984, 14'664, 1'656, 188,
    };
    const auto result = count_bonus_hands();
    check_counts(result.categories, expected);

    const auto losses = result.categories[0] + result.categories[1] + result.categories[2];
    std::cout << "Bonus losses: " << losses << '\n'
              << "total: " << result.outcomes << '\n'
              << "Bonus net EV: " << result.net_sum << '/' << result.outcomes << '\n';
    check(losses == 18'876'456, "Bonus losing outcomes mismatch");
    check(result.outcomes == 20'358'520, "Bonus total must equal C(52, 6)");
    check(result.net_sum == -1'742'976, "Bonus net return numerator mismatch");

    const auto outcomes = static_cast<std::int64_t>(result.outcomes);
    const auto gross = outcomes + result.net_sum;
    check((gross * 10'000 + outcomes / 2) / outcomes == 9'144,
          "Bonus RTP must round to Evolution's published 91.44%");

    check_all_upcards(SixCards{Card{51}, Card{47}, Card{18}, Card{48}, Card{49}, Card{50}},
                      HandCategory::royal_flush, 1'000);
    check_all_upcards(SixCards{Card{0}, Card{13}, Card{26}, Card{1}, Card{14}, Card{44}},
                      HandCategory::full_house, 20);
    check_all_upcards(SixCards{Card{0}, Card{13}, Card{1}, Card{14}, Card{3}, Card{44}},
                      HandCategory::two_pair, -1);
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        if (argc != 2) {
            throw std::invalid_argument("expected five or bonus");
        }
        const std::string_view mode{argv[1]};
        if (mode == "five") {
            verify_five_card_counts();
        } else if (mode == "bonus") {
            verify_bonus_counts();
        } else {
            throw std::invalid_argument("expected five or bonus");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
