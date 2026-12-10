#pragma once

#include "casino_holdem/rules.hpp"

namespace thbp {

using casino_holdem::Board;
using casino_holdem::Card;
using casino_holdem::Category;
using casino_holdem::Flop;
using casino_holdem::Hole;
using casino_holdem::Score;
using casino_holdem::Seven;

inline constexpr std::string_view ruleset = "evolution-texas-holdem-bonus-poker-v2.7.4-main";
inline constexpr int fold_net = -1;
inline constexpr int maximum_stake = 5;

enum class Outcome { fold, win, loss, tie };

struct Wager {
    int net{};
    unsigned stake{};
    bool operator==(const Wager&) const = default;
};

struct Settlement {
    Outcome outcome;
    // Ante, preflop 2x, flop 1x, turn 1x.
    std::array<Wager, 4> wagers;
    [[nodiscard]] int net() const;
    [[nodiscard]] unsigned stake() const;
};

class Deal {
public:
    // The first three cards form the flop, then the turn and river.
    Deal(Hole player, Hole dealer, Board board);
    [[nodiscard]] const Hole& player() const { return player_; }
    [[nodiscard]] const Hole& dealer() const { return dealer_; }
    [[nodiscard]] const Board& board() const { return board_; }

private:
    Hole player_;
    Hole dealer_;
    Board board_;
};

[[nodiscard]] Settlement fold();
[[nodiscard]] Settlement settle_scores(Score player, Score dealer, bool flop_bet, bool turn_bet);
[[nodiscard]] Settlement settle(const Deal& deal, bool flop_bet, bool turn_bet);

} // namespace thbp
