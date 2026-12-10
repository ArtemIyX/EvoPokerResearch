#pragma once

#include "thbp/rules.hpp"
#include "casino_holdem/analysis.hpp"

#include <filesystem>
#include <vector>

namespace thbp {

inline constexpr unsigned turn_deals = 45'540;
inline constexpr unsigned flop_deals = 2'140'380;
inline constexpr std::uint64_t hole_deals = 41'951'448'000;
inline constexpr std::uint64_t full_deals = 55'627'620'048'000;
inline constexpr unsigned hole_classes = casino_holdem::hole_classes;
inline constexpr unsigned canonical_flops = 1'755;
inline constexpr unsigned pairs_per_flop = 1'176;

inline constexpr std::array<std::string_view, 4> policy_names{
    "optimal", "force-flop-check", "force-turn-check", "force-both-check"
};
inline constexpr std::array<std::string_view, 4> outcome_names{"fold", "win", "loss", "tie"};
inline constexpr auto categories = casino_holdem::category_names.size();

struct Showdowns {
    std::uint32_t wins_below_straight{};
    std::uint32_t wins_straight_or_better{};
    std::uint32_t losses{};
    std::uint32_t ties{};
    [[nodiscard]] std::uint32_t deals() const;
    [[nodiscard]] int play_net() const;
    [[nodiscard]] int base_net() const;
    void add(const Showdowns& other);
    bool operator==(const Showdowns&) const = default;
};

struct TurnDecision {
    Card turn;
    Showdowns counts;
    [[nodiscard]] bool bet() const { return counts.play_net() > 0; }
};

struct FlopDecision {
    Showdowns counts;
    std::vector<TurnDecision> turns;
    [[nodiscard]] bool bet() const { return counts.play_net() > 0; }
    [[nodiscard]] int continue_net(unsigned restriction) const;
};

// Independent reference traversal using one score comparison per legal showdown.
[[nodiscard]] Showdowns solve_turn(Hole player, Flop flop, Card turn);
[[nodiscard]] FlopDecision solve_flop(Hole player, Flop flop);

struct Totals {
    std::array<std::uint64_t, 4> outcomes{};
    std::array<std::uint64_t, 4> wager_stakes{};
    std::array<std::int64_t, 4> wager_nets{};
    std::array<std::uint64_t, 2 * maximum_stake + 1> payoffs{};
    std::array<std::uint64_t, categories> ranks{};
    [[nodiscard]] std::uint64_t deals() const;
    [[nodiscard]] std::int64_t net() const;
    [[nodiscard]] std::uint64_t stake() const;
    void observe(const Showdowns& counts, bool flop_bet, bool turn_bet);
    [[nodiscard]] std::pair<int, unsigned> observe(const Settlement& settlement, Category category);
    void add(const Totals& other, unsigned weight = 1);
    bool operator==(const Totals&) const = default;
};

struct HandResult {
    std::array<Totals, policy_names.size()> continuation;
    std::array<std::uint64_t, categories> all_ranks{};
    std::uint64_t deals{};
    [[nodiscard]] bool play(unsigned policy) const;
};

class Policy {
public:
    Policy();
    [[nodiscard]] bool play(Hole player, unsigned restriction) const;
    [[nodiscard]] unsigned preflop_mask(Hole player) const;
    [[nodiscard]] bool bet_flop(Hole player, Flop flop) const;
    [[nodiscard]] bool bet_turn(Hole player, Flop flop, Card turn) const;
    struct Decisions {
        bool flop;
        bool turn;
    };
    [[nodiscard]] Decisions decisions(Hole player, Flop flop, Card turn) const;
    void save(const std::filesystem::path& path) const;
    [[nodiscard]] static Policy load(const std::filesystem::path& path);
    bool operator==(const Policy&) const = default;

private:
    friend struct ExactResult;
    std::array<std::uint8_t, hole_classes> preflop_{};
    std::vector<std::uint64_t> optional_;
};

struct ExactResult {
    std::array<HandResult, hole_classes> hands;
    std::array<Totals, policy_names.size()> totals;
    std::array<Totals, policy_names.size()> frozen_preflop;
    Policy policy;
    unsigned partitions{};
    unsigned concrete_flops{};
    double seconds{};
    [[nodiscard]] bool full() const { return partitions == canonical_flops; }
    [[nodiscard]] std::uint64_t deals() const;
    void finish_preflop();
    void set_optional(unsigned orbit, unsigned pair, std::uint64_t mask);
};

[[nodiscard]] ExactResult solve_exact(unsigned workers, unsigned partitions = canonical_flops);
struct FlopProfile {
    double score_seconds{};
    double sort_seconds{};
    double count_seconds{};
};

// Reads the same grouped turn counts used by the exact engine for an arbitrary flop.
[[nodiscard]] FlopDecision solve_flop_grouped(Hole player, Flop flop, FlopProfile* profile = nullptr);

} // namespace thbp
