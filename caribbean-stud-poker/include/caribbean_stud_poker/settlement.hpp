#pragma once

#include "caribbean_stud_poker/deal.hpp"
#include "caribbean_stud_poker/hand_evaluation.hpp"

#include <cstdint>

namespace caribbean_stud_poker {

enum class Action { fold, play };
enum class MainOutcome { folded, dealer_unqualified, player_win, dealer_win, tie };

// Stakes and net payouts share the same integer unit. Zero disables the Bonus.
struct Stakes {
    std::int32_t ante = 1;
    std::int32_t bonus = 0;
};

struct WagerResult {
    std::int64_t stake = 0;
    std::int64_t net = 0; // Profit or loss after stake returns.
};

struct Settlement {
    MainOutcome outcome = MainOutcome::folded;
    bool dealer_qualifies = false; // The dealer's actual eligibility, even after a fold.
    WagerResult ante;
    WagerResult play;
    WagerResult bonus;

    [[nodiscard]] std::int64_t main_net() const noexcept;
    [[nodiscard]] std::int64_t total_net() const noexcept;
    [[nodiscard]] std::int64_t total_stake() const noexcept;
};

[[nodiscard]] bool dealer_qualifies(const HandScore& dealer) noexcept;

// Net profit per unit of Play stake on a qualifying showdown win.
[[nodiscard]] int play_multiplier(HandCategory category);
// Net result per unit of Bonus stake, including -1 for a losing category.
[[nodiscard]] int bonus_net(HandCategory category);

[[nodiscard]] HandScore evaluate_bonus(const VisibleState& visible);
[[nodiscard]] WagerResult settle_bonus(const VisibleState& visible, std::int32_t stake = 1);

// The deal has already validated all ten cards. Throws std::invalid_argument
// for an invalid action, a nonpositive Ante, or a negative Bonus stake.
[[nodiscard]] Settlement settle(const Deal& deal, Action action, Stakes stakes = Stakes{});

} // namespace caribbean_stud_poker
