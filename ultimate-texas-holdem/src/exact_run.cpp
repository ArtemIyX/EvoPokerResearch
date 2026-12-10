#include "ultimate_texas_holdem/exact_run.hpp"

#include "ultimate_texas_holdem/exact_checkpoint.hpp"
#include "ultimate_texas_holdem/preflop.hpp"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <exception>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>

#ifndef UTH_REVISION
#define UTH_REVISION "unknown"
#endif

namespace ultimate_texas_holdem {
namespace {

constexpr std::string_view configuration =
    "full52/canonical-flop-colex/check-fold-small-ties/stakes-half-ante/policy-v1/" UTH_SOLVER_FINGERPRINT;
using Clock = std::chrono::steady_clock;

struct Coverage {
    PreflopTable totals{};
    std::vector<std::size_t> missing;
    std::vector<std::string> flop_actions = std::vector<std::string>(casino_holdem::flop_count);
    unsigned partitions{};
    unsigned concrete_flops{};
};

auto candidates(PreflopClassTotals& row) {
    return std::array{&row.check, &row.play_3x, &row.play_4x, &row.wait_river};
}

auto candidates(const PreflopClassTotals& row) {
    return std::array{&row.check, &row.play_3x, &row.play_4x, &row.wait_river};
}

void write_totals(std::ostream& out, const RiverActionTotals& row) {
    out << row.net << ' ' << row.stake;
    for (const auto count : row.outcomes) out << ' ' << count;
    for (const auto count : row.qualified_outcomes) out << ' ' << count;
    out << ' ' << row.payoffs.size();
    for (const auto& [payoff, count] : row.payoffs) out << ' ' << payoff << ' ' << count;
    out << '\n';
}

class CheckpointReader {
public:
    explicit CheckpointReader(std::string_view input) : input_(input) {}

    template <typename Number>
    Number number() {
        skip_space();
        if (input_.empty()) throw std::invalid_argument("missing checkpoint number");
        Number value{};
        const auto* end = input_.data() + input_.size();
        const auto parsed = std::from_chars(input_.data(), end, value);
        if (parsed.ec != std::errc{} || (parsed.ptr != end && !space(*parsed.ptr))) {
            throw std::invalid_argument("invalid checkpoint number");
        }
        input_.remove_prefix(static_cast<std::size_t>(parsed.ptr - input_.data()));
        return value;
    }

    std::string_view word() {
        skip_space();
        const auto end = input_.find_first_of(" \t\r\n");
        const auto word = input_.substr(0, end);
        input_.remove_prefix(word.size());
        return word;
    }

    bool finished() {
        skip_space();
        return input_.empty();
    }

private:
    static bool space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }
    void skip_space() {
        while (!input_.empty() && space(input_.front())) input_.remove_prefix(1);
    }

    std::string_view input_;
};

RiverActionTotals read_totals(CheckpointReader& in, std::uint64_t completions, bool retain_payoffs) {
    RiverActionTotals result;
    result.net = in.number<std::int64_t>();
    result.stake = in.number<std::uint64_t>();
    std::uint64_t outcomes = 0;
    for (auto& count : result.outcomes) {
        count = in.number<std::uint64_t>();
        if (count > completions) throw std::invalid_argument("invalid checkpoint outcome count");
        outcomes += count;
    }
    for (std::size_t i = 0; i < result.outcomes.size(); ++i) {
        result.qualified_outcomes[i] = in.number<std::uint64_t>();
        if (result.qualified_outcomes[i] > result.outcomes[i]) {
            throw std::invalid_argument("invalid checkpoint qualification count");
        }
    }
    const auto size = in.number<std::size_t>();
    if (size > 600 || outcomes != completions ||
        result.stake < completions * 4 || result.stake > completions * 12) {
        throw std::invalid_argument("invalid checkpoint outcome or stake counts");
    }
    std::uint64_t count_sum = 0;
    std::int64_t net_sum = 0;
    int previous_payoff = -13;
    for (std::size_t i = 0; i < size; ++i) {
        const auto payoff = in.number<int>();
        const auto count = in.number<std::uint64_t>();
        if (payoff <= previous_payoff || payoff > 1010 || count == 0 || count > completions) {
            throw std::invalid_argument("invalid checkpoint payoff bin");
        }
        if (retain_payoffs) result.payoffs.emplace_hint(result.payoffs.end(), payoff, count);
        previous_payoff = payoff;
        count_sum += count;
        net_sum += payoff * static_cast<std::int64_t>(count);
    }
    if (count_sum != completions || net_sum != result.net) {
        throw std::invalid_argument("checkpoint payoffs did not reconcile");
    }
    return result;
}

std::string encode(const PreflopTable& table, std::span<const FlopDecision> decisions) {
    // All concrete player pairs are keyed on the canonical flop. Illegal keys remain zero.
    std::string policy(casino_holdem::pair_count, '0');
    for (const auto& row : decisions) {
        auto hole = row.player;
        std::ranges::sort(hole);
        policy[casino_holdem::pair_index(hole)] = row.play() ? '1' : '0';
    }
    std::ostringstream out;
    out << UTH_REVISION << '\n' << policy << '\n';
    for (const auto& row : table) {
        out << row.completions << '\n';
        for (const auto* totals : candidates(row)) write_totals(out, *totals);
    }
    return std::move(out).str();
}

PreflopTable decode(std::string_view data, const FlopOrbit& orbit, std::string& policy, bool retain_payoffs) {
    CheckpointReader in(data);
    const auto revision = in.word();
    policy = in.word();
    if (revision.empty() || revision.size() > 40 || policy.size() != casino_holdem::pair_count ||
        policy.find_first_not_of("01") != std::string::npos) {
        throw std::invalid_argument("invalid checkpoint flop policy");
    }
    PreflopTable table{};
    std::uint64_t total = 0;
    for (std::size_t type = 0; type < table.size(); ++type) {
        auto& row = table[type];
        row.completions = in.number<std::uint64_t>();
        if (row.completions > casino_holdem::completions * std::uint64_t{orbit.weight} * hole_weight(static_cast<unsigned>(type))) {
            throw std::invalid_argument("invalid checkpoint class coverage");
        }
        total += row.completions;
        for (auto* totals : candidates(row)) *totals = read_totals(in, row.completions, retain_payoffs);
    }
    if (!in.finished() || total != casino_holdem::completions * std::uint64_t{orbit.weight} * casino_holdem::choose(49, 2)) {
        throw std::invalid_argument("checkpoint coverage did not reconcile");
    }
    return table;
}

std::filesystem::path partition_path(const std::filesystem::path& directory, std::size_t i) {
    return directory / "partitions" / (std::to_string(i) + ".uth");
}

Coverage read_partitions(const std::filesystem::path& directory, const std::vector<FlopOrbit>& orbits,
                         bool retain_payoffs) {
    Coverage result;
    for (std::size_t i = 0; i < orbits.size(); ++i) {
        if (auto checkpoint = load_checkpoint(partition_path(directory, i), configuration, i)) {
            auto& actions = result.flop_actions[casino_holdem::flop_index(orbits[i].flop)];
            merge(result.totals, decode(*checkpoint, orbits[i], actions, retain_payoffs));
            result.concrete_flops += orbits[i].weight;
            ++result.partitions;
        } else {
            result.missing.push_back(i);
        }
    }
    return result;
}

std::string_view action_name(Action action) {
    switch (action) {
    case Action::play_3x: return "Play 3x";
    case Action::play_4x: return "Play 4x";
    default: return "Check";
    }
}

double ev(const RiverActionTotals& result, std::uint64_t rounds) {
    return static_cast<double>(result.net) / (ante_units * rounds);
}

struct PolicyRow {
    std::string_view name;
    const RiverActionTotals& result;
};

void print_class(std::ostream& out, unsigned type, const PreflopClassTotals& row) {
    std::array values{row.check.net, row.play_3x.net, row.play_4x.net};
    std::ranges::sort(values);
    out << casino_holdem::hole_name(type) << ',' << hole_weight(type) << ',' << row.completions << ','
        << action_name(row.action()) << ',' << row.check.net << ',' << row.play_3x.net << ',' << row.play_4x.net
        << ',' << row.wait_river.net << ',' << ev(row.check, row.completions)
        << ',' << ev(row.play_3x, row.completions) << ',' << ev(row.play_4x, row.completions)
        << ',' << ev(row.wait_river, row.completions)
        << ',' << static_cast<double>(values.back() - values[1]) / (ante_units * row.completions) << '\n';
}

void write_results(const std::filesystem::path& directory, const Coverage& coverage, std::ostream& output) {
    const auto summary = summarize(coverage.totals);
    if (summary.completions != casino_holdem::full_deals || coverage.concrete_flops != casino_holdem::flop_count ||
        summary.optimal.net < summary.wait_flop.net || summary.wait_flop.net < summary.wait_river.net) {
        throw std::logic_error("full-deck counts or policy EV ordering did not reconcile");
    }
    const std::array policies{PolicyRow{"Optimal", summary.optimal}, PolicyRow{"Wait until flop", summary.wait_flop},
                              PolicyRow{"Wait until river", summary.wait_river}};
    std::ofstream totals(directory / "exact-summary.csv");
    std::ofstream classes(directory / "preflop.csv");
    std::ofstream bins(directory / "exact-payoffs.csv");
    std::ofstream outcomes(directory / "exact-outcomes.csv");
    std::ofstream meta(directory / "exact-metadata.txt");
    for (auto* stream : {&totals, &classes, &bins, &outcomes, &meta}) {
        stream->exceptions(std::ios::failbit | std::ios::badbit);
    }
    meta << "ruleset=" << ruleset << "\nconfiguration=" << configuration << "\nreport_revision=" << UTH_REVISION
         << "\ncanonical_partitions=" << coverage.partitions << "\nconcrete_flops=" << coverage.concrete_flops
         << "\ndeals=" << summary.completions << '\n';
    meta.close();
    totals << std::setprecision(16);
    classes << std::setprecision(16);
    constexpr std::string_view columns =
        "policy,deals,net_half_ante,stake_half_ante,ev_per_ante,edge_per_ante_percent,edge_per_opening_percent,edge_per_total_percent";
    totals << columns << '\n';
    output << std::setprecision(12) << "Full exact coverage: " << coverage.concrete_flops
           << " concrete flops\n" << columns << '\n';
    bins << "policy,payoff_half_ante,count\n";
    outcomes << "policy,outcome,count,dealer_qualified\n";
    constexpr std::array outcome_names{"Fold", "Win", "Loss", "Tie"};
    for (const auto& [name, result] : policies) {
        const auto value = ev(result, summary.completions);
        const auto row = [&](std::ostream& out) {
            out << name << ',' << summary.completions << ',' << result.net << ',' << result.stake
                << ',' << value << ',' << -100 * value << ',' << -50 * value
                << ',' << -100.0 * result.net / result.stake << '\n';
        };
        row(totals);
        row(output);
        for (const auto& [payoff, count] : result.payoffs) bins << name << ',' << payoff << ',' << count << '\n';
        for (std::size_t i = 0; i < outcome_names.size(); ++i) {
            outcomes << name << ',' << outcome_names[i] << ',' << result.outcomes[i]
                     << ',' << result.qualified_outcomes[i] << '\n';
        }
    }
    classes << "class,weight,deals,action,check_net,play_3x_net,play_4x_net,wait_river_net,"
               "check_ev,play_3x_ev,play_4x_ev,wait_river_ev,best_minus_next_ev\n";
    std::array<unsigned, 3> status_3x{}; // Dominated, tied for best, uniquely best.
    for (unsigned type = 0; type < coverage.totals.size(); ++type) {
        const auto& row = coverage.totals[type];
        if (row.completions != class_completions(type)) {
            throw std::logic_error("full-deck starting-hand class counts did not reconcile");
        }
        const auto alternative = std::max(row.check.net, row.play_4x.net);
        ++status_3x[(row.play_3x.net >= alternative) + (row.play_3x.net > alternative)];
        print_class(classes, type, row);
    }
    output << "3x classes (dominated/tied/unique): " << status_3x[0] << '/' << status_3x[1] << '/' << status_3x[2] << '\n';
    totals.close();
    classes.close();
    bins.close();
    outcomes.close();
}

} // namespace

void run_exact(const ExactOptions& options, std::ostream& output) {
    if (options.workers == 0 || options.workers > 64) throw std::invalid_argument("workers must be in [1,64]");
    const auto start = Clock::now();
    const auto orbits = flop_orbits();
    std::filesystem::create_directories(options.output / "partitions");
    auto coverage = read_partitions(options.output, orbits, true);
    const auto count = std::min<std::size_t>(coverage.missing.size(), options.limit.value_or(static_cast<unsigned>(orbits.size())));
    output << "Loaded " << coverage.partitions << " of " << orbits.size() << " partitions. Solving " << count << ".\n" << std::flush;
    std::atomic_size_t next = 0;
    std::exception_ptr failure;
    std::mutex mutex;
    const auto work = [&] {
        try {
            for (auto position = next.fetch_add(1); position < count; position = next.fetch_add(1)) {
                const auto i = coverage.missing[position];
                const auto& orbit = orbits[i];
                const auto decisions = ultimate_texas_holdem::count_flop(orbit.flop);
                PreflopTable table{};
                accumulate_flop(table, orbit, decisions);
                save_checkpoint(partition_path(options.output, i), configuration, i, encode(table, decisions));
                const std::scoped_lock lock(mutex);
                merge(coverage.totals, table);
                coverage.concrete_flops += orbit.weight;
                ++coverage.partitions;
                if (coverage.partitions % 100 == 0) output << "Completed partitions: " << coverage.partitions << '\n' << std::flush;
            }
        } catch (...) {
            const std::scoped_lock lock(mutex);
            if (!failure) failure = std::current_exception();
            next.store(count);
        }
    };
    std::vector<std::jthread> workers;
    for (std::size_t i = 0; i < std::min<std::size_t>(count, options.workers); ++i) workers.emplace_back(work);
    workers.clear();
    if (failure) std::rethrow_exception(failure);
    output << "Covered " << coverage.partitions << '/' << orbits.size() << " partitions and "
           << coverage.concrete_flops << " concrete flops.\n";
    if (coverage.partitions == orbits.size()) write_results(options.output, coverage, output);
    output << "Wall seconds: " << std::chrono::duration<double>(Clock::now() - start).count() << '\n';
}

ExactPolicy ExactPolicy::load(const std::filesystem::path& directory) {
    auto coverage = read_partitions(directory, flop_orbits(), false);
    if (!coverage.missing.empty()) throw std::invalid_argument("strategy requires complete exact checkpoints");
    ExactPolicy policy;
    for (unsigned type = 0; type < coverage.totals.size(); ++type) {
        const auto& row = coverage.totals[type];
        if (row.completions != class_completions(type)) {
            throw std::invalid_argument("strategy class coverage did not reconcile");
        }
        policy.preflop_[type] = row.action();
    }
    const auto exact = summarize(coverage.totals);
    policy.benchmark_ = {configuration, exact.completions,
                         {exact.optimal.net, exact.wait_flop.net, exact.wait_river.net},
                         {exact.optimal.stake, exact.wait_flop.stake, exact.wait_river.stake}};
    policy.flop_actions_ = std::move(coverage.flop_actions);
    return policy;
}

Action ExactPolicy::preflop(const PreflopView& view) const {
    return preflop_[casino_holdem::hole_class(view.player())];
}

Action ExactPolicy::flop(const FlopView& view) const {
    const auto [flop, hole] = flop_policy_key(view);
    return flop_actions_[flop].at(hole) == '1' ? Action::play_2x : Action::check;
}

void print_preflop(const std::filesystem::path& directory, const Hole& hole, std::ostream& output) {
    const PreflopView view(hole);
    const auto coverage = read_partitions(directory, flop_orbits(), false);
    if (!coverage.missing.empty()) throw std::invalid_argument("preflop result requires complete exact checkpoints");
    const auto& row = solve_preflop(view, coverage.totals);
    const auto type = casino_holdem::hole_class(hole);
    output << std::fixed << std::setprecision(9)
           << "Starting hand: " << casino_holdem::hole_name(type)
           << "\nDeals for class: " << row.completions
           << "\nBest preflop action: " << action_name(row.action())
           << "\nCheck EV per Ante: " << ev(row.check, row.completions)
           << "\nPlay 3x EV per Ante: " << ev(row.play_3x, row.completions)
           << "\nPlay 4x EV per Ante: " << ev(row.play_4x, row.completions)
           << "\nForced river EV per Ante: " << ev(row.wait_river, row.completions) << '\n';
}

} // namespace ultimate_texas_holdem
