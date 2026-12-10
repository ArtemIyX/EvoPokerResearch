#pragma once

#include "two_hand/policy.hpp"

namespace two_hand {

struct Scenario {
    std::string_view name;
    Antes antes;
    unsigned visible;
    bool informed;
};
inline constexpr std::array scenarios{
    Scenario{"One hand, two-unit Ante", {2, 0}, 1, false},
    Scenario{"Two hands, ignore other cards", {1, 1}, 3, false},
    Scenario{"Two hands, sampled blocker policy", {1, 1}, 3, true},
    Scenario{"One hand, modeled visible other pair", {2, 0}, 3, true},
    Scenario{"One hand, one-unit Ante", {1, 0}, 1, false}
};

struct Moments {
    std::int64_t sum{};
    std::uint64_t squares{};
    void add(int net);
    bool operator==(const Moments&) const = default;
};
struct Metrics {
    Joint joint{};
    std::array<std::array<std::uint64_t, 6>, 2> outcomes{};
    std::array<std::uint64_t, 2> played{};
    Moments net;
    Moments paired;
    std::uint64_t stake{};
    std::uint64_t stake_squared{};
    std::int64_t net_stake{};
    bool operator==(const Metrics&) const = default;
};
struct Simulation {
    std::uint64_t rounds{};
    std::uint64_t seed{};
    std::array<Metrics, scenarios.size()> metrics{};
    std::array<std::array<std::uint64_t, 10>, 2> ranks{};
    bool operator==(const Simulation&) const = default;
};
struct Interval {
    double estimate{};
    double se{};
    double lower{};
    double upper{};
};
struct Benchmark {
    std::uint64_t samples{};
    std::uint64_t seed{};
    std::uint64_t changed{};
    std::uint64_t approximate_changed{};
    std::uint64_t tied{};
    std::int64_t gain_sum{};
    std::int64_t regret_sum{};
    Interval gain;
    Interval regret;
    // Smallest sample index with a verified action change, independent of workers.
    std::optional<State> example;
};

[[nodiscard]] Simulation simulate(const Policy& policy, std::uint64_t rounds, std::uint64_t seed);
[[nodiscard]] Benchmark benchmark(const Policy& policy, unsigned samples, std::uint64_t seed,
                                  unsigned workers);
[[nodiscard]] Interval mean_interval(const Moments& moments, std::uint64_t n);
[[nodiscard]] Interval edge_interval(const Metrics& metrics, std::uint64_t n);
[[nodiscard]] double covariance(const Metrics& row, Antes antes, std::uint64_t n);
[[nodiscard]] double correlation(const Metrics& row, Antes antes, std::uint64_t n);
[[nodiscard]] Interval event_interval(std::uint64_t hits, std::uint64_t n);
void export_simulation(const Simulation& simulation, const std::filesystem::path& output);
void write_report(const Policy& policy, const Benchmark& bench, std::span<const Simulation> runs,
                  const std::filesystem::path& output);

} // namespace two_hand
