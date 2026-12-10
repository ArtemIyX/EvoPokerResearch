#pragma once

#include "three_card_poker/hand_evaluation.hpp"

#include <cstdint>
#include <optional>

namespace three_card_poker {

enum class Action { fold, play };
enum class Showdown { player_win, dealer_win, tie };

// Stakes and net payouts use the same integer unit. Zero disables a side bet.
struct Stakes {
    std::int32_t ante = 1;
    std::int32_t pair_plus = 0;
    std::int32_t six_card_bonus = 0;
};

struct WagerResult {
    std::int64_t stake = 0;
    std::int64_t net = 0; // Profit or loss after stake returns.
};

struct Settlement {
    Action action = Action::fold;
    bool dealer_qualifies = false;
    std::optional<Showdown> showdown;
    WagerResult ante;
    WagerResult play;
    WagerResult ante_bonus; // Additional payout based on Ante, with no separate stake.
    WagerResult pair_plus;
    WagerResult six_card_bonus;

    [[nodiscard]] std::int64_t total_stake() const noexcept;
    [[nodiscard]] std::int64_t main_net() const noexcept;
    [[nodiscard]] std::int64_t total_net() const noexcept;
};

[[nodiscard]] bool dealer_qualifies(const ThreeCardScore& dealer) noexcept;

// Accepts an action already chosen by the player. A showdown is recorded only
// after Play against a qualifying dealer. Dealer qualification records the
// actual dealer hand's eligibility on every deal. Throws std::invalid_argument
// for a duplicate card, invalid action, or invalid stakes.
[[nodiscard]] Settlement settle(const ThreeCards& player, const ThreeCards& dealer,
                                Action action, Stakes stakes = Stakes{});

} // namespace three_card_poker
