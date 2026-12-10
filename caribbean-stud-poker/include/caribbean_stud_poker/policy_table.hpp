#pragma once

#include "caribbean_stud_poker/settlement.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace caribbean_stud_poker {

struct ExactResult;

// A full-deck table populated by analyze_exact or loaded from its binary format.
class OptimalPolicyTable {
public:
    OptimalPolicyTable() = default;

    [[nodiscard]] Action with_upcard(const VisibleState& visible) const;
    [[nodiscard]] Action without_upcard(FiveCards player) const;

    void save(const std::filesystem::path& path) const;
    [[nodiscard]] static OptimalPolicyTable load(const std::filesystem::path& path);

private:
    friend ExactResult analyze_exact(std::span<const Card> deck, OptimalPolicyTable* policy);

    void initialize();
    void require_ready() const;
    void record_upcard_play(std::size_t hand_index, const FiveCards& player, Card upcard) noexcept;
    void record_blind_play(std::size_t hand_index) noexcept;

    std::vector<std::uint8_t> actions_;
};

} // namespace caribbean_stud_poker
