#include "caribbean_stud_poker/deal.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

using namespace caribbean_stud_poker;

constexpr FiveCards player{Card{51}, Card{0}, Card{13}, Card{12}, Card{26}};
constexpr Card upcard{39};
constexpr FourCards hidden{Card{43}, Card{1}, Card{40}, Card{4}};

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

void test_cards()
{
    const Card lowest{0};
    const Card highest{51};
    check(lowest.id() == 0 && lowest.rank() == 2 && lowest.suit() == 0, "lowest card ID");
    check(highest.id() == 51 && highest.rank() == 14 && highest.suit() == 3, "highest card ID");

    for (unsigned id = 0; id < Card::deck_size; ++id) {
        const Card card{id};
        check(13 * card.suit() + card.rank() - 2 == id, "card identity round trip");
    }

    check_invalid([] { static_cast<void>(Card{52}); }, "card ID 52 accepted");
    check_invalid([] { static_cast<void>(Card{256}); }, "card ID truncated before validation");
    check_invalid([] { static_cast<void>(Card{std::numeric_limits<unsigned>::max()}); },
                  "maximum unsigned card ID accepted");
}

void test_deal()
{
    const Deal deal{player, upcard, hidden};
    const auto visible = deal.visible_state();
    check(visible.player() == FiveCards{Card{0}, Card{12}, Card{13}, Card{26}, Card{51}},
          "player hand must retain its cards in canonical order");
    check(visible.dealer_upcard() == upcard, "dealer upcard must retain its designated role");
    check(deal.dealer_hidden() == FourCards{Card{1}, Card{4}, Card{40}, Card{43}},
          "hidden hand must retain its cards in canonical order");

    const VisibleState reordered{
        FiveCards{Card{26}, Card{51}, Card{13}, Card{12}, Card{0}}, upcard
    };
    check(visible == reordered, "player card order changed the decision input");

    const Deal different_hidden{player, upcard, FourCards{Card{2}, Card{3}, Card{7}, Card{8}}};
    check(different_hidden.visible_state() == visible, "hidden cards changed the decision input");
    const Deal different_upcard{player, Card{43}, FourCards{Card{39}, Card{1}, Card{40}, Card{4}}};
    check(different_upcard.visible_state() != visible, "decision input lost upcard identity");
}

void test_duplicates()
{
    auto repeated_player = player;
    repeated_player[0] = repeated_player[1];
    check_invalid([&] { static_cast<void>(VisibleState{repeated_player, upcard}); },
                  "duplicate inside player hand accepted");
    check_invalid([] { static_cast<void>(VisibleState{player, player[0]}); },
                  "player and upcard overlap accepted");

    auto repeated_hidden = hidden;
    repeated_hidden[0] = repeated_hidden[1];
    check_invalid([&] { static_cast<void>(Deal{player, upcard, repeated_hidden}); },
                  "duplicate inside hidden hand accepted");
    check_invalid([] { static_cast<void>(Deal{player, hidden[0], hidden}); },
                  "upcard and hidden hand overlap accepted");

    auto overlapping_hidden = hidden;
    overlapping_hidden[0] = player[0];
    check_invalid([&] { static_cast<void>(Deal{player, upcard, overlapping_hidden}); },
                  "player and hidden hand overlap accepted");
}

} // namespace

int main()
{
    try {
        test_cards();
        test_deal();
        test_duplicates();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
