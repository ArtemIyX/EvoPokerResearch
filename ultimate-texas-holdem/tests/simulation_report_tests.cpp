#include "ultimate_texas_holdem/simulation.hpp"
#include "ultimate_texas_holdem/simulation_report.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace ultimate_texas_holdem;

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

bool near(double actual, double expected) {
    return std::abs(actual - expected) < 1e-12;
}

void test_intervals() {
    // Half-Ante net observations (-2, 2) yield Ante EV observations (-1, 1).
    const auto ev = simulation_ev_interval(0, 8, 2);
    require(near(ev.estimate, 0) && near(*ev.standard_error, 1), "mean standard error must use n - 1");
    require(near(*ev.lower95, -*ev.upper95), "symmetric mean interval");
    const auto one = simulation_ev_interval(-4, 16, 1);
    require(near(one.estimate, -2) && !one.standard_error && !one.lower95 && !one.upper95,
            "a single observation defines EV without sampling uncertainty");

    // (net, stake) observations (2, 4) and (2, 8) have a constant net but a varying ratio.
    SimulationPolicyTotals total{};
    total.wager_net = {4, 0, 0};
    total.wager_stake = {4, 4, 4};
    total.net_squared = 8;
    total.stake_squared = 80;
    total.net_stake = 24;
    const auto ratio = simulation_stake_edge_interval(total, 2);
    require(near(ratio.estimate, -1.0 / 3) && near(*ratio.standard_error, 1.0 / 9),
            "ratio uncertainty must account for variations in total stake");

    // (2, 4) and (4, 8) have perfect net/stake covariance and a constant ratio.
    total.wager_net = {6, 0, 0};
    total.net_squared = 20;
    total.net_stake = 40;
    const auto constant_ratio = simulation_stake_edge_interval(total, 2);
    require(near(constant_ratio.estimate, -0.5) && near(*constant_ratio.standard_error, 0),
            "ratio residual must include the net/stake cross term");

    const auto zero = simulation_event_interval(0, 10);
    const auto all = simulation_event_interval(10, 10);
    require(near(zero.estimate, 0) && near(*zero.lower95, 0) && near(*zero.upper95, 0.2775327998628892),
            "zero-event Wilson upper bound");
    require(near(*all.lower95, 1 - *zero.upper95) && near(*all.upper95, 1), "all-event Wilson lower bound");

    bool invalid = false;
    try {
        static_cast<void>(simulation_event_interval(11, 10));
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    require(invalid, "event count greater than the denominator must be rejected");
}

struct TemporaryDirectory {
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("uth-simulation-report-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    TemporaryDirectory() {
        require(std::filesystem::create_directory(path), "cannot create report test directory");
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove(path / "simulation-2.json", error);
        std::filesystem::remove(path / "simulation-2.csv", error);
        std::filesystem::remove(path, error);
    }
};

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path);
    require(input.good(), "report output missing");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void test_export() {
    SimulationResult run{};
    run.rounds = 2;
    run.seed = 42;
    run.player_ranks.front() = 1;
    run.player_ranks.back() = 1;
    for (auto& policy : run.policies) {
        policy.actions[0][0] = 2;
        policy.actions[1][0] = 2;
        policy.actions[2][1] = 1;
        policy.actions[2][2] = 1;
        policy.outcomes = {1, 1, 0, 0};
        policy.qualified_outcomes = {0, 1, 0, 0};
        policy.showdown_ranks.back() = 1;
        policy.positive = 1;
        policy.negative = 1;
        policy.wager_net = {0, 998, 2};
        policy.wager_stake = {4, 4, 2};
        policy.net_squared = 1004 * 1004 + 16;
        policy.stake_squared = 52;
        policy.net_stake = 1004 * 6 - 4 * 4;
        policy.payoffs = {{-4, 1}, {1004, 1}};
    }
    const ExactSimulationBaseline exact{"solver,\"pinned\"", 10, {-2, -4, -6}, {80, 72, 64}};
    const TemporaryDirectory test;
    write_simulation_report(test.path, run, exact, 4);
    const auto json = read_file(test.path / "simulation-2.json");
    const auto csv = read_file(test.path / "simulation-2.csv");
    require(json.find("\"exact_configuration\":\"solver,\\\"pinned\\\"\"") != std::string::npos, "JSON provenance escaping");
    require(csv.find("\"solver,\"\"pinned\"\"\",10,2,42,4,") != std::string::npos, "CSV provenance escaping");
    require(json.find("\"workers\":4") != std::string::npos, "JSON worker provenance");
    require(json.find("\"scope\":\"optimal\",\"metric\":\"net_half_ante\",\"value\":1000") != std::string::npos,
            "JSON integer net total");
    require(csv.find(",\"optimal\",\"net_half_ante\",1000\n") != std::string::npos, "CSV integer net total");
    require(json.find("\"scope\":\"all_deals\",\"metric\":\"final_rank_royal_flush_count\",\"value\":1") != std::string::npos,
            "all-deal rare count included");
    require(csv.find(",\"wait_river\",\"showdown_rank_royal_flush_count\",1\n") != std::string::npos,
            "conditional showdown count included");
    require(csv.find(",\"optimal_minus_wait_river\",\"paired_ev_per_ante\",0\n") != std::string::npos,
            "paired EV export included");
    std::ostringstream console;
    print_simulation_report(console, run, exact, 4);
    require(console.str().find("Simulation rounds: 2\nSeed: 42\nWorkers: 4") != std::string::npos,
            "console seed, rounds and worker provenance");
    require(console.str().find("EV per Ante: 250.000000000") != std::string::npos, "console net denominator");
}

} // namespace

int main() {
    try {
        test_intervals();
        test_export();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
