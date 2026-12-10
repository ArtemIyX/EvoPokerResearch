#pragma once

#include "casino_holdem/rules.hpp"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace casino_holdem {

inline constexpr std::array<int, 14> returns{-3, -1, 0, 1, 2, 3, 4, 5, 10, 12, 20, 22, 100, 102};
inline constexpr std::uint64_t visible_states = 25'989'600;
inline constexpr std::uint64_t completions = 1'070'190;
inline constexpr std::uint64_t full_deals = visible_states * completions;
inline constexpr unsigned pair_count = 1326;
inline constexpr unsigned flop_count = 22100;
inline constexpr unsigned hole_classes = 169;

constexpr unsigned choose(unsigned n, unsigned k) {
    if (k > n) {
        return 0;
    }
    unsigned count = 1;
    for (unsigned i = 1; i <= k; ++i) {
        count = count * (n - i + 1) / i;
    }
    return count;
}
constexpr unsigned pair_index(const Hole& hole) {
    return hole[0].id() + choose(hole[1].id(), 2);
}
constexpr unsigned flop_index(const Flop& flop) {
    return flop[0].id() + choose(flop[1].id(), 2) + choose(flop[2].id(), 3);
}
[[nodiscard]] unsigned hole_class(Hole hole);
[[nodiscard]] bool simple_play(const Visible& visible);
[[nodiscard]] std::array<Card, deck_size> standard_deck();

enum class Policy { flop, hole, simple, always_play, always_fold };
inline constexpr std::array<std::string_view, 5> policy_names{
    "Optimal with flop", "Optimal hole only", "Made hand or draw", "Always Play", "Always Fold"};

struct Totals {
    std::array<std::uint64_t, returns.size()> payoff{};
    std::array<std::uint64_t, outcome_names.size()> outcome{};
    std::int64_t unqualified_net{};
    std::int64_t win_net{};

    void observe(Settlement row);
    void add(const Totals& other, unsigned multiplicity = 1);
    void fold(std::uint64_t count);
    [[nodiscard]] std::uint64_t rounds() const;
    [[nodiscard]] std::int64_t net() const;
    [[nodiscard]] std::uint64_t stake() const;
    bool operator==(const Totals&) const = default;
};

struct Decision {
    Hole player;
    Totals play;
};

[[nodiscard]] Totals solve(const Visible& visible, std::span<const Card> deck = {});
struct FlopTiming {
    double score_seconds{};
    double sort_seconds{};
    double count_seconds{};
};
[[nodiscard]] std::vector<Decision> count_flop(Flop flop, std::span<const Card> deck = {},
                                               bool baseline = false, FlopTiming* timing = nullptr);
[[nodiscard]] bool optimal_play(const Totals& play);
[[nodiscard]] std::array<std::uint64_t, category_names.size()> hand_frequencies();

class PolicyTable {
public:
    PolicyTable();
    [[nodiscard]] bool play_flop(const Visible& visible) const;
    [[nodiscard]] bool play_hole(const Hole& hole) const;
    void set_flop(const Visible& visible);
    void set_hole(unsigned type);
    void save(const std::filesystem::path& path) const;
    [[nodiscard]] static PolicyTable load(const std::filesystem::path& path);
    bool operator==(const PolicyTable&) const = default;
private:
    // One byte per concrete key plus one byte per hole class. Illegal keys remain zero.
    std::vector<std::uint8_t> flop_;
    std::array<std::uint8_t, hole_classes> hole_{};
};

struct GroupTotals {
    std::uint64_t rounds{};
    std::uint64_t played{};
    std::int64_t net{};
    void add(const GroupTotals& row);
    bool operator==(const GroupTotals&) const = default;
};

inline constexpr std::array<std::string_view, 6> texture_names{
    "Unpaired rainbow", "Unpaired two-tone", "Unpaired monotone",
    "Paired rainbow", "Paired two-tone", "Paired monotone"};
[[nodiscard]] std::string hole_name(unsigned type);

struct ExactResult {
    PolicyTable table;
    std::array<GroupTotals, hole_classes> by_hole{};
    std::array<GroupTotals, texture_names.size()> by_texture{};
    std::array<Totals, policy_names.size()> totals;
    std::array<std::uint64_t, policy_names.size()> disagreement{};
    std::uint64_t tied_states{};
    std::uint64_t tied_holes{};
};

[[nodiscard]] ExactResult exact(unsigned workers, bool baseline = false);

} // namespace casino_holdem
