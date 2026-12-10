#pragma once

#include "casino_holdem/analysis.hpp"

#include <optional>
#include <random>

namespace two_hand {

using casino_holdem::Card;
using casino_holdem::Cards;
using casino_holdem::Board;
using casino_holdem::Hole;
using casino_holdem::Flop;
using casino_holdem::Score;
using casino_holdem::Outcome;
using casino_holdem::Settlement;

inline constexpr std::string_view ruleset = "evolution-two-hand-casino-holdem-v2.7.4-main";
inline constexpr std::string_view visibility = "both-active-visible/one-active-hidden-control";
inline constexpr std::uint64_t states = 28'094'757'600;
inline constexpr std::uint64_t completions = 893'970;
inline constexpr std::uint64_t full_deals = states * completions;
inline constexpr auto payoffs = casino_holdem::returns;
inline constexpr std::size_t bins = payoffs.size();
using Antes = std::array<unsigned, 2>;
using Plays = unsigned;
using Joint = std::array<std::array<std::uint64_t, bins>, bins>;
using Outcomes = std::array<std::array<std::uint64_t, 5>, 2>;

struct State {
    State(Hole first, Hole second, Flop board);
    [[nodiscard]] const std::array<Hole, 2>& players() const { return players_; }
    [[nodiscard]] const Flop& flop() const { return flop_; }
    bool operator==(const State&) const = default;
private:
    std::array<Hole, 2> players_;
    Flop flop_;
};

struct DecisionView {
    std::array<std::optional<Hole>, 2> players;
    Flop flop;
    Antes antes;
};

class Deal {
public:
    Deal(State state, Hole dealer, Hole runout);
    [[nodiscard]] DecisionView view(Antes antes, unsigned visible_mask) const;
    [[nodiscard]] const State& state() const { return state_; }
    [[nodiscard]] std::array<Score, 3> scores() const;
private:
    State state_;
    Hole dealer_;
    Hole runout_;
};

struct Result {
    std::array<std::optional<Settlement>, 2> hands;
    std::array<int, 2> net{};
    unsigned stake{};
};

[[nodiscard]] Result settle(std::array<Score, 3> scores, Antes antes, Plays play);
[[nodiscard]] State canonical(const State& state);
[[nodiscard]] Deal sample_deal(std::mt19937_64& rng);
[[nodiscard]] State sample_state(std::mt19937_64& rng);

struct Conditional {
    Joint joint{};
    Outcomes outcomes{};
    std::uint64_t count{};
    void add(Settlement a, Settlement b, std::uint64_t count = 1);
    [[nodiscard]] std::array<std::int64_t, 2> play_net() const;
    [[nodiscard]] std::int64_t net(Plays play, Antes antes = {1, 1}) const;
    [[nodiscard]] Joint with_folds(Plays play) const;
    [[nodiscard]] Plays optimal(Antes antes = {1, 1},
                                unsigned bankroll = 6) const;
    bool operator==(const Conditional&) const = default;
};

// baseline iterates settlement for each dealer assignment. The normal oracle
// counts constant payoff ranges per final board and settles each occupied bin once.
[[nodiscard]] Conditional solve(const State& state, std::span<const Card> deck = {},
                                 bool baseline = false);
class BoardPrefix {
public:
    explicit BoardPrefix(Board board, std::span<const Card> deck = {});
    [[nodiscard]] Conditional count(const State& state) const;
    [[nodiscard]] const std::vector<Card>& available() const { return available_; }
private:
    Board board_;
    std::vector<Card> available_;
    std::vector<Score> scores_;
    std::array<std::vector<Score>, 52> member_scores_;
    std::array<Score, casino_holdem::pair_count> pair_scores_{};
    std::uint64_t mask_{};
};
[[nodiscard]] Conditional prefix_board(const Board& board, const State& state,
                                        std::span<const Card> deck = {});
[[nodiscard]] std::size_t bin(int net);
[[nodiscard]] std::uint64_t bounded(std::mt19937_64& rng, std::uint64_t bound);

} // namespace two_hand
