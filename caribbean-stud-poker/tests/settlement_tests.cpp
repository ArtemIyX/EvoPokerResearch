#include "caribbean_stud_poker/settlement.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

using namespace caribbean_stud_poker;

enum Suit { clubs, diamonds, hearts, spades };

constexpr Card card(unsigned rank, Suit suit)
{
    return Card{13U * suit + rank - 2};
}

constexpr FiveCards ace_king{
    card(14, clubs), card(13, diamonds), card(4, hearts), card(3, spades), card(2, clubs),
};
constexpr FiveCards ace_queen{
    card(14, clubs), card(12, diamonds), card(11, hearts), card(10, spades), card(9, clubs),
};
constexpr FiveCards dealer_pair{
    card(2, diamonds), card(2, hearts), card(5, diamonds), card(7, diamonds), card(9, diamonds),
};
constexpr FiveCards better_ace_king{
    card(14, spades), card(13, spades), card(12, hearts), card(6, clubs), card(2, spades),
};
constexpr FiveCards royal_draw{
    card(14, clubs), card(13, clubs), card(12, clubs), card(11, clubs), card(2, diamonds),
};

Deal make_deal(const FiveCards& player, const FiveCards& dealer)
{
    return {player, dealer[0], {dealer[1], dealer[2], dealer[3], dealer[4]}};
}

void check(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<typename Call>
void check_invalid(Call call, const char* message)
{
    try {
        call();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(message);
}

void test_qualification()
{
    check(dealer_qualifies(evaluate_five(ace_king)), "lowest ace-king must qualify");
    check(!dealer_qualifies(evaluate_five(ace_queen)), "highest ace-queen must not qualify");
    check(dealer_qualifies(evaluate_five(dealer_pair)), "pair of twos must qualify");
}

struct PaytableFixture {
    HandCategory category;
    FiveCards player;
    Card bonus_upcard;
    int play_net_per_unit;
    int bonus_net_per_unit;
};

constexpr std::array<PaytableFixture, 10> paytable_fixtures{{
    {HandCategory::high_card, better_ace_king, card(8, hearts), 1, -1},
    {HandCategory::pair,
     {card(8, clubs), card(8, diamonds), card(14, clubs), card(4, clubs), card(6, hearts)},
     card(10, spades), 1, -1},
    {HandCategory::two_pair,
     {card(8, clubs), card(8, diamonds), card(4, clubs), card(4, diamonds), card(14, clubs)},
     card(10, spades), 2, -1},
    {HandCategory::three_of_a_kind,
     {card(8, clubs), card(8, diamonds), card(8, hearts), card(4, clubs), card(14, spades)},
     card(10, spades), 3, 7},
    {HandCategory::straight,
     {card(4, clubs), card(5, clubs), card(6, diamonds), card(7, hearts), card(8, spades)},
     card(12, diamonds), 5, 10},
    {HandCategory::flush,
     {card(14, clubs), card(11, clubs), card(8, clubs), card(4, clubs), card(2, clubs)},
     card(7, hearts), 7, 15},
    {HandCategory::full_house,
     {card(8, clubs), card(8, diamonds), card(8, hearts), card(4, clubs), card(4, diamonds)},
     card(10, spades), 10, 20},
    {HandCategory::four_of_a_kind,
     {card(8, clubs), card(8, diamonds), card(8, hearts), card(8, spades), card(14, clubs)},
     card(12, spades), 25, 100},
    {HandCategory::straight_flush,
     {card(4, clubs), card(5, clubs), card(6, clubs), card(7, clubs), card(8, clubs)},
     card(13, diamonds), 50, 200},
    {HandCategory::royal_flush,
     {card(14, clubs), card(13, clubs), card(12, clubs), card(11, clubs), card(10, clubs)},
     card(2, diamonds), 100, 1000},
}};

void test_paytables()
{
    for (const auto& fixture : paytable_fixtures) {
        const auto& dealer = fixture.category == HandCategory::high_card ? ace_king : dealer_pair;
        const auto result = settle(make_deal(fixture.player, dealer), Action::play);
        check(result.outcome == MainOutcome::player_win && result.dealer_qualifies,
              "paytable fixture must win a qualifying showdown");
        check(result.ante.stake == 1 && result.ante.net == 1, "winning Ante payout");
        check(result.play.stake == 2 && result.play.net == 2 * fixture.play_net_per_unit,
              "winning Play payout by category");
        check(result.main_net() == 1 + 2 * fixture.play_net_per_unit &&
                  result.total_net() == result.main_net() && result.total_stake() == 3,
              "total main payout and stake");
        check(result.bonus.stake == 0 && result.bonus.net == 0, "Bonus disabled by default");

        const VisibleState visible{fixture.player, fixture.bonus_upcard};
        check(evaluate_bonus(visible).category == fixture.category, "Bonus fixture category");
        const auto bonus = settle_bonus(visible);
        check(bonus.stake == 1 && bonus.net == fixture.bonus_net_per_unit,
              "Bonus payout by category");
    }
}

void test_main_outcomes()
{
    const auto strong_dealer = make_deal(better_ace_king, dealer_pair);
    const auto lost = settle(strong_dealer, Action::play);
    check(lost.outcome == MainOutcome::dealer_win && lost.dealer_qualifies, "dealer wins");
    check(lost.ante.net == -1 && lost.play.stake == 2 && lost.play.net == -2 &&
              lost.main_net() == -3 && lost.total_stake() == 3,
          "loss deducts both stakes");

    const auto folded = settle(strong_dealer, Action::fold);
    check(folded.outcome == MainOutcome::folded && folded.dealer_qualifies,
          "fold keeps actual dealer qualification");
    check(folded.ante.stake == 1 && folded.ante.net == -1 && folded.play.stake == 0 &&
              folded.play.net == 0 && folded.main_net() == -1 && folded.total_stake() == 1,
          "fold deducts only the Ante");

    constexpr FiveCards tied_ace_king{
        card(14, hearts), card(13, clubs), card(4, spades), card(3, diamonds), card(2, diamonds),
    };
    const auto push = settle(make_deal(ace_king, tied_ace_king), Action::play);
    check(push.outcome == MainOutcome::tie && push.dealer_qualifies, "qualifying hands tie");
    check(push.ante.stake == 1 && push.play.stake == 2 && push.total_stake() == 3 &&
              push.ante.net == 0 && push.play.net == 0 && push.main_net() == 0,
          "tie pushes both wagers");

    constexpr FiveCards tied_ace_queen{
        card(14, spades), card(12, hearts), card(11, diamonds), card(10, hearts), card(9, diamonds),
    };
    const auto unqualified = make_deal(ace_queen, tied_ace_queen);
    const auto played = settle(unqualified, Action::play);
    check(played.outcome == MainOutcome::dealer_unqualified && !played.dealer_qualifies,
          "nonqualification takes precedence over equal ranks");
    check(played.ante.net == 1 && played.play.stake == 2 && played.play.net == 0 &&
              played.main_net() == 1, "unqualified dealer pays Ante and pushes Play");
    const auto folded_unqualified = settle(unqualified, Action::fold);
    check(folded_unqualified.outcome == MainOutcome::folded &&
              !folded_unqualified.dealer_qualifies && folded_unqualified.main_net() == -1,
          "fold takes precedence over nonqualification");

    const auto royal_player = make_deal(paytable_fixtures.back().player, tied_ace_queen);
    const auto unpaid_royal = settle(royal_player, Action::play);
    check(unpaid_royal.outcome == MainOutcome::dealer_unqualified &&
              unpaid_royal.main_net() == 1, "unqualified dealer pushes even a royal flush's Play");
}

void test_bonus_independence()
{
    const Card upcard = card(10, clubs);
    const Deal qualifying{
        royal_draw, upcard, {card(10, diamonds), card(4, hearts), card(7, spades), card(12, diamonds)},
    };
    const Deal unqualified{
        royal_draw, upcard, {card(2, hearts), card(4, diamonds), card(7, spades), card(12, diamonds)},
    };
    check(evaluate_five(royal_draw).category == HandCategory::high_card, "royal draw is ace-king");
    check(evaluate_bonus(qualifying.visible_state()).category == HandCategory::royal_flush,
          "dealer upcard completes Bonus royal flush");

    const auto folded = settle(qualifying, Action::fold, {.ante = 3, .bonus = 4});
    const auto played = settle(qualifying, Action::play, {.ante = 3, .bonus = 4});
    const auto different_hidden = settle(unqualified, Action::play, {.ante = 3, .bonus = 4});
    check(folded.bonus.stake == 4 && folded.bonus.net == 4000 &&
              folded.total_net() == 3997 && folded.total_stake() == 7,
          "Bonus pays on a fold and contributes to total net and stake");
    check(played.bonus.net == 4000 && played.outcome == MainOutcome::dealer_win &&
              played.main_net() == -9 && played.total_stake() == 13,
          "Bonus independent of a dealer win");
    check(different_hidden.bonus.net == 4000 &&
              different_hidden.outcome == MainOutcome::dealer_unqualified,
          "Bonus independent of the dealer's hidden cards and qualification");

    const Deal only_hidden_completes{
        royal_draw, card(9, spades), {upcard, card(2, hearts), card(4, diamonds), card(7, spades)},
    };
    check(settle(only_hidden_completes, Action::fold, {.bonus = 1}).bonus.net == -1,
          "a hidden dealer card must never complete the Bonus");
}

void test_validation()
{
    const auto deal = make_deal(better_ace_king, dealer_pair);
    check_invalid([&] { static_cast<void>(settle(deal, Action::play, {.ante = 0})); },
                  "zero Ante accepted");
    check_invalid([&] { static_cast<void>(settle(deal, Action::fold, {.bonus = -1})); },
                  "negative Bonus stake accepted");
    check_invalid([&] { static_cast<void>(settle(deal, static_cast<Action>(99))); },
                  "invalid action accepted");
    check_invalid([] { static_cast<void>(bonus_net(static_cast<HandCategory>(99))); },
                  "invalid Bonus category accepted");
    check_invalid([] { static_cast<void>(play_multiplier(static_cast<HandCategory>(99))); },
                  "invalid Play category accepted");

    constexpr auto ante = std::numeric_limits<std::int32_t>::max();
    const auto royal = make_deal(paytable_fixtures.back().player, dealer_pair);
    const auto large = settle(royal, Action::play, {.ante = ante, .bonus = ante});
    check(large.play.stake == 2LL * ante && large.main_net() == 201LL * ante &&
              large.bonus.net == 1000LL * ante && large.total_net() == 1201LL * ante &&
              large.total_stake() == 4LL * ante,
          "valid stakes and payouts must not overflow 32-bit intermediates");
}

} // namespace

int main()
{
    try {
        test_qualification();
        test_paytables();
        test_main_outcomes();
        test_bonus_independence();
        test_validation();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
