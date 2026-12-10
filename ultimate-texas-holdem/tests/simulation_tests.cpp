#include "ultimate_texas_holdem/simulation.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>

namespace {

using namespace ultimate_texas_holdem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

std::array<unsigned, 9> card_ids(const Deal& deal) {
    const auto& player = deal.player();
    const auto& dealer = deal.dealer();
    const auto& board = deal.board();
    return {player[0].id(), player[1].id(), dealer[0].id(), dealer[1].id(),
            board[0].id(), board[1].id(), board[2].id(), board[3].id(), board[4].id()};
}

void verify_sampling() {
    std::mt19937_64 random(42);
    // Known mt19937_64 prefix with unbiased bounded partial Fisher-Yates.
    require(card_ids(sample_deal(random)) == std::array<unsigned, 9>{14, 15, 2, 28, 9, 47, 8, 31, 42},
            "first seeded deal changed");
    require(card_ids(sample_deal(random)) == std::array<unsigned, 9>{37, 14, 1, 6, 50, 41, 40, 3, 18},
            "second seeded deal changed");

    std::mt19937_64 repeated(42);
    (void)sample_deal(repeated);
    (void)sample_deal(repeated);
    for (unsigned i = 0; i < 1'000; ++i) {
        auto actual = card_ids(sample_deal(random));
        require(actual == card_ids(sample_deal(repeated)), "seeded deal stream is not reproducible");
        std::ranges::sort(actual);
        require(actual.back() < casino_holdem::deck_size &&
                std::ranges::adjacent_find(actual) == actual.end(), "deal has invalid or duplicate cards");
    }
}

template<typename T, std::size_t N>
std::uint64_t total(const std::array<T, N>& counts) {
    return std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
}

void verify_aggregates(const SimulationResult& result) {
    const auto rounds = result.rounds;
    require(total(result.player_ranks) == rounds, "scheduled player ranks do not sum to rounds");
    for (const auto& row : result.policies) {
        const auto folds = row.outcomes[static_cast<std::size_t>(Outcome::fold)];
        const auto checks = static_cast<std::size_t>(Action::check);
        require(total(row.outcomes) == rounds && total(row.showdown_ranks) == rounds - folds,
                "terminal outcomes or showdown ranks do not reconcile");
        require(row.positive + row.zero + row.negative == rounds, "net signs do not reconcile");
        require(total(row.actions[0]) == rounds && total(row.actions[1]) == row.actions[0][checks] &&
                total(row.actions[2]) == row.actions[1][checks], "street counts do not reconcile");
        const auto calls = [&](std::size_t street, Action action) {
            return row.actions[street][static_cast<std::size_t>(action)] * play_multiplier(action);
        };
        const auto expected_play_stake = ante_units * (calls(0, Action::play_3x) + calls(0, Action::play_4x) +
                                                       calls(1, Action::play_2x) + calls(2, Action::play_1x));
        require(row.wager_stake == std::array<std::uint64_t, 3>{ante_units * rounds, ante_units * rounds,
                                                                expected_play_stake},
                "wager stakes do not reconcile");
        std::uint64_t count = 0;
        std::int64_t net = 0;
        std::uint64_t squared = 0;
        std::uint64_t profitable = 0;
        std::uint64_t losing = 0;
        for (const auto& [payoff, frequency] : row.payoffs) {
            count += frequency;
            net += payoff * static_cast<std::int64_t>(frequency);
            squared += static_cast<std::uint64_t>(payoff * payoff) * frequency;
            if (payoff > 0) profitable += frequency;
            if (payoff < 0) losing += frequency;
        }
        require(count == rounds && net == row.net() && squared == row.net_squared &&
                profitable == row.positive && losing == row.negative,
                "payoff histogram does not reconcile with moments and net signs");

        for (std::size_t street = 0; street < row.actions.size(); ++street) {
            for (std::size_t action = 0; action < row.actions[street].size(); ++action) {
                require(row.actions[street][action] == 0 ||
                        legal_action(static_cast<Street>(street), static_cast<Action>(action)),
                        "policy recorded an illegal street action");
            }
        }
        for (std::size_t outcome = 0; outcome < row.outcomes.size(); ++outcome) {
            require(row.qualified_outcomes[outcome] <= row.outcomes[outcome],
                    "qualified outcomes exceed all outcomes");
        }
    }

    const auto check = static_cast<std::size_t>(Action::check);
    require(result.policies[1].actions[0][check] == rounds, "forced flop policy bet preflop");
    require(result.policies[2].actions[0][check] == rounds && result.policies[2].actions[1][check] == rounds,
            "forced river policy bet early");
    const auto best = result.policies[0].net();
    const auto flop = result.policies[1].net();
    const auto river = result.policies[2].net();
    require(result.paired[0].net == best - flop && result.paired[1].net == best - river &&
            result.paired[2].net == flop - river, "paired net totals do not reconcile");
}

} // namespace

int main(int argc, char** argv) {
    try {
        verify_sampling();
        if (argc == 2) {
            const auto policy = ExactPolicy::load(argv[1]);
            // Includes a single-deal final batch in the parallel run.
            const auto serial = simulate(policy, 65'537, 42);
            verify_aggregates(serial);
            require(serial == simulate(policy, serial.rounds, serial.seed, 4),
                    "parallel totals differ from the serial seeded reference");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
