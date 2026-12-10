#pragma once

#include "three_card_poker/settlement.hpp"

namespace three_card_poker::detail {

// Requires a valid deal, action and stakes, with the six-card multiplier prepared if enabled.
Settlement settle_prepared(const ThreeCardScore& player, const ThreeCardScore& dealer,
                           Action action, Stakes stakes, int six_card_bonus_multiplier) noexcept;

} // namespace three_card_poker::detail
