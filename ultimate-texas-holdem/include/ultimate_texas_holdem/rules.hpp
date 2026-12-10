#pragma once

#include "casino_holdem/rules.hpp"

#include <optional>

namespace ultimate_texas_holdem {

using casino_holdem::Board;
using casino_holdem::Card;
using casino_holdem::Category;
using casino_holdem::Flop;
using casino_holdem::Hole;
using casino_holdem::Score;
using casino_holdem::parse_card;

inline constexpr std::string_view ruleset = "evolution-ultimate-texas-holdem-v2.7.4";
inline constexpr int ante_units = 2;
inline constexpr int fold_net = -2 * ante_units;

enum class Street { preflop, flop, river };
enum class Action { check, fold, play_1x, play_2x, play_3x, play_4x };
enum class Outcome { fold, win, loss, tie };

[[nodiscard]] constexpr unsigned play_multiplier(Action action) {
    switch (action) {
    case Action::play_1x: return 1;
    case Action::play_2x: return 2;
    case Action::play_3x: return 3;
    case Action::play_4x: return 4;
    default: return 0;
    }
}

[[nodiscard]] constexpr bool legal_action(Street street, Action action) {
    switch (street) {
    case Street::preflop:
        return action == Action::check || action == Action::play_3x || action == Action::play_4x;
    case Street::flop:
        return action == Action::check || action == Action::play_2x;
    case Street::river:
        return action == Action::fold || action == Action::play_1x;
    }
    return false;
}

class BettingRound {
public:
    [[nodiscard]] Street street() const { return street_; }
    [[nodiscard]] bool finished() const { return action_.has_value(); }
    [[nodiscard]] std::optional<Action> terminal_action() const { return action_; }
    void apply(Action action);
private:
    Street street_ = Street::preflop;
    std::optional<Action> action_;
};

class PreflopView {
public:
    explicit PreflopView(Hole player);
    [[nodiscard]] const Hole& player() const { return player_; }
    bool operator==(const PreflopView&) const = default;
private:
    Hole player_;
};

class FlopView {
public:
    FlopView(Hole player, Flop flop);
    [[nodiscard]] const Hole& player() const { return player_; }
    [[nodiscard]] const Flop& flop() const { return flop_; }
    bool operator==(const FlopView&) const = default;
private:
    Hole player_;
    Flop flop_;
};

class RiverView {
public:
    RiverView(Hole player, Board board);
    [[nodiscard]] const Hole& player() const { return player_; }
    [[nodiscard]] const Board& board() const { return board_; }
    bool operator==(const RiverView&) const = default;
private:
    Hole player_;
    Board board_;
};

class Deal {
public:
    // The first three board cards are the flop.
    Deal(Hole player, Hole dealer, Board board);
    [[nodiscard]] const Hole& player() const { return player_; }
    [[nodiscard]] const Hole& dealer() const { return dealer_; }
    [[nodiscard]] const Board& board() const { return board_; }
    [[nodiscard]] PreflopView preflop_view() const;
    [[nodiscard]] FlopView flop_view() const;
    [[nodiscard]] RiverView river_view() const;
private:
    Hole player_;
    Hole dealer_;
    Board board_;
};

// One unit in these wager results equals half an Ante. Pushes retain their
// original stake and have zero net. A wager that was never placed has zero stake.
struct Wager {
    int net{};
    unsigned stake{};
    bool operator==(const Wager&) const = default;
};

struct Settlement {
    Outcome outcome;
    bool dealer_qualified; // Based on the supplied dealer hand, including on Fold.
    Wager ante;
    Wager blind;
    Wager play;
    Wager trips;
    [[nodiscard]] int main_net() const { return ante.net + blind.net + play.net; }
    [[nodiscard]] unsigned main_stake() const { return ante.stake + blind.stake + play.stake; }
    [[nodiscard]] int net() const { return main_net() + trips.net; }
    [[nodiscard]] unsigned stake() const { return main_stake() + trips.stake; }
    bool operator==(const Settlement&) const = default;
};

[[nodiscard]] constexpr bool dealer_qualifies(Score dealer) {
    return casino_holdem::category(dealer) >= Category::pair;
}

// The terminal action comes from a legal betting sequence or a fixed-action
// counterfactual. The Trips stake, when selected, equals one Ante.
[[nodiscard]] Settlement settle_scores(Score player, Score dealer, Action action, bool trips = false);
[[nodiscard]] Settlement settle(const Deal& deal, Action action, bool trips = false);

} // namespace ultimate_texas_holdem
