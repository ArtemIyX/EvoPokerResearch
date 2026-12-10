#pragma once

#include "two_hand/study.hpp"

namespace two_hand {

// Exact continuation sums when the other pair is hidden. The same sums are the
// control variate for the independent, blocked-completion policy sampler.
class Policy {
public:
    [[nodiscard]] static Policy build(unsigned workers);
    [[nodiscard]] static Policy load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;
    [[nodiscard]] std::int32_t hidden_sum(const Hole& hole, const Flop& flop) const;
    [[nodiscard]] std::int64_t baseline_net() const;
    [[nodiscard]] Plays hidden(const DecisionView& visible) const;
    [[nodiscard]] Plays informed(const DecisionView& visible) const;
private:
    Policy();
    std::vector<std::int32_t> hidden_;
};

inline constexpr unsigned blocker_samples = 192;
inline constexpr unsigned gate_tenths = 4;
inline constexpr std::uint64_t policy_seed = 0xb3924a0ed6c31751ULL;

} // namespace two_hand
