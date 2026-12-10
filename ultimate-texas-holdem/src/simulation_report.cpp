#include "ultimate_texas_holdem/simulation_report.hpp"

#include "ultimate_texas_holdem/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <variant>
#include <vector>

#ifndef UTH_REVISION
#define UTH_REVISION "unknown"
#endif

namespace ultimate_texas_holdem {
namespace {

constexpr double normal95 = 1.959963984540054;
constexpr std::array<std::string_view, 3> policy_keys{"optimal", "wait_flop", "wait_river"};
constexpr std::array<std::string_view, 3> street_keys{"preflop", "flop", "river"};
constexpr std::array<std::string_view, 6> action_keys{"check", "fold", "play_1x", "play_2x", "play_3x", "play_4x"};
constexpr std::array<std::string_view, 4> outcome_keys{"fold", "win", "loss", "tie"};
constexpr std::array<std::string_view, 3> wager_keys{"ante", "blind", "play"};
constexpr std::array<std::string_view, 10> rank_keys{
    "high_card", "pair", "two_pair", "trips", "straight", "flush", "full_house", "quads", "straight_flush", "royal_flush"};
constexpr std::array<std::string_view, 3> paired_keys{
    "optimal_minus_wait_flop", "optimal_minus_wait_river", "wait_flop_minus_wait_river"};
constexpr std::array<std::array<std::size_t, 2>, 3> paired_indices{{{0, 1}, {0, 2}, {1, 2}}};

long double sample_residual(long double sum, long double squares, long double n) {
    return std::max(0.0L, squares - sum * sum / n);
}

SimulationInterval normal_interval(double mean, double se) {
    return {mean, se, mean - normal95 * se, mean + normal95 * se};
}

SimulationInterval edge_interval(const SimulationInterval& ev, double denominator) {
    if (!ev.standard_error) {
        return {-ev.estimate / denominator, {}, {}, {}};
    }
    return {-ev.estimate / denominator, *ev.standard_error / denominator,
            -*ev.upper95 / denominator, -*ev.lower95 / denominator};
}

double exact_ev(const ExactSimulationBaseline& exact, std::size_t policy) {
    return static_cast<double>(exact.net_half_ante[policy]) / exact.rounds / ante_units;
}

void validate(const SimulationResult& run, const ExactSimulationBaseline& exact) {
    if (run.rounds == 0 || exact.rounds == 0 || exact.configuration.empty() ||
        std::ranges::any_of(exact.stake_half_ante, [](auto stake) { return stake == 0; })) {
        throw std::invalid_argument("simulation report requires observations and a complete exact baseline");
    }
}

using Value = std::variant<std::int64_t, std::uint64_t, double>;
struct Metric {
    std::string_view scope;
    std::string name;
    Value value;
};

void add_interval(std::vector<Metric>& rows, std::string_view scope, const std::string& name,
                  const SimulationInterval& value) {
    rows.push_back({scope, name, value.estimate});
    if (value.standard_error) {
        rows.push_back({scope, name + "_se", *value.standard_error});
        rows.push_back({scope, name + "_lower95", *value.lower95});
        rows.push_back({scope, name + "_upper95", *value.upper95});
    }
}

void add_events(std::vector<Metric>& rows, std::string_view scope, const std::string& name,
                std::uint64_t hits, std::uint64_t total) {
    rows.push_back({scope, name + "_count", hits});
    if (total != 0) {
        add_interval(rows, scope, name + "_rate", simulation_event_interval(hits, total));
    }
}

std::vector<Metric> metrics(const SimulationResult& run, const ExactSimulationBaseline& exact) {
    std::vector<Metric> rows;
    for (std::size_t rank = 0; rank < rank_keys.size(); ++rank) {
        add_events(rows, "all_deals", "final_rank_" + std::string(rank_keys[rank]), run.player_ranks[rank], run.rounds);
    }
    for (std::size_t i = 0; i < policy_keys.size(); ++i) {
        const auto key = policy_keys[i];
        const auto& row = run.policies[i];
        const auto net = row.net();
        const auto stake = row.stake();
        const auto ev = simulation_ev_interval(net, row.net_squared, run.rounds);
        const auto edge = simulation_stake_edge_interval(row, run.rounds);
        const auto reference_ev = exact_ev(exact, i);
        const auto reference_total_edge = -static_cast<double>(exact.net_half_ante[i]) / exact.stake_half_ante[i];
        rows.push_back({key, "net_half_ante", net});
        rows.push_back({key, "stake_half_ante", stake});
        rows.push_back({key, "net_squared_half_ante", row.net_squared});
        rows.push_back({key, "stake_squared_half_ante", row.stake_squared});
        rows.push_back({key, "net_stake_half_ante", row.net_stake});
        add_interval(rows, key, "ev_per_ante", ev);
        add_interval(rows, key, "edge_per_ante", edge_interval(ev, 1));
        add_interval(rows, key, "edge_per_opening_stake", edge_interval(ev, 2));
        add_interval(rows, key, "edge_per_total_stake", edge);
        rows.push_back({key, "exact_net_half_ante", exact.net_half_ante[i]});
        rows.push_back({key, "exact_stake_half_ante", exact.stake_half_ante[i]});
        rows.push_back({key, "exact_ev_per_ante", reference_ev});
        rows.push_back({key, "exact_edge_per_ante", -reference_ev});
        rows.push_back({key, "exact_edge_per_opening_stake", -reference_ev / 2});
        rows.push_back({key, "exact_edge_per_total_stake", reference_total_edge});
        rows.push_back({key, "ev_per_ante_minus_exact", ev.estimate - reference_ev});
        rows.push_back({key, "edge_per_ante_minus_exact", -ev.estimate + reference_ev});
        rows.push_back({key, "edge_per_opening_stake_minus_exact", (-ev.estimate + reference_ev) / 2});
        rows.push_back({key, "edge_per_total_stake_minus_exact", edge.estimate - reference_total_edge});

        for (std::size_t wager = 0; wager < wager_keys.size(); ++wager) {
            const std::string name(wager_keys[wager]);
            rows.push_back({key, name + "_net_half_ante", row.wager_net[wager]});
            rows.push_back({key, name + "_stake_half_ante", row.wager_stake[wager]});
        }
        for (std::size_t street = 0; street < street_keys.size(); ++street) {
            const std::string name(street_keys[street]);
            const auto decisions = std::accumulate(row.actions[street].begin(), row.actions[street].end(), std::uint64_t{});
            rows.push_back({key, name + "_decision_count", decisions});
            for (std::size_t action = 0; action < action_keys.size(); ++action) {
                add_events(rows, key, name + '_' + std::string(action_keys[action]), row.actions[street][action], decisions);
            }
        }
        const auto showdown = run.rounds - row.outcomes[0];
        rows.push_back({key, "showdown_count", showdown});
        for (std::size_t outcome = 0; outcome < outcome_keys.size(); ++outcome) {
            const std::string name(outcome_keys[outcome]);
            add_events(rows, key, name, row.outcomes[outcome], run.rounds);
            rows.push_back({key, "dealer_qualified_" + name + "_count", row.qualified_outcomes[outcome]});
            if (outcome != 0) {
                add_events(rows, key, "showdown_" + name, row.outcomes[outcome], showdown);
            }
        }
        for (std::size_t rank = 0; rank < rank_keys.size(); ++rank) {
            add_events(rows, key, "showdown_rank_" + std::string(rank_keys[rank]), row.showdown_ranks[rank], showdown);
        }
        add_events(rows, key, "positive_round", row.positive, run.rounds);
        add_events(rows, key, "negative_round", row.negative, run.rounds);
        add_events(rows, key, "zero_round", row.zero, run.rounds);
        for (const auto& [payoff, count] : row.payoffs) {
            add_events(rows, key, "payoff_half_ante_" + std::to_string(payoff), count, run.rounds);
        }
    }
    for (std::size_t i = 0; i < paired_keys.size(); ++i) {
        const auto key = paired_keys[i];
        const auto& pair = run.paired[i];
        const auto [first, second] = paired_indices[i];
        const auto interval = simulation_ev_interval(pair.net, pair.squared, run.rounds);
        const auto exact_delta = exact_ev(exact, first) - exact_ev(exact, second);
        rows.push_back({key, "paired_net_half_ante", pair.net});
        rows.push_back({key, "paired_net_squared_half_ante", pair.squared});
        add_interval(rows, key, "paired_ev_per_ante", interval);
        rows.push_back({key, "exact_paired_ev_per_ante", exact_delta});
        rows.push_back({key, "paired_ev_per_ante_minus_exact", interval.estimate - exact_delta});
    }
    return rows;
}

void csv_string(std::ostream& out, std::string_view value) {
    out << '"';
    for (const auto c : value) {
        if (c == '"') out << '"';
        out << c;
    }
    out << '"';
}

void json_string(std::ostream& out, std::string_view value) {
    constexpr std::string_view hex = "0123456789abcdef";
    out << '"';
    for (const unsigned char c : value) {
        if (c == '"' || c == '\\') {
            out << '\\' << static_cast<char>(c);
        } else if (c < 32) {
            out << "\\u00" << hex[c >> 4] << hex[c & 15];
        } else {
            out << static_cast<char>(c);
        }
    }
    out << '"';
}

std::ofstream output_file(const std::filesystem::path& path) {
    std::ofstream out(path);
    out.imbue(std::locale::classic());
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    return out;
}

void interval_text(std::ostream& out, const SimulationInterval& value) {
    out << value.estimate;
    if (value.lower95) {
        out << " [" << *value.lower95 << ", " << *value.upper95 << ']';
    }
}

} // namespace

SimulationInterval simulation_ev_interval(std::int64_t net_half_ante, std::uint64_t net_squared,
                                          std::uint64_t rounds) {
    if (rounds == 0) {
        throw std::invalid_argument("EV requires observations");
    }
    const auto n = static_cast<long double>(rounds);
    const auto sum = static_cast<long double>(net_half_ante);
    const auto mean = static_cast<double>(sum / n / ante_units);
    if (rounds == 1) {
        return {mean, {}, {}, {}};
    }
    const auto se = std::sqrt(sample_residual(sum, static_cast<long double>(net_squared), n) / ((n - 1) * n)) / ante_units;
    return normal_interval(mean, static_cast<double>(se));
}

SimulationInterval simulation_stake_edge_interval(const SimulationPolicyTotals& row, std::uint64_t rounds) {
    if (rounds == 0 || row.stake() == 0) {
        throw std::invalid_argument("total-stake edge requires observations and positive stakes");
    }
    const auto n = static_cast<long double>(rounds);
    const auto stake = static_cast<long double>(row.stake());
    const auto ratio = static_cast<long double>(row.net()) / stake;
    if (rounds == 1) {
        return {static_cast<double>(-ratio), {}, {}, {}};
    }
    // Linearize the ratio with the per-round residual net - ratio * stake.
    const auto squares = row.net_squared - 2 * ratio * row.net_stake + ratio * ratio * row.stake_squared;
    const auto se = std::sqrt(std::max(0.0L, squares) / ((n - 1) * n)) / (stake / n);
    return normal_interval(static_cast<double>(-ratio), static_cast<double>(se));
}

SimulationInterval simulation_event_interval(std::uint64_t hits, std::uint64_t rounds) {
    if (rounds == 0 || hits > rounds) {
        throw std::invalid_argument("event count must be within the observed trials");
    }
    const auto n = static_cast<double>(rounds);
    const auto p = static_cast<double>(hits) / n;
    constexpr auto z2 = normal95 * normal95;
    const auto divisor = 1 + z2 / n;
    const auto center = (p + z2 / (2 * n)) / divisor;
    const auto half = normal95 * std::sqrt(p * (1 - p) / n + z2 / (4 * n * n)) / divisor;
    return {p, std::sqrt(p * (1 - p) / n), std::max(0.0, center - half), std::min(1.0, center + half)};
}

void print_simulation_report(std::ostream& output, const SimulationResult& run,
                             const ExactSimulationBaseline& exact, unsigned workers) {
    validate(run, exact);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(9)
        << "Simulation rounds: " << run.rounds << "\nSeed: " << run.seed << "\nWorkers: " << workers
        << "\nExact deals: " << exact.rounds << '\n';
    for (std::size_t i = 0; i < policy_keys.size(); ++i) {
        const auto& row = run.policies[i];
        const auto ev = simulation_ev_interval(row.net(), row.net_squared, run.rounds);
        const auto total = simulation_stake_edge_interval(row, run.rounds);
        const auto reference_ev = exact_ev(exact, i);
        const auto reference_total = -static_cast<double>(exact.net_half_ante[i]) / exact.stake_half_ante[i];
        out << '\n' << policy_keys[i] << "\n  Net half-Ante: " << row.net() << "\n  Stake half-Ante: " << row.stake()
            << "\n  EV per Ante: ";
        interval_text(out, ev);
        out << " (exact " << reference_ev << ")\n  Edge per Ante: ";
        interval_text(out, edge_interval(ev, 1));
        out << " (exact " << -reference_ev << ")\n  Edge per opening stake: ";
        interval_text(out, edge_interval(ev, 2));
        out << " (exact " << -reference_ev / 2 << ")\n  Edge per total stake: ";
        interval_text(out, total);
        out << " (exact " << reference_total << ")\n";
    }
    out << "\nPaired EV gains per Ante:\n";
    for (std::size_t i = 0; i < paired_keys.size(); ++i) {
        out << "  " << paired_keys[i] << ": ";
        interval_text(out, simulation_ev_interval(run.paired[i].net, run.paired[i].squared, run.rounds));
        const auto [first, second] = paired_indices[i];
        out << " (exact " << exact_ev(exact, first) - exact_ev(exact, second) << ")\n";
    }
    output << out.str();
}

void write_simulation_report(const std::filesystem::path& directory, const SimulationResult& run,
                             const ExactSimulationBaseline& exact, unsigned workers) {
    validate(run, exact);
    std::filesystem::create_directories(directory);
    const auto rows = metrics(run, exact);
    const auto stem = "simulation-" + std::to_string(run.rounds);
    auto json = output_file(directory / (stem + ".json"));
    auto csv = output_file(directory / (stem + ".csv"));
    constexpr std::string_view method = "seeded_monte_carlo";
    constexpr std::string_view generator = "mt19937_64_partial_fisher_yates";
    json << "{\n  \"schema\":1,\"method\":";
    json_string(json, method);
    json << ",\"rng\":";
    json_string(json, generator);
    json << ",\"ruleset\":";
    json_string(json, ruleset);
    json << ",\"revision\":";
    json_string(json, UTH_REVISION);
    json << ",\"exact_configuration\":";
    json_string(json, exact.configuration);
    json << ",\"exact_deals\":" << exact.rounds << ",\"rounds\":" << run.rounds << ",\"seed\":" << run.seed
         << ",\"workers\":" << workers << ",\n  \"metrics\":[";
    csv << "schema,method,rng,ruleset,revision,exact_configuration,exact_deals,rounds,seed,workers,scope,metric,value\n";

    std::ostringstream metadata;
    metadata.imbue(std::locale::classic());
    metadata << "1,";
    for (const auto value : {method, generator, ruleset, std::string_view{UTH_REVISION}, std::string_view{exact.configuration}}) {
        csv_string(metadata, value);
        metadata << ',';
    }
    metadata << exact.rounds << ',' << run.rounds << ',' << run.seed << ',' << workers << ',';
    const auto prefix = metadata.str();
    bool first = true;
    for (const auto& row : rows) {
        json << (first ? "\n" : ",\n") << "    {\"scope\":";
        first = false;
        json_string(json, row.scope);
        json << ",\"metric\":";
        json_string(json, row.name);
        json << ",\"value\":";
        csv << prefix;
        csv_string(csv, row.scope);
        csv << ',';
        csv_string(csv, row.name);
        csv << ',';
        std::visit([&](auto value) { json << value; csv << value; }, row.value);
        json << '}';
        csv << '\n';
    }
    json << "\n  ]\n}\n";
    json.close();
    csv.close();
}

} // namespace ultimate_texas_holdem
