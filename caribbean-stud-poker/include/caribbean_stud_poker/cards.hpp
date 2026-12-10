#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>

namespace caribbean_stud_poker {

class Card {
public:
    static constexpr unsigned deck_size = 52;

    constexpr Card() noexcept = default;

    // IDs match the existing deck convention: clubs, diamonds, hearts, spades,
    // from deuce through ace within each suit.
    constexpr explicit Card(unsigned id)
    {
        if (id >= deck_size) {
            throw std::invalid_argument("card ID must be in [0, 51]");
        }
        id_ = static_cast<std::uint8_t>(id);
    }

    [[nodiscard]] constexpr unsigned id() const noexcept { return id_; }
    [[nodiscard]] constexpr unsigned rank() const noexcept { return id_ % 13U + 2U; }
    [[nodiscard]] constexpr unsigned suit() const noexcept { return id_ / 13U; }

    constexpr bool operator==(const Card&) const noexcept = default;

private:
    std::uint8_t id_{};
};

using FourCards = std::array<Card, 4>;
using FiveCards = std::array<Card, 5>;

} // namespace caribbean_stud_poker
