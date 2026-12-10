#pragma once

#include <array>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

#include "ultimate_texas_holdem/rules.hpp"
#include "casino_holdem/analysis.hpp"

namespace ultimate_texas_holdem {

struct ExactOptions {
    std::filesystem::path output;
    unsigned workers{1};
    // Limit newly solved partitions. Existing verified checkpoints are still loaded.
    std::optional<unsigned> limit;
};

struct ExactPolicyBenchmark {
    std::string_view configuration;
    std::uint64_t rounds{};
    // Optimal, forced flop wait, forced river wait.
    std::array<std::int64_t, 3> net_half_ante{};
    std::array<std::uint64_t, 3> stake_half_ante{};
};

class ExactPolicy {
public:
    [[nodiscard]] static ExactPolicy load(const std::filesystem::path& directory);
    [[nodiscard]] Action preflop(const PreflopView& view) const;
    [[nodiscard]] Action flop(const FlopView& view) const;
    [[nodiscard]] const ExactPolicyBenchmark& benchmark() const { return benchmark_; }

private:
    ExactPolicy() = default;
    ExactPolicyBenchmark benchmark_;
    std::array<Action, casino_holdem::hole_classes> preflop_{};
    std::vector<std::string> flop_actions_;
};

void run_exact(const ExactOptions& options, std::ostream& output);
void print_preflop(const std::filesystem::path& directory, const Hole& hole, std::ostream& output);

} // namespace ultimate_texas_holdem
