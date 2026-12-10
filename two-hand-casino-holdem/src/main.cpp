#include "two_hand/research.hpp"

#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <thread>

namespace {
using namespace two_hand;
using Clock = std::chrono::steady_clock;

struct Options {
    std::filesystem::path policy;
    std::filesystem::path output;
    std::optional<std::uint64_t> rounds;
    std::optional<std::uint64_t> seed;
    unsigned workers{std::clamp(std::thread::hardware_concurrency(), 1U, 16U)};
    unsigned samples{8192};
};

template <typename Number> Number number(std::string_view value) {
    Number result{};
    const auto* end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        throw std::invalid_argument("expected unsigned integer");
    }
    return result;
}

Options options(std::string_view command, int argc, char** argv) {
    Options out;
    std::vector<std::string_view> used;
    for (int i = 2; i < argc; ++i) {
        const std::string_view flag{argv[i]};
        if (std::ranges::find(used, flag) != used.end() || i + 1 == argc ||
            std::string_view{argv[i + 1]}.starts_with("--")) {
            throw std::invalid_argument("duplicate option or missing value");
        }
        used.push_back(flag);
        const std::string_view value{argv[++i]};
        if ((command == "exact" && flag == "--policy-out") ||
            (command != "exact" && flag == "--policy-file")) {
            out.policy = value;
        } else if (command != "exact" && flag == "--output-dir") {
            out.output = value;
        } else if (command == "simulate" && flag == "--rounds") {
            out.rounds = number<std::uint64_t>(value);
        } else if (flag == "--seed") {
            out.seed = number<std::uint64_t>(value);
        } else if (command != "simulate" && flag == "--workers") {
            out.workers = number<unsigned>(value);
        } else if (command != "simulate" && flag == "--samples") {
            out.samples = number<unsigned>(value);
        } else {
            throw std::invalid_argument("unknown option for command");
        }
    }
    return out;
}

State visible(char** argv) {
    using casino_holdem::parse_card;
    if (std::string_view{argv[2]} != "--hand-a" || std::string_view{argv[5]} != "--hand-b" ||
        std::string_view{argv[8]} != "--flop") {
        throw std::invalid_argument("expected --hand-a A1 A2 --hand-b B1 B2 --flop F1 F2 F3");
    }
    return State{{parse_card(argv[3]), parse_card(argv[4])},
                 {parse_card(argv[6]), parse_card(argv[7])},
                 {parse_card(argv[9]), parse_card(argv[10]), parse_card(argv[11])}};
}

std::string card_name(Card card) {
    return {std::string_view("23456789TJQKA")[card.rank() - 2], std::string_view("cdhs")[card.suit()]};
}

void print(const Benchmark& result) {
    std::cout << "Conditionally exact states sampled: " << result.samples
              << "\nBenchmark seed: " << result.seed << "\nChanged decisions: " << result.changed
              << "\nSampled-policy decisions changed: " << result.approximate_changed
              << "\nTied decisions: " << result.tied
              << "\nOptimal information gain per Ante: " << result.gain.estimate
              << " [" << result.gain.lower << ", " << result.gain.upper
              << "]\nSampled-policy regret per Ante: " << result.regret.estimate
              << " [" << result.regret.lower << ", " << result.regret.upper << "]\n";
    if (result.example) {
        const auto& state = *result.example;
        std::cout << "Example: --hand-a " << card_name(state.players()[0][0]) << ' '
                  << card_name(state.players()[0][1]) << " --hand-b " << card_name(state.players()[1][0])
                  << ' ' << card_name(state.players()[1][1]) << " --flop";
        for (auto card : state.flop()) {
            std::cout << ' ' << card_name(card);
        }
        std::cout << '\n';
    }
}

void print(const Simulation& run) {
    std::cout << "Rounds: " << run.rounds << "\nSeed: " << run.seed << '\n';
    for (std::size_t i = 0; i < scenarios.size(); ++i) {
        const auto& scenario = scenarios[i];
        const auto& row = run.metrics[i];
        const auto initial = scenario.antes[0] + scenario.antes[1];
        const auto ev = mean_interval(row.net, run.rounds);
        const auto edge = edge_interval(row, run.rounds);
        std::cout << "\n" << scenario.name << "\nNet: " << row.net.sum << "\nTotal stake: " << row.stake
                  << "\nEV / Ante: " << ev.estimate / initial << " [" << ev.lower / initial << ", "
                  << ev.upper / initial << "]\nEdge / Ante: " << -100 * ev.estimate / initial
                  << "%\nEdge / total stake: " << 100 * edge.estimate << "%\nCovariance: "
                  << covariance(row, scenario.antes, run.rounds) << "\nCorrelation: "
                  << correlation(row, scenario.antes, run.rounds) << '\n';
    }
}

void profile(const State& state) {
    auto start = Clock::now();
    const auto baseline = solve(state, {}, true);
    const auto before = std::chrono::duration<double>(Clock::now() - start).count();
    start = Clock::now();
    const auto optimized = solve(state);
    const auto after = std::chrono::duration<double>(Clock::now() - start).count();
    if (baseline != optimized) {
        throw std::logic_error("oracle optimization changed outcomes");
    }
    const auto deck = casino_holdem::standard_deck();
    Hole runout;
    unsigned next = 0;
    for (auto card : deck) {
        if (std::ranges::find(state.flop(), card) == state.flop().end() &&
            std::ranges::find(state.players()[0], card) == state.players()[0].end() &&
            std::ranges::find(state.players()[1], card) == state.players()[1].end()) {
            runout[next++] = card;
            if (next == runout.size()) {
                break;
            }
        }
    }
    const auto f = state.flop();
    start = Clock::now();
    const BoardPrefix index({f[0], f[1], f[2], runout[0], runout[1]});
    const auto setup = std::chrono::duration<double>(Clock::now() - start).count();
    const auto& cards = index.available();
    std::uint64_t states = 0;
    std::uint64_t outcomes = 0;
    start = Clock::now();
    for (std::size_t a = 0; a < cards.size(); ++a) {
        for (std::size_t b = a + 1; b < cards.size(); ++b) {
            for (std::size_t c = 0; c < cards.size(); ++c) {
                for (std::size_t d = c + 1; d < cards.size(); ++d) {
                    if (a == c || a == d || b == c || b == d) {
                        continue;
                    }
                    const auto row = index.count(State{{cards[a], cards[b]}, {cards[c], cards[d]}, f});
                    outcomes += row.count;
                    ++states;
                }
            }
        }
    }
    const auto count_time = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "Baseline oracle seconds: " << before << "\nRange oracle seconds: " << after
              << "\nBoard prefix setup seconds: " << setup << "\nBoard prefix query seconds: " << count_time
              << "\nBoard queries: " << states << "\nRepresented dealer assignments: " << outcomes << '\n';
}

void print(const State& state, bool baseline) {
    const auto start = Clock::now();
    const auto result = solve(state, {}, baseline);
    const auto time = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << "Completions: " << result.count << "\nOracle seconds: " << time
              << "\nBest action mask: " << result.optimal()
              << "\nHand A Play EV: " << static_cast<double>(result.play_net()[0]) / result.count
              << "\nHand B Play EV: " << static_cast<double>(result.play_net()[1]) / result.count << '\n';
    for (unsigned action = 0; action < 4; ++action) {
        std::cout << "Action " << action << " net numerator: " << result.net(action) << '\n';
    }
    std::cout << "Each hand: unqualified, wins, losses, ties\n";
    for (const auto& outcomes : result.outcomes) {
        std::cout << outcomes[1] << ',' << outcomes[2] << ',' << outcomes[3] << ',' << outcomes[4] << '\n';
    }
    for (unsigned action = 0; action < 4; ++action) {
        const auto joint = result.with_folds(action);
        std::cout << "Joint counts for action " << action << " (A net,B net,count)\n";
        for (std::size_t a = 0; a < bins; ++a) {
            for (std::size_t b = 0; b < bins; ++b) {
                if (joint[a][b]) {
                    std::cout << payoffs[a] << ',' << payoffs[b] << ',' << joint[a][b] << '\n';
                }
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    using namespace two_hand;
    try {
        std::cout << std::fixed << std::setprecision(9);
        if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
            std::cout << "2 Hand Casino Hold'em research\n"
                      << "solve --hand-a A1 A2 --hand-b B1 B2 --flop F1 F2 F3 [--baseline]\n"
                      << "validate-deal --hand-a A1 A2 --hand-b B1 B2 --flop F1 F2 F3 D1 D2 T R ACTIVE\n"
                      << "profile --hand-a A1 A2 --hand-b B1 B2 --flop F1 F2 F3\n"
                      << "exact --policy-out FILE [--samples N] [--seed N] [--workers N]\n"
                      << "simulate --policy-file FILE --rounds N --seed N [--output-dir DIR]\n"
                      << "report --policy-file FILE --seed N --output-dir DIR [--samples N] [--workers N]\n"
                      << "Mask bits 1=A, 2=B. Rank codes like As, Td or 2c.\n";
            return 0;
        }
        const std::string_view cmd{argv[1]};
        if (cmd == "profile" && argc == 12) {
            profile(visible(argv));
            return 0;
        }
        if (cmd == "solve" && (argc == 12 || (argc == 13 && std::string_view{argv[12]} == "--baseline"))) {
            print(visible(argv), argc == 13);
            return 0;
        }
        if (cmd == "validate-deal" && argc == 17) {
            using casino_holdem::parse_card;
            const Deal deal{visible(argv), {parse_card(argv[12]), parse_card(argv[13])},
                            {parse_card(argv[14]), parse_card(argv[15])}};
            const auto mask = number<unsigned>(argv[16]);
            if (mask == 0 || mask > 3) {
                throw std::invalid_argument("active mask must be 1, 2 or 3");
            }
            static_cast<void>(deal.view({mask & 1, mask >> 1}, mask));
            std::cout << "Valid two-hand deal\n";
            return 0;
        }
        if (cmd == "exact") {
            const auto opts = options(cmd, argc, argv);
            const auto start = Clock::now();
            const auto policy = Policy::build(opts.workers);
            if (!opts.policy.empty()) {
                policy.save(opts.policy);
            }
            std::cout << "Policy setup seconds: " << std::chrono::duration<double>(Clock::now() - start).count()
                      << "\nExact single-hand baseline net: " << policy.baseline_net()
                      << "\nFull labeled two-hand deals: " << full_deals
                      << "\nGlobal dual-visible result is estimated from sampled exact states.\n";
            print(benchmark(policy, opts.samples, opts.seed.value_or(2027), opts.workers));
            return 0;
        }
        if (cmd == "simulate" || cmd == "report") {
            const auto opts = options(cmd, argc, argv);
            if (opts.policy.empty() || !opts.seed ||
                (cmd == "simulate" && !opts.rounds) || (cmd == "report" && opts.output.empty())) {
                throw std::invalid_argument("missing policy file, seed, rounds or output directory");
            }
            const auto policy = Policy::load(opts.policy);
            if (cmd == "simulate") {
                const auto start = Clock::now();
                const auto sample = simulate(policy, *opts.rounds, *opts.seed);
                print(sample);
                std::cout << "Simulation wall seconds: " << std::chrono::duration<double>(Clock::now() - start).count() << '\n';
                if (!opts.output.empty()) {
                    export_simulation(sample, opts.output);
                }
            } else {
                const auto benchmark_start = Clock::now();
                const auto bench = benchmark(policy, opts.samples, 2027, opts.workers);
                const auto benchmark_seconds = std::chrono::duration<double>(Clock::now() - benchmark_start).count();
                print(bench);
                std::cout << "Conditional benchmark seconds: " << benchmark_seconds << '\n';
                const auto timed_simulation = [&](std::uint64_t rounds) {
                    const auto start = Clock::now();
                    auto result = simulate(policy, rounds, *opts.seed);
                    const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
                    std::cout << "Simulation wall seconds (" << rounds << " rounds): " << seconds << '\n';
                    return result;
                };
                const std::array samples{timed_simulation(10'000),
                                         timed_simulation(1'000'000),
                                         timed_simulation(10'000'000)};
                write_report(policy, bench, samples, opts.output);
                std::cout << "Wrote Markdown, JSON and CSV research results\n";
            }
            return 0;
        }
        throw std::invalid_argument("invalid command, run --help for usage");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
