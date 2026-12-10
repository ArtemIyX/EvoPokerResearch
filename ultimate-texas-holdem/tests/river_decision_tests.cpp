#include "ultimate_texas_holdem/river_decision.hpp"
#include "ultimate_texas_holdem/river.hpp"

#include "casino_holdem/analysis.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>

int main() {
    using namespace ultimate_texas_holdem;
    try {
        auto deck = casino_holdem::standard_deck();
        std::mt19937_64 random(14);
        unsigned folds = 0;
        unsigned plays = 0;
        for (unsigned i = 0; i < 2048; ++i) {
            std::ranges::shuffle(deck, random);
            const RiverView view({deck[0], deck[1]}, {deck[2], deck[3], deck[4], deck[5], deck[6]});
            const bool decision = play_river(view);
            if (decision != solve_river(view).play()) {
                throw std::runtime_error("bounded river decision differed from full enumeration");
            }
            if (decision) ++plays;
            else ++folds;
        }
        if (!folds || !plays) {
            throw std::runtime_error("river decision parity must cover both actions");
        }
        const RiverView tied({parse_card("2c"), parse_card("3d")},
            {parse_card("As"), parse_card("Ks"), parse_card("Qs"), parse_card("Js"), parse_card("Ts")});
        if (!play_river(tied)) throw std::runtime_error("board-only tie should Play");

        const RiverView blocked_rank({parse_card("4c"), parse_card("4d")},
            {parse_card("4h"), parse_card("4s"), parse_card("6d"), parse_card("7c"), parse_card("9s")});
        const RiverView two_card_flush({parse_card("As"), parse_card("Ks")},
            {parse_card("2s"), parse_card("3s"), parse_card("4s"), parse_card("5d"), parse_card("7h")});
        for (const auto& view : {blocked_rank, two_card_flush}) {
            if (play_river(view) != solve_river(view).play()) {
                throw std::runtime_error("dealer card grouping changed the river decision");
            }
        }

        const RiverView tied_ev({parse_card("3c"), parse_card("7d")},
            {parse_card("2h"), parse_card("5h"), parse_card("Qh"), parse_card("3s"), parse_card("6h")});
        const auto exact = solve_river(tied_ev);
        if (exact.by_play[0].net != exact.by_play[1].net || play_river(tied_ev)) {
            throw std::runtime_error("equal Play and Fold EV should Fold on a four-suited board");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
