#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using namespace caribbean_stud_poker;
using Category = HandCategory;

template <std::size_t N>
constexpr std::array<Card, N> cards(std::string_view ranks, std::string_view suits)
{
    std::array<Card, N> result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        const auto rank = std::string_view{"23456789TJQKA"}.find(ranks[i]);
        const auto suit = std::string_view{"cdhs"}.find(suits[i]);
        result[i] = Card{static_cast<unsigned>(13 * suit + rank)};
    }
    return result;
}

HandScore score(std::string_view ranks, std::string_view suits = "cdhsc")
{
    return evaluate_five(cards<5>(ranks, suits));
}

void check(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Call>
void check_invalid(Call call, const char* message)
{
    try {
        call();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(message);
}

void test_categories_and_rank_keys()
{
    const std::array scores{
        score("3AQKJ"), score("Q7QAJ"), score("KJKJ5"), score("TTT9A"),
        score("A2345"), score("J7Q42", "ccccc"), score("89998", "cdhsd"), score("7777A"),
        score("A2345", "ccccc"), score("KTAQJ", "ccccc"),
    };
    const std::array expected{
        HandScore{Category::high_card, {14, 13, 12, 11, 3}},
        HandScore{Category::pair, {12, 14, 11, 7}},
        HandScore{Category::two_pair, {13, 11, 5}},
        HandScore{Category::three_of_a_kind, {10, 14, 9}},
        HandScore{Category::straight, {5}},
        HandScore{Category::flush, {12, 11, 7, 4, 2}},
        HandScore{Category::full_house, {9, 8}},
        HandScore{Category::four_of_a_kind, {7, 14}},
        HandScore{Category::straight_flush, {5}},
        HandScore{Category::royal_flush, {14}},
    };

    for (std::size_t i = 0; i < scores.size(); ++i) {
        check(scores[i] == expected[i], "incorrect hand category or rank key");
        if (i > 0) {
            check(scores[i] > scores[i - 1], "incorrect category strength order");
        }
    }
}

void test_tie_breaks()
{
    check(score("AKJ83") > score("AKJ82"), "high card last kicker");
    check(score("AAKQJ") > score("KKQJT"), "pair rank");
    check(score("AAKQJ") > score("AAKQT"), "pair last kicker");
    check(score("AA223") > score("KKQQA"), "high pair first");
    check(score("AA334") > score("AA22K"), "low pair before kicker");
    check(score("AA33K") > score("AA33Q"), "two-pair kicker");
    check(score("KKK32") > score("QQQAK"), "trip rank before kickers");
    check(score("444A9") > score("444A8"), "three-of-a-kind last kicker");
    check(score("A2345") < score("23456"), "wheel versus six-high straight");
    check(score("TJQKA") > score("9TJQK"), "ace-high straight");
    check(score("QKA23").category == Category::high_card, "straight cannot wrap around ace");
    check(score("AKJ83", "ccccc") > score("AKJ82", "ddddd"), "flush last kicker");
    check(score("55522") > score("444AA"), "full-house trip rank before pair rank");
    check(score("555AA") > score("555KK"), "full-house pair tie-break");
    check(score("44442") > score("3333A"), "quads before kicker");
    check(score("4444A") > score("4444K"), "four-of-a-kind kicker");
    check(score("A2345", "ccccc") < score("23456", "ccccc"), "wheel versus six-high straight flush");
    check(score("AKJ82", "cdhsc") == score("AKJ82", "dhcsd"), "suit-neutral high-card tie");
    check(score("AKJ82", "ccccc") == score("AKJ82", "ddddd"), "suit-neutral flush tie");
    check(score("TJQKA", "ccccc") == score("AKQJT", "sssss"), "suit-neutral royal tie");
}

void test_best_of_six()
{
    auto input = cards<6>("AKQJ2T", "ccccdc");
    const auto expected = HandScore{Category::royal_flush, {14}};
    for (std::size_t i = 0; i < input.size(); ++i) {
        check(best_five_of_six(input) == expected, "best-of-six must try omitting every card");
        std::ranges::rotate(input, input.begin() + 1);
    }
    check(best_five_of_six(cards<6>("AKQJT2", "cccccd")) == expected,
          "best-of-six must also consider omitting the upcard");
    check(best_five_of_six(cards<6>("AAKKQQ", "cdcdcd")) == HandScore{Category::two_pair, {14, 13, 12}},
          "best-of-six must choose the highest matching kickers and pairs");
}

void test_invalid_cards()
{
    check_invalid([] { static_cast<void>(score("AAQJT", "ccccc")); },
                  "five-card evaluator accepted a duplicate");
    check_invalid([] { static_cast<void>(best_five_of_six(cards<6>("AKQJTA", "cccccc"))); },
                  "best-of-six evaluator accepted a duplicate");
}

} // namespace

int main()
{
    try {
        test_categories_and_rank_keys();
        test_tie_breaks();
        test_best_of_six();
        test_invalid_cards();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
