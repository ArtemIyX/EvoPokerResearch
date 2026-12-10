#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>

namespace ultimate_texas_holdem {

struct SimulationResult;
struct SimulationPolicyTotals;

struct ExactSimulationBaseline {
    std::string configuration;
    std::uint64_t rounds{};
    std::array<std::int64_t, 3> net_half_ante{};
    std::array<std::uint64_t, 3> stake_half_ante{};
};

struct SimulationInterval {
    double estimate{};
    std::optional<double> standard_error;
    std::optional<double> lower95;
    std::optional<double> upper95;
};

[[nodiscard]] SimulationInterval simulation_ev_interval(
    std::int64_t net_half_ante, std::uint64_t net_squared, std::uint64_t rounds);
[[nodiscard]] SimulationInterval simulation_stake_edge_interval(
    const SimulationPolicyTotals& row, std::uint64_t rounds);
[[nodiscard]] SimulationInterval simulation_event_interval(std::uint64_t hits, std::uint64_t rounds);

void print_simulation_report(std::ostream& output, const SimulationResult& run,
                             const ExactSimulationBaseline& exact, unsigned workers = 1);
void write_simulation_report(const std::filesystem::path& directory, const SimulationResult& run,
                             const ExactSimulationBaseline& exact, unsigned workers = 1);

} // namespace ultimate_texas_holdem
