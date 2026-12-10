#pragma once

#include "thbp/exact.hpp"

#include <random>

namespace thbp {

inline constexpr unsigned simulation_policies = 2 * static_cast<unsigned>(policy_names.size()) - 1;
inline constexpr std::string_view stream_version = "mt19937_64/rejection/partial-fisher-yates/v1";

struct Moments {
    std::uint64_t net_squared{};
    std::uint64_t stake_squared{};
    std::int64_t net_stake{};
    std::int64_t net{};
    std::uint64_t stake{};
    void observe(int profit, unsigned wager);
};

struct Interval {
    double estimate{};
    double low{};
    double high{};
};

struct Simulation {
    std::uint64_t seed{};
    std::uint64_t rounds{};
    std::array<Totals, simulation_policies> totals{};
    std::array<Moments, simulation_policies> moments{};
    std::array<Moments, simulation_policies - 1> paired{};
    std::array<std::uint64_t, categories> all_ranks{};
    double seconds{};
};

[[nodiscard]] Deal draw_deal(std::mt19937_64& random);
struct SimulationProfile {
    unsigned samples{};
    double draw_seconds{};
    double lookup_seconds{};
    double score_seconds{};
    double settlement_seconds{};
};

[[nodiscard]] Simulation simulate(const Policy& policy, std::uint64_t rounds, std::uint64_t seed,
                                  SimulationProfile* profile = nullptr);
[[nodiscard]] Interval mean_interval(const Moments& moments, std::uint64_t count);
[[nodiscard]] Interval edge_interval(const Moments& moments, std::uint64_t count);

} // namespace thbp
