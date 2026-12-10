#include "casino_holdem/research.hpp"

#include <charconv>
#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>
#include <thread>

namespace {
using namespace casino_holdem;

template <typename Number> Number number(std::string_view value) {
    Number result = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        throw std::invalid_argument("expected an unsigned integer");
    }
    return result;
}

void print(const Totals& totals) {
    const auto rounds = static_cast<double>(totals.rounds());
    const auto net = static_cast<double>(totals.net());
    std::cout << std::fixed << std::setprecision(9)
              << "Rounds: " << totals.rounds() << "\nNet: " << totals.net()
              << "\nStakes: " << totals.stake()
              << "\nEV / Ante: " << net / rounds
              << "\nEdge / Ante: " << -100 * net / rounds << "%"
              << "\nEdge / total stakes: " << -100 * net / static_cast<double>(totals.stake()) << "%\n";
    for (std::size_t i = 0; i < outcome_names.size(); ++i) {
        std::cout << outcome_names[i] << ": " << totals.outcome[i] << '\n';
    }
    std::cout << "Nonqualifying net: " << totals.unqualified_net << "\nQualifying win net: "
              << totals.win_net << "\nPayoff bins:";
    for (std::size_t i = 0; i < returns.size(); ++i) {
        std::cout << ' ' << returns[i] << '=' << totals.payoff[i];
    }
    std::cout << '\n';
}

Run exact_run(const ExactResult& result) {
    Run run;
    run.totals = result.totals;
    run.disagreement = result.disagreement;
    run.hands = hand_frequencies();
    run.by_hole = result.by_hole;
    run.by_texture = result.by_texture;
    return run;
}

struct Options {
    unsigned workers{std::clamp(std::thread::hardware_concurrency(), 1U, 16U)};
    bool baseline{};
    std::filesystem::path policy;
    std::filesystem::path output;
    std::optional<std::uint64_t> rounds;
    std::optional<std::uint64_t> seed;
};

Options options(std::string_view command, int argc, char** argv) {
    Options result;
    std::vector<std::string_view> seen;
    for (int i = 2; i < argc; ++i) {
        const std::string_view flag{argv[i]};
        if (std::ranges::find(seen, flag) != seen.end()) {
            throw std::invalid_argument("duplicate option");
        }
        seen.push_back(flag);
        if (command == "exact" && flag == "--baseline") {
            result.baseline = true;
            continue;
        }
        if (i + 1 == argc || std::string_view{argv[i + 1]}.starts_with("--")) {
            throw std::invalid_argument("missing option value");
        }
        const std::string_view value{argv[++i]};
        if ((command == "exact" || command == "report") && flag == "--workers") {
            result.workers = number<unsigned>(value);
        } else if (command != "exact" && flag == "--seed") {
            result.seed = number<std::uint64_t>(value);
        } else if (command == "simulate" && flag == "--rounds") {
            result.rounds = number<std::uint64_t>(value);
        } else if ((command == "exact" && flag == "--policy-out") ||
                   (command != "exact" && flag == "--policy-file")) {
            result.policy = value;
        } else if (flag == "--output-dir") {
            result.output = value;
        } else {
            throw std::invalid_argument("invalid option for command");
        }
    }
    return result;
}
} // namespace

int main(int argc, char** argv) {
    using namespace casino_holdem;
    try {
        if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
            std::cout << "Casino Hold'em\n"
                      << "validate-deal PLAYER1 PLAYER2 FLOP1 FLOP2 FLOP3 DEALER1 DEALER2 TURN RIVER\n"
                      << "solve PLAYER1 PLAYER2 --flop FLOP1 FLOP2 FLOP3\n"
                      << "exact [--workers N] [--baseline] [--policy-out PATH] [--output-dir DIR]\n"
                      << "simulate --policy-file PATH --rounds N --seed N [--output-dir DIR]\n"
                      << "report --policy-file PATH --seed N --output-dir DIR [--workers N]\n"
                      << "profile-flop FLOP1 FLOP2 FLOP3 [--baseline]\n"
                      << "frequencies\n";
            return 0;
        }
        if (argc == 11 && std::string_view{argv[1]} == "validate-deal") {
            const Visible visible{{parse_card(argv[2]), parse_card(argv[3])},
                {parse_card(argv[4]), parse_card(argv[5]), parse_card(argv[6])}};
            const Deal deal{visible, {parse_card(argv[7]), parse_card(argv[8])},
                {parse_card(argv[9]), parse_card(argv[10])}};
            std::cout << "Valid Casino Hold'em deal\n";
            return 0;
        }
        const std::string_view cmd{argv[1]};
        if (argc == 8 && cmd == "solve" && std::string_view{argv[4]} == "--flop") {
            const Visible visible{{parse_card(argv[2]), parse_card(argv[3])},
                {parse_card(argv[5]), parse_card(argv[6]), parse_card(argv[7])}};
            const auto totals = solve(visible);
            print(totals);
            std::cout << "Fold EV / Ante: -1\nOptimal action: "
                      << (optimal_play(totals) ? "Play" : "Fold") << '\n';
            return 0;
        }
        if (cmd == "profile-flop" && (argc == 5 || (argc == 6 && std::string_view{argv[5]} == "--baseline"))) {
            FlopTiming timing;
            const auto rows = count_flop({parse_card(argv[2]), parse_card(argv[3]), parse_card(argv[4])},
                                         {}, argc == 6, &timing);
            std::cout << "Decision states: " << rows.size()
                      << "\nScoring seconds: " << timing.score_seconds
                      << "\nSorting seconds: " << timing.sort_seconds
                      << "\nCounting seconds: " << timing.count_seconds << '\n';
            return 0;
        }
        if (argc == 2 && cmd == "frequencies") {
            const auto counts = hand_frequencies();
            for (std::size_t i = 0; i < counts.size(); ++i) {
                std::cout << category_names[i] << ": " << counts[i] << '\n';
            }
            return 0;
        }
        if (cmd == "exact") {
            const auto opts = options(cmd, argc, argv);
            const auto start = std::chrono::steady_clock::now();
            const auto result = exact(opts.workers, opts.baseline);
            const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start);
            if (!opts.policy.empty()) {
                result.table.save(opts.policy);
            }
            if (!opts.output.empty()) {
                export_run(exact_run(result), opts.output, "exact");
            }
            std::cout << "Ruleset: " << ruleset << "\nWorkers: " << opts.workers
                      << "\nEnumeration seconds: " << elapsed.count()
                      << "\nEqual-EV states: " << result.tied_states
                      << "\nEqual-EV hole hands: " << result.tied_holes << '\n';
            for (std::size_t i = 0; i < result.totals.size(); ++i) {
                std::cout << '\n' << policy_names[i] << '\n';
                print(result.totals[i]);
                std::cout << "Disagreements: " << result.disagreement[i] << '\n';
            }
            return 0;
        }
        if (cmd == "simulate" || cmd == "report") {
            const auto opts = options(cmd, argc, argv);
            if (opts.policy.empty() || !opts.seed ||
                (cmd == "simulate" && !opts.rounds) || (cmd == "report" && opts.output.empty())) {
                throw std::invalid_argument("missing --policy-file, --seed, --rounds or --output-dir");
            }
            const auto table = PolicyTable::load(opts.policy);
            if (cmd == "report") {
                const auto result = exact(opts.workers);
                if (table != result.table) {
                    throw std::invalid_argument("supplied policy differs from exact result");
                }
                const std::array runs{simulate(table, 10'000, *opts.seed),
                                      simulate(table, 1'000'000, *opts.seed),
                                      simulate(table, 10'000'000, *opts.seed)};
                write_report(exact_run(result), runs, opts.output);
                std::cout << "Wrote report and data exports\n";
                return 0;
            }
            const auto start = std::chrono::steady_clock::now();
            const auto run = simulate(table, *opts.rounds, *opts.seed);
            const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start);
            if (!opts.output.empty()) {
                export_run(run, opts.output, "simulation-" + std::to_string(*opts.rounds));
            }
            std::cout << "Seed: " << *opts.seed << "\nSimulation seconds: " << elapsed.count() << '\n';
            for (std::size_t i = 0; i < run.totals.size(); ++i) {
                std::cout << '\n' << policy_names[i] << '\n';
                const auto& row = run.totals[i];
                print(row);
                const auto ev = ev_interval(row);
                const auto edge = stake_edge_interval(row);
                const auto paired = paired_interval(run.paired[i], row.rounds());
                if (row.rounds() > 1) {
                    std::cout << "EV SE: " << ev.se << "  95% CI: [" << ev.lower << ", " << ev.upper
                              << "]\nTotal-stake edge 95% CI: [" << 100 * edge.lower << "%, "
                              << 100 * edge.upper << "%]\nPaired EV gain: " << paired.estimate
                              << " [" << paired.lower << ", " << paired.upper << "]\n";
                }
            }
            return 0;
        }
        throw std::invalid_argument("run casino_holdem --help for usage");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
