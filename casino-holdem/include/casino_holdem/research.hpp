#pragma once

#include "casino_holdem/analysis.hpp"

#include <optional>

namespace casino_holdem {

using Frequencies = std::array<std::uint64_t, category_names.size()>;
inline constexpr std::uint64_t max_simulation_rounds = 1'000'000'000;

struct Difference {
    std::int64_t sum{};
    std::uint64_t squares{};
    bool operator==(const Difference&) const = default;
};

struct Run {
    std::array<Totals, policy_names.size()> totals;
    std::array<Difference, policy_names.size()> paired{};
    std::array<std::uint64_t, policy_names.size()> disagreement{};
    Frequencies hands{};
    std::array<GroupTotals, hole_classes> by_hole{};
    std::array<GroupTotals, texture_names.size()> by_texture{};
    std::optional<std::uint64_t> seed;
    bool operator==(const Run&) const = default;
};

struct Interval {
    double estimate;
    double variance;
    double se;
    double lower;
    double upper;
};

[[nodiscard]] Run simulate(const PolicyTable& table, std::uint64_t rounds, std::uint64_t seed);
[[nodiscard]] Interval ev_interval(const Totals& totals);
[[nodiscard]] Interval stake_edge_interval(const Totals& totals);
[[nodiscard]] Interval paired_interval(const Difference& difference, std::uint64_t rounds);
void export_run(const Run& run, const std::filesystem::path& output, std::string_view stem);
void write_report(const Run& exact_run, std::span<const Run> simulations,
                  const std::filesystem::path& output);

} // namespace casino_holdem
