#pragma once

#include "three_card_poker/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace three_card_poker::statistics {

inline constexpr double z95 = 1.959963984540054;

struct Estimate {
    double value;
    std::optional<double> standard_error;
};

struct Interval {
    double lower;
    double upper;
};

inline std::optional<double> standard_error(double centered_squares, std::uint64_t rounds)
{
    // Identical observed values cannot establish a zero population variance.
    if (rounds < 2 || centered_squares <= 0) {
        return std::nullopt;
    }
    const auto n = static_cast<double>(rounds);
    return std::sqrt(centered_squares / ((n - 1) * n));
}

inline Estimate mean_estimate(std::int64_t sum, std::uint64_t squared_sum, std::uint64_t rounds)
{
    const auto mean = static_cast<double>(sum) / static_cast<double>(rounds);
    return {mean, standard_error(static_cast<double>(squared_sum) - mean * static_cast<double>(sum),
                                 rounds)};
}

inline Estimate edge_per_staked(const WagerStats& wager, std::uint64_t rounds)
{
    const auto mean_stake = static_cast<double>(wager.stake_sum) / static_cast<double>(rounds);
    const auto ratio = static_cast<double>(wager.net_sum) / static_cast<double>(wager.stake_sum);
    // Constant stakes use ordinary mean variance and avoid cancellation in the ratio residuals.
    const bool fixed_stake = wager.stake_sum % rounds == 0
        && wager.stake_squared_sum == (wager.stake_sum / rounds) * wager.stake_sum;
    // For r = sum(net) / sum(stake), the residuals net - r * stake sum to zero.
    const auto residual_squares = static_cast<double>(wager.net_squared_sum)
        - 2 * ratio * static_cast<double>(wager.net_stake_sum)
        + ratio * ratio * static_cast<double>(wager.stake_squared_sum);
    const auto se = fixed_stake
        ? mean_estimate(wager.net_sum, wager.net_squared_sum, rounds).standard_error
        : standard_error(residual_squares, rounds);
    return {-100 * ratio, se ? std::optional{100 * *se / mean_stake} : std::nullopt};
}

inline std::optional<Interval> wilson_interval(std::uint64_t count, std::uint64_t total)
{
    if (total == 0) {
        return std::nullopt;
    }
    const auto n = static_cast<double>(total);
    const auto p = static_cast<double>(count) / n;
    const auto z2 = z95 * z95;
    const auto denominator = 1 + z2 / n;
    const auto center = (p + z2 / (2 * n)) / denominator;
    const auto half_width = z95 * std::sqrt(p * (1 - p) / n + z2 / (4 * n * n)) / denominator;
    return Interval{std::max(0.0, center - half_width), std::min(1.0, center + half_width)};
}

} // namespace three_card_poker::statistics
