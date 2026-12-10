#pragma once

#include "three_card_poker/hand_evaluation.hpp"

namespace three_card_poker::detail {

// Callers must provide distinct cards. The lookup keys ignore card order.
[[nodiscard]] const ThreeCardScore& cached_three(const ThreeCards& cards);
[[nodiscard]] int cached_six_card_bonus(const SixCards& cards);

} // namespace three_card_poker::detail
