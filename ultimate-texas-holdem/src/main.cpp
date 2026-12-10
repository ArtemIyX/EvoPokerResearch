#include "ultimate_texas_holdem/exact_run.hpp"
#include "ultimate_texas_holdem/flop.hpp"
#include "ultimate_texas_holdem/river.hpp"
#include "ultimate_texas_holdem/rules.hpp"
#include "ultimate_texas_holdem/simulation.hpp"
#include "ultimate_texas_holdem/simulation_report.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <locale>
#include <numeric>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

namespace {

using namespace ultimate_texas_holdem;
using Arguments = std::span<char* const>;
constexpr std::array<std::string_view, 5> action_names{"fold", "1x", "2x", "3x", "4x"};

void print_help() {
    std::cout << "Usage:\n"
              << "  ultimate_texas_holdem solve --street river --hole H1 H2 --board B1 B2 B3 B4 B5\n"
              << "  ultimate_texas_holdem solve --street flop --hole H1 H2 --board F1 F2 F3 [--exact-dir DIR]\n"
              << "  ultimate_texas_holdem solve --street preflop --hole H1 H2 --exact-dir DIR\n"
              << "  ultimate_texas_holdem exact --output-dir DIR [--workers N] [--max-new-partitions N]\n"
              << "  ultimate_texas_holdem frequencies --output-dir DIR\n"
              << "  ultimate_texas_holdem simulate --policy-dir DIR --rounds N --seed N [--workers N] [--output-dir DIR]\n"
              << "  ultimate_texas_holdem validate-deal --hole H1 H2 --dealer D1 D2 --board B1 B2 B3 B4 B5\n"
              << "  ultimate_texas_holdem settle --hole H1 H2 --dealer D1 D2 --board B1 B2 B3 B4 B5"
                 " --action fold|1x|2x|3x|4x [--trips]\n";
}

struct Options {
    std::optional<Hole> hole;
    std::optional<Hole> dealer;
    std::span<char* const> board_cards;
    std::optional<Action> action;
    std::optional<Street> street;
    std::filesystem::path exact_directory;
    ExactOptions exact;
    std::optional<unsigned> workers;
    std::optional<std::uint64_t> rounds;
    std::optional<std::uint64_t> seed;
    bool trips = false;
};

std::string_view next_value(Arguments& args) {
    if (args.empty() || std::string_view{args.front()}.starts_with("--")) {
        throw std::invalid_argument("missing option value");
    }
    const std::string_view value{args.front()};
    args = args.subspan(1);
    return value;
}

template <std::size_t N>
std::array<Card, N> read_cards(Arguments& args, bool present) {
    if (present) {
        throw std::invalid_argument("duplicate card option");
    }
    std::array<Card, N> cards;
    for (auto& card : cards) {
        card = parse_card(next_value(args));
    }
    return cards;
}

template <typename Number>
Number read_unsigned(std::string_view value, bool allow_zero = false) {
    Number result{};
    const auto* end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end || (!allow_zero && result == 0)) {
        throw std::invalid_argument(allow_zero ? "expected an unsigned integer" : "expected a positive integer");
    }
    return result;
}

Street read_street(std::string_view value) {
    if (value == "preflop") return Street::preflop;
    if (value == "flop") return Street::flop;
    if (value == "river") return Street::river;
    throw std::invalid_argument("expected street preflop, flop or river");
}

Options parse_options(std::string_view command, Arguments args) {
    Options out;
    const bool run = command == "simulate" || command == "exact";
    const bool frequencies = command == "frequencies";
    while (!args.empty()) {
        const std::string_view flag{args.front()};
        args = args.subspan(1);
        if (flag == "--hole" && !run && !frequencies) {
            out.hole = read_cards<2>(args, out.hole.has_value());
        } else if (flag == "--board" && !run && !frequencies && out.board_cards.empty()) {
            const auto board_start = args;
            static_cast<void>(next_value(args));
            while (!args.empty() && !std::string_view{args.front()}.starts_with("--")) {
                args = args.subspan(1);
            }
            out.board_cards = board_start.first(board_start.size() - args.size());
        } else if (flag == "--dealer" && (command == "settle" || command == "validate-deal")) {
            out.dealer = read_cards<2>(args, out.dealer.has_value());
        } else if (flag == "--street" && command == "solve" && !out.street) {
            out.street = read_street(next_value(args));
        } else if (flag == "--exact-dir" && command == "solve" && out.exact_directory.empty()) {
            out.exact_directory = next_value(args);
        } else if (flag == "--policy-dir" && command == "simulate" && out.exact_directory.empty()) {
            out.exact_directory = next_value(args);
        } else if (flag == "--rounds" && command == "simulate" && !out.rounds) {
            out.rounds = read_unsigned<std::uint64_t>(next_value(args));
        } else if (flag == "--seed" && command == "simulate" && !out.seed) {
            out.seed = read_unsigned<std::uint64_t>(next_value(args), true);
        } else if (flag == "--output-dir" && (run || frequencies) && out.exact.output.empty()) {
            out.exact.output = next_value(args);
        } else if (flag == "--workers" && run && !out.workers) {
            out.workers = read_unsigned<unsigned>(next_value(args));
            out.exact.workers = *out.workers;
        } else if (flag == "--max-new-partitions" && command == "exact" && !out.exact.limit) {
            out.exact.limit = read_unsigned<unsigned>(next_value(args));
        } else if (flag == "--action" && command == "settle" && !out.action) {
            const auto value = next_value(args);
            constexpr std::array<Action, 5> choices{Action::fold, Action::play_1x, Action::play_2x,
                                                    Action::play_3x, Action::play_4x};
            const auto match = std::ranges::find(action_names, value);
            if (match == action_names.end()) {
                throw std::invalid_argument("expected terminal action fold, 1x, 2x, 3x or 4x");
            }
            out.action = choices[static_cast<std::size_t>(match - action_names.begin())];
        } else if (flag == "--trips" && command == "settle" && !out.trips) {
            out.trips = true;
        } else {
            throw std::invalid_argument("unknown or duplicate option");
        }
    }

    if (command == "exact" || frequencies) {
        if (out.exact.output.empty()) throw std::invalid_argument("missing --output-dir");
        return out;
    }
    if (command == "simulate") {
        if (out.exact_directory.empty() || !out.rounds || !out.seed) {
            throw std::invalid_argument("simulation requires --policy-dir, --rounds and --seed");
        }
        return out;
    }
    if (!out.hole || (command == "solve" && !out.street) ||
        (command != "solve" && !out.dealer) || (command == "settle" && !out.action)) {
        throw std::invalid_argument("missing required option");
    }
    if (out.street == Street::preflop) {
        if (out.exact_directory.empty() || !out.board_cards.empty()) {
            throw std::invalid_argument("preflop requires --exact-dir and two hole cards");
        }
    } else {
        const auto cards = out.street == Street::flop ? 3U : 5U;
        if (out.board_cards.size() != cards || (out.street != Street::flop && !out.exact_directory.empty())) {
            throw std::invalid_argument("wrong board size or unexpected --exact-dir");
        }
    }
    return out;
}

void print(const Settlement& result) {
    std::cout << "Dealer qualifies: " << (result.dealer_qualified ? "yes" : "no")
              << "\nWager,Net half-Ante units,Staked half-Ante units\n";
    const auto row = [](std::string_view name, const Wager& wager) {
        std::cout << name << ',' << wager.net << ',' << wager.stake << '\n';
    };
    row("Ante", result.ante);
    row("Blind", result.blind);
    row("Play", result.play);
    row("Trips", result.trips);
    std::cout << "Main net half-Ante units: " << result.main_net()
              << "\nMain staked half-Ante units: " << result.main_stake()
              << "\nTotal net half-Ante units: " << result.net()
              << "\nTotal staked half-Ante units: " << result.stake() << '\n';
}

void print(const RiverResult& result) {
    std::cout << std::fixed << std::setprecision(9)
              << "Dealer pairs: " << result.dealer_pairs
              << "\nBest river action: " << (result.play() ? "Play 1x" : "Fold")
              << "\nPlay 1x minus Fold EV per Ante: "
              << static_cast<double>(result.by_play[1].net - result.by_play[0].net) / (2 * result.dealer_pairs)
              << '\n';

    for (std::size_t play = 0; play < result.by_play.size(); ++play) {
        const auto& row = result.by_play[play];
        std::cout << (play == 0 ? "Fold" : action_names[play])
                  << " EV per Ante: " << static_cast<double>(row.net) / (2 * result.dealer_pairs)
                  << "\n  Net sum (half-Ante): " << row.net
                  << "\n  Stake sum (half-Ante): " << row.stake
                  << "\n  Outcomes (fold/win/loss/tie):";
        for (const auto count : row.outcomes) {
            std::cout << ' ' << count;
        }
        std::cout << "\n  Qualified outcomes (fold/win/loss/tie):";
        for (const auto count : row.qualified_outcomes) {
            std::cout << ' ' << count;
        }
        std::cout << '\n';
        std::cout << "  Net payoff counts (half-Ante):";
        for (const auto& [payoff, count] : row.payoffs) {
            std::cout << ' ' << payoff << '=' << count;
        }
        std::cout << '\n';
    }
}

void print(const FlopDecision& result) {
    const auto expected = static_cast<double>(result.completions) * ante_units;
    std::cout << std::fixed << std::setprecision(9)
              << "Flop completions: " << result.completions
              << "\nBest flop action: " << (result.play() ? "Play 2x" : "Check")
              << "\nCheck EV per Ante: " << result.check.net / expected
              << "\nPlay 2x EV per Ante: " << result.play_2x.net / expected << '\n';
}

void write_frequencies(const std::filesystem::path& directory) {
    constexpr std::array<std::string_view, casino_holdem::category_names.size()> keys{
        "high_card", "pair", "two_pair", "trips", "straight", "flush", "full_house",
        "quads", "straight_flush", "royal_flush"};
    const auto counts = casino_holdem::hand_frequencies();
    const auto total = std::accumulate(counts.begin(), counts.end(), std::uint64_t{});
    if (total != casino_holdem::choose(casino_holdem::deck_size, 7)) {
        throw std::logic_error("seven-card frequency coverage did not reconcile");
    }
    std::filesystem::create_directories(directory);
    std::ofstream out(directory / "exact-hand-frequencies.csv");
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.imbue(std::locale::classic());
    out << "schema,ruleset,method,rank,count,total\n";
    for (std::size_t rank = 0; rank < keys.size(); ++rank) {
        out << "1," << ruleset << ",enumerated_seven_card," << keys[rank]
            << ',' << counts[rank] << ',' << total << '\n';
    }
    out.close();
    std::cout << "Exact seven-card hands: " << total << '\n';
}

void run_simulation(const Options& options) {
    const auto load_start = std::chrono::steady_clock::now();
    const auto policy = ExactPolicy::load(options.exact_directory);
    const auto load_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - load_start).count();
    const auto& exact = policy.benchmark();
    const ExactSimulationBaseline baseline{std::string{exact.configuration}, exact.rounds,
                                          exact.net_half_ante, exact.stake_half_ante};
    const auto start = std::chrono::steady_clock::now();
    const auto sample = simulate(policy, *options.rounds, *options.seed, options.exact.workers);
    const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    print_simulation_report(std::cout, sample, baseline, options.exact.workers);
    std::cout << "Policy load seconds: " << load_seconds << '\n'
              << "Simulation wall seconds: " << seconds << '\n';
    if (!options.exact.output.empty()) {
        write_simulation_report(options.exact.output, sample, baseline, options.exact.workers);
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
            print_help();
            return 0;
        }
        const std::string_view command{argv[1]};
        if (command != "solve" && command != "validate-deal" && command != "settle" &&
            command != "exact" && command != "simulate" && command != "frequencies") {
            throw std::invalid_argument("unknown command, see --help");
        }
        auto options = parse_options(command, Arguments{argv + 2, static_cast<std::size_t>(argc - 2)});
        if (command == "exact") {
            run_exact(options.exact, std::cout);
        } else if (command == "frequencies") {
            write_frequencies(options.exact.output);
        } else if (command == "simulate") {
            run_simulation(options);
        } else if (options.street == Street::preflop) {
            print_preflop(options.exact_directory, *options.hole, std::cout);
        } else if (options.street == Street::flop) {
            const FlopView view{*options.hole, read_cards<3>(options.board_cards, false)};
            if (options.exact_directory.empty()) {
                print(solve_flop(view));
            } else {
                const auto policy = ExactPolicy::load(options.exact_directory);
                std::cout << "Saved flop action: " << (policy.flop(view) == Action::play_2x ? "Play 2x" : "Check") << '\n';
            }
        } else if (options.street == Street::river) {
            print(solve_river(RiverView{*options.hole, read_cards<5>(options.board_cards, false)}));
        } else {
            const Deal deal{*options.hole, *options.dealer, read_cards<5>(options.board_cards, false)};
            if (command == "validate-deal") {
                std::cout << "Valid Ultimate Texas Holdem deal\n";
            } else {
                print(settle(deal, *options.action, options.trips));
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 2;
    }
}
