#include "exact_cli.hpp"
#include "simulation_cli.hpp"

#include <charconv>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace {

using caribbean_stud_poker::Card;
using caribbean_stud_poker::Deal;
using caribbean_stud_poker::FiveCards;
using caribbean_stud_poker::FourCards;
using caribbean_stud_poker::VisibleState;
using caribbean_stud_poker::print_exact;
using caribbean_stud_poker::print_solve;
using caribbean_stud_poker::ruleset_id;
using caribbean_stud_poker::run_simulation_command;

void print_help()
{
    std::cout << "Caribbean Stud Poker\n"
                 "Ruleset: " << ruleset_id << '\n'
              << "Usage: caribbean_stud_poker [--help]\n"
                 "       caribbean_stud_poker validate-deal P1 P2 P3 P4 P5 UPCARD H1 H2 H3 H4\n"
                 "       caribbean_stud_poker solve P1 P2 P3 P4 P5 UPCARD\n"
                 "       caribbean_stud_poker exact [--policy-out PATH]\n"
                 "       caribbean_stud_poker simulate --policy-file PATH --rounds N --seed U64\n"
                 "Use distinct card IDs from 0 to 51. IDs run from deuce through ace in each suit.\n";
}

Card parse_card(std::string_view text)
{
    unsigned id = 0;
    const auto end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, id);
    if (error != std::errc{} || parsed != end) {
        throw std::invalid_argument("card ID must be a decimal integer in [0, 51]");
    }

    return Card{id};
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
        print_help();
        return 0;
    }

    const std::string_view command{argv[1]};
    if (command == "exact") {
        const bool writes_policy = argc == 4 && std::string_view{argv[2]} == "--policy-out" &&
            !std::string_view{argv[3]}.empty() && !std::string_view{argv[3]}.starts_with("--");
        if (argc != 2 && !writes_policy) {
            std::cerr << "exact accepts only --policy-out PATH. Run caribbean_stud_poker --help for usage.\n";
            return 2;
        }
        try {
            print_exact(writes_policy ? std::filesystem::path{argv[3]} : std::filesystem::path{});
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Exact analysis failed: " << error.what() << '\n';
            return 1;
        }
    }
    if (command == "simulate") {
        return run_simulation_command(argc, argv);
    }

    const bool solve = command == "solve";
    if (!solve && command != "validate-deal") {
        std::cerr << "Unknown command. Run caribbean_stud_poker --help for usage.\n";
        return 2;
    }

    const int card_count = solve ? 6 : 10;
    if (argc != card_count + 2) {
        std::cerr << command << " requires " << card_count
                  << " card IDs. Run caribbean_stud_poker --help for usage.\n";
        return 2;
    }

    try {
        const FiveCards player{
            parse_card(argv[2]), parse_card(argv[3]), parse_card(argv[4]),
            parse_card(argv[5]), parse_card(argv[6]),
        };
        const Card upcard = parse_card(argv[7]);
        if (solve) {
            print_solve(VisibleState{player, upcard});
            return 0;
        }
        const FourCards hidden{
            parse_card(argv[8]), parse_card(argv[9]),
            parse_card(argv[10]), parse_card(argv[11]),
        };
        static_cast<void>(Deal{player, upcard, hidden});
        std::cout << "Valid Caribbean Stud Poker deal (" << ruleset_id << ").\n";
        return 0;
    } catch (const std::invalid_argument& error) {
        std::cerr << (solve ? "Invalid visible state: " : "Invalid deal: ") << error.what() << '\n';
        return 2;
    }
}
