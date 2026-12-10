#pragma once

#include "caribbean_stud_poker/cards.hpp"

#include <string_view>

namespace caribbean_stud_poker {

inline constexpr std::string_view ruleset_id = "evolution-caribbean-stud-v2.7.4";

// The complete decision input available to a Play/Fold policy.
class VisibleState {
public:
    // Throws std::invalid_argument unless all six cards are distinct.
    VisibleState(FiveCards player, Card dealer_upcard);

    // Hands are stored in ascending card ID order.
    [[nodiscard]] FiveCards player() const noexcept { return player_; }
    [[nodiscard]] Card dealer_upcard() const noexcept { return dealer_upcard_; }
    bool operator==(const VisibleState&) const noexcept = default;

private:
    FiveCards player_;
    Card dealer_upcard_;
};

class Deal {
public:
    // Throws std::invalid_argument unless all ten cards are distinct.
    Deal(FiveCards player, Card dealer_upcard, FourCards dealer_hidden);

    [[nodiscard]] VisibleState visible_state() const noexcept { return visible_state_; }
    // Hidden dealer cards are stored in ascending card ID order.
    [[nodiscard]] FourCards dealer_hidden() const noexcept { return dealer_hidden_; }

private:
    VisibleState visible_state_;
    FourCards dealer_hidden_;
};

} // namespace caribbean_stud_poker
