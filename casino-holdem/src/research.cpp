#include "casino_holdem/research.hpp"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <numeric>
#include <random>
#include <string>

#ifndef HOLD_EM_REVISION
#define HOLD_EM_REVISION "unknown"
#endif

namespace casino_holdem {
namespace {

std::uint64_t bounded(std::mt19937_64& rng, std::uint64_t bound) {
    const auto minimum = (0ULL - bound) % bound;
    auto value = rng();
    while (value < minimum) {
        value = rng();
    }
    return value % bound;
}

Interval estimate(double value, double variance, double n) {
    constexpr double normal95 = 1.959963984540054;
    variance = std::max(variance, 0.0);
    const auto se = std::sqrt(variance / n);
    return {value, variance, se, value - normal95 * se, value + normal95 * se};
}

double count(const Totals& totals) {
    if (totals.rounds() == 0) {
        throw std::invalid_argument("metrics require at least one round");
    }
    return static_cast<double>(totals.rounds());
}

double net_square(const Totals& totals) {
    double sum = 0;
    for (std::size_t i = 0; i < returns.size(); ++i) {
        sum += returns[i] * returns[i] * static_cast<double>(totals.payoff[i]);
    }
    return sum;
}

void interval_json(std::ostream& out, const Interval& ci, std::uint64_t n) {
    out << "{\"estimate\":" << ci.estimate;
    if (n > 1) {
        out << ",\"variance\":" << ci.variance << ",\"standard_error\":" << ci.se
            << ",\"lower95\":" << ci.lower << ",\"upper95\":" << ci.upper;
    }
    out << '}';
}

std::ofstream output_file(const std::filesystem::path& path) {
    std::ofstream out(path);
    out.imbue(std::locale::classic());
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << std::setprecision(17);
    return out;
}

void write_json(const Run& run, const std::filesystem::path& path) {
    auto out = output_file(path);
    out << "{\n  \"schema\":1,\"ruleset\":\"" << ruleset
        << "\",\"revision\":\"" << HOLD_EM_REVISION << "\",\"units\":\"Ante units or fractions\",\"method\":\""
        << (run.seed ? "seeded Monte Carlo" : "exact") << "\",\"seed\":";
    if (run.seed) {
        out << *run.seed;
    } else {
        out << "null";
    }
    const auto rounds = run.totals.front().rounds();
    out << ",\"rounds\":" << rounds << ",\n  \"policies\":[";
    for (std::size_t i = 0; i < policy_names.size(); ++i) {
        const auto& row = run.totals[i];
        const auto net = static_cast<double>(row.net());
        const auto n = static_cast<double>(rounds);
        out << (i == 0 ? "\n" : ",\n") << "    {\"policy\":\"" << policy_names[i] << "\""
            << ",\"net\":" << row.net() << ",\"ante_sum\":" << rounds
            << ",\"stake_sum\":" << row.stake() << ",\"ev_per_ante\":" << net / n
            << ",\"edge_per_ante\":" << -net / n
            << ",\"edge_per_total_stake\":" << -net / static_cast<double>(row.stake())
            << ",\"play_rate\":" << 1 - static_cast<double>(row.outcome[0]) / n
            << ",\"decision_disagreements\":" << run.disagreement[i]
            << ",\"paid_nonqualifying_net\":" << row.unqualified_net
            << ",\"qualifying_win_net\":" << row.win_net << ",\"outcomes\":{";
        for (std::size_t j = 0; j < outcome_names.size(); ++j) {
            out << (j == 0 ? "" : ",") << '"' << outcome_names[j] << "\":" << row.outcome[j];
        }
        out << "},\"payoff_counts\":{";
        for (std::size_t j = 0; j < returns.size(); ++j) {
            out << (j == 0 ? "" : ",") << '"' << returns[j] << "\":" << row.payoff[j];
        }
        out << '}';
        if (run.seed) {
            out << ",\"ev_interval\":";
            interval_json(out, ev_interval(row), rounds);
            out << ",\"stake_edge_interval\":";
            interval_json(out, stake_edge_interval(row), rounds);
            out << ",\"paired_ev_gain\":";
            interval_json(out, paired_interval(run.paired[i], rounds), rounds);
        }
        out << '}';
    }
    out << "\n  ],\"final_hand_counts\":{";
    for (std::size_t i = 0; i < category_names.size(); ++i) {
        out << (i == 0 ? "" : ",") << '"' << category_names[i] << "\":" << run.hands[i];
    }
    out << '}';
    if (!run.seed) {
        const auto groups = [&](std::string_view key, const auto& rows, const auto& name) {
            out << ",\n  \"" << key << "\":{";
            for (std::size_t i = 0; i < rows.size(); ++i) {
                out << (i == 0 ? "" : ",") << '"' << name(i) << "\":{\"rounds\":"
                    << rows[i].rounds << ",\"played\":" << rows[i].played
                    << ",\"net\":" << rows[i].net << '}';
            }
            out << '}';
        };
        groups("hole_classes", run.by_hole, [](std::size_t i) { return hole_name(static_cast<unsigned>(i)); });
        groups("flop_textures", run.by_texture, [](std::size_t i) { return texture_names[i]; });
    }
    out << "\n}\n";
    out.close();
}

void write_csv(const Run& run, const std::filesystem::path& path) {
    auto out = output_file(path);
    out << "ruleset,revision,method,seed,policy,metric,value\n";
    const auto add = [&](std::string_view policy, std::string_view metric, auto value) {
        out << ruleset << ',' << HOLD_EM_REVISION << ',' << (run.seed ? "simulation" : "exact") << ',';
        if (run.seed) {
            out << *run.seed;
        }
        out << ',' << policy << ',' << metric << ',' << value << '\n';
    };
    for (std::size_t i = 0; i < policy_names.size(); ++i) {
        const auto policy = policy_names[i];
        const auto& row = run.totals[i];
        add(policy, "rounds", row.rounds());
        add(policy, "net", row.net());
        add(policy, "ante_sum", row.rounds());
        add(policy, "stake_sum", row.stake());
        add(policy, "ev_per_ante", ev_interval(row).estimate);
        add(policy, "edge_per_ante", -ev_interval(row).estimate);
        add(policy, "edge_per_total_stake", stake_edge_interval(row).estimate);
        add(policy, "play_rate", 1 - static_cast<double>(row.outcome[0]) / count(row));
        add(policy, "decision_disagreements", run.disagreement[i]);
        for (std::size_t j = 0; j < outcome_names.size(); ++j) {
            add(policy, outcome_names[j], row.outcome[j]);
        }
        for (std::size_t j = 0; j < returns.size(); ++j) {
            add(policy, "net_" + std::to_string(returns[j]), row.payoff[j]);
        }
        if (run.seed && row.rounds() > 1) {
            const auto write_interval = [&](std::string_view name, const Interval& ci) {
                add(policy, std::string(name) + "_estimate", ci.estimate);
                add(policy, std::string(name) + "_variance", ci.variance);
                add(policy, std::string(name) + "_se", ci.se);
                add(policy, std::string(name) + "_lower95", ci.lower);
                add(policy, std::string(name) + "_upper95", ci.upper);
            };
            write_interval("ev", ev_interval(row));
            write_interval("stake_edge", stake_edge_interval(row));
            write_interval("paired_gain", paired_interval(run.paired[i], row.rounds()));
        }
    }
    for (std::size_t i = 0; i < category_names.size(); ++i) {
        add("all", category_names[i], run.hands[i]);
    }
    if (!run.seed) {
        const auto group = [&](std::string_view label, const GroupTotals& row) {
            add(label, "rounds", row.rounds);
            add(label, "played", row.played);
            add(label, "net", row.net);
        };
        for (std::size_t i = 0; i < run.by_hole.size(); ++i) {
            group(hole_name(static_cast<unsigned>(i)), run.by_hole[i]);
        }
        for (std::size_t i = 0; i < texture_names.size(); ++i) {
            group(texture_names[i], run.by_texture[i]);
        }
    }
    out.close();
}

} // namespace

Run simulate(const PolicyTable& table, std::uint64_t rounds, std::uint64_t seed) {
    if (rounds == 0 || rounds > max_simulation_rounds) {
        throw std::invalid_argument("simulation rounds must be in [1, 1000000000]");
    }
    Run result;
    result.seed = seed;
    const auto ordered = standard_deck();
    std::mt19937_64 random(seed);
    for (std::uint64_t n = 0; n < rounds; ++n) {
        auto deck = ordered;
        for (std::size_t card = 0; card < 9; ++card) {
            std::swap(deck[card], deck[card + bounded(random, deck.size() - card)]);
        }
        const Visible visible{{deck[0], deck[1]}, {deck[4], deck[5], deck[6]}};
        auto masks = detail::suit_masks(visible.flop());
        detail::add_card(masks, deck[7]);
        detail::add_card(masks, deck[8]);
        const auto player = detail::rank_pair(masks, deck[0], deck[1]);
        const auto dealer = detail::rank_pair(masks, deck[2], deck[3]);
        ++result.hands[static_cast<std::size_t>(category(player))];
        const auto played = settle_scores(player, dealer, true);
        constexpr Settlement folded{Outcome::fold, -1, 0};
        const std::array plays{table.play_flop(visible), table.play_hole(visible.player()),
                               simple_play(visible), true, false};
        const auto optimal = plays.front() ? played.net() : folded.net();
        for (std::size_t i = 0; i < plays.size(); ++i) {
            const auto row = plays[i] ? played : folded;
            result.totals[i].observe(row);
            result.disagreement[i] += plays[i] != plays.front();
            const auto diff = optimal - row.net();
            result.paired[i].sum += diff;
            result.paired[i].squares += static_cast<unsigned>(diff * diff);
        }
    }
    return result;
}

Interval ev_interval(const Totals& totals) {
    const auto n = count(totals);
    const auto net = static_cast<double>(totals.net());
    const auto mean = net / n;
    return estimate(mean, n > 1 ? (net_square(totals) - net * mean) / (n - 1) : 0, n);
}

Interval stake_edge_interval(const Totals& totals) {
    const auto n = count(totals);
    const auto fold = static_cast<double>(totals.outcome[0]);
    const auto net = static_cast<double>(totals.net());
    const auto stake = static_cast<double>(totals.stake());
    const auto ratio = net / stake;
    // Fold always has profit -1 and stake 1. Every other outcome has stake 3.
    const auto net_stake = 3 * net + 2 * fold;
    const auto stake_square = 9 * n - 8 * fold;
    const auto residuals = net_square(totals) - 2 * ratio * net_stake + ratio * ratio * stake_square;
    const auto mean_stake = stake / n;
    return estimate(-ratio, n > 1 ? residuals / ((n - 1) * mean_stake * mean_stake) : 0, n);
}

Interval paired_interval(const Difference& diff, std::uint64_t rounds) {
    if (rounds == 0) {
        throw std::invalid_argument("metrics require at least one round");
    }
    const auto n = static_cast<double>(rounds);
    const auto sum = static_cast<double>(diff.sum);
    const auto mean = sum / n;
    return estimate(mean, n > 1 ? (static_cast<double>(diff.squares) - sum * mean) / (n - 1) : 0, n);
}

void export_run(const Run& run, const std::filesystem::path& output, std::string_view stem) {
    std::filesystem::create_directories(output);
    write_json(run, output / (std::string(stem) + ".json"));
    write_csv(run, output / (std::string(stem) + ".csv"));
}

void write_report(const Run& exact_run, std::span<const Run> simulations,
                  const std::filesystem::path& output) {
    export_run(exact_run, output, "exact");
    auto out = output_file(output / "report.md");
    out << std::fixed << std::setprecision(9)
        << "# Casino Hold’em research report\n\n"
        << "Ruleset `" << ruleset << "` · Build revision `" << HOLD_EM_REVISION << "`\n\n"
        << "Each round starts with a one-unit Ante. All main stakes include an additional two "
           "units when the player chooses Play. Qualifying win rate uses only qualifying showdowns "
           "and includes ties in its denominator. Profit rate uses all rounds.\n\n"
        << "| Run | Policy | EV / Ante | Edge / Ante | Edge / total stake | Play rate | "
           "Qualifying win rate | Profit rate |\n"
        << "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    const auto summary = [&](const Run& run) {
        for (std::size_t i = 0; i < policy_names.size(); ++i) {
            const auto& row = run.totals[i];
            const auto n = count(row);
            const auto showdown = row.outcome[2] + row.outcome[3] + row.outcome[4];
            const auto profit = n - static_cast<double>(row.payoff[0] + row.payoff[1] + row.payoff[2]);
            out << "| " << (run.seed ? std::to_string(row.rounds()) : "Exact") << " | " << policy_names[i]
                << " | " << ev_interval(row).estimate << " | " << -100 * ev_interval(row).estimate
                << "% | " << 100 * stake_edge_interval(row).estimate << "% | "
                << 100 * (1 - static_cast<double>(row.outcome[0]) / n) << "% | ";
            if (showdown != 0) {
                out << 100 * static_cast<double>(row.outcome[2]) / static_cast<double>(showdown) << '%';
            } else {
                out << "—";
            }
            out << " | " << 100 * profit / n << "% |\n";
        }
    };
    summary(exact_run);
    for (const auto& run : simulations) {
        summary(run);
        export_run(run, output, "simulation-" + std::to_string(run.totals.front().rounds()));
    }
    out << "\n## Optimal flop policy uncertainty\n\n"
        << "| Rounds | Seed | EV SE | EV 95% CI | Total-stake edge 95% CI | EV error in SEs | Paired flop gain |\n"
        << "| ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    const auto truth = ev_interval(exact_run.totals.front()).estimate;
    for (const auto& run : simulations) {
        const auto n = run.totals.front().rounds();
        const auto ev = ev_interval(run.totals.front());
        const auto edge = stake_edge_interval(run.totals.front());
        const auto gain = paired_interval(run.paired[1], n);
        out << "| " << n << " | " << *run.seed << " | " << ev.se << " | [" << ev.lower << ", "
            << ev.upper << "] | [" << 100 * edge.lower << "%, " << 100 * edge.upper
            << "%] | " << (ev.se > 0 ? (ev.estimate - truth) / ev.se : 0)
            << " | " << gain.estimate << " [" << gain.lower << ", " << gain.upper << "] |\n";
    }
    out << "\n## Final player hand frequency\n\n"
        << "Counts include all deals, including folds. Exact counts cover each seven-card set once.\n\n"
        << "| Hand | Exact count | Exact chance |";
    for (const auto& run : simulations) {
        out << ' ' << run.totals.front().rounds() << " rounds |";
    }
    out << "\n| --- | ---: | ---: |";
    for (std::size_t i = 0; i < simulations.size(); ++i) {
        out << " ---: |";
    }
    out << '\n';
    const auto seven_sets = std::accumulate(exact_run.hands.begin(), exact_run.hands.end(), std::uint64_t{0});
    for (std::size_t i = 0; i < category_names.size(); ++i) {
        out << "| " << category_names[i] << " | " << exact_run.hands[i] << " | "
            << 100 * static_cast<double>(exact_run.hands[i]) / static_cast<double>(seven_sets) << "% |";
        for (const auto& sample : simulations) {
            out << ' ' << sample.hands[i] << " |";
        }
        out << '\n';
    }
    out << "\n## Flop textures under optimal play\n\n"
        << "A flop with three of a kind is grouped with paired flops.\n\n"
        << "| Texture | Deals | Play rate | EV / Ante |\n| --- | ---: | ---: | ---: |\n";
    for (std::size_t i = 0; i < texture_names.size(); ++i) {
        const auto& row = exact_run.by_texture[i];
        if (row.rounds == 0) {
            continue;
        }
        const auto rounds = static_cast<double>(row.rounds);
        out << "| " << texture_names[i] << " | " << row.rounds << " | "
            << 100 * static_cast<double>(row.played) / rounds << "% | "
            << static_cast<double>(row.net) / rounds << " |\n";
    }
    out << "\nAll 169 starting hand classes, including AKs and AKo, are available in the exact data export.\n";
    out << "\n## Optimal flop policy payoff counts\n\n| Net Ante units | Exact deals |";
    for (const auto& sample : simulations) {
        out << ' ' << sample.totals.front().rounds() << " rounds |";
    }
    out << "\n| ---: | ---: |";
    for (std::size_t i = 0; i < simulations.size(); ++i) {
        out << " ---: |";
    }
    out << '\n';
    for (std::size_t i = 0; i < returns.size(); ++i) {
        out << "| " << returns[i] << " | " << exact_run.totals.front().payoff[i] << " |";
        for (const auto& sample : simulations) {
            out << ' ' << sample.totals.front().payoff[i] << " |";
        }
        out << '\n';
    }
    out << "\nJSON and CSV exports include integer net and stake totals and the individual outcome counts.\n";
    out.close();
}

} // namespace casino_holdem
