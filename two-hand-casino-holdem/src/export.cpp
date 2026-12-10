#include "two_hand/research.hpp"

#include <fstream>
#include <iomanip>
#include <locale>

#ifndef TWO_HAND_REVISION
#define TWO_HAND_REVISION "unknown"
#endif

namespace two_hand {
namespace {

struct Signs {
    std::uint64_t both_profit{};
    std::uint64_t both_loss{};
    std::uint64_t any_profit{};
    std::uint64_t round_profit{};
};
Signs signs(const Metrics& row, Antes antes) {
    Signs result;
    for (std::size_t a = 0; a < bins; ++a) {
        for (std::size_t b = 0; b < bins; ++b) {
            const auto x = payoffs[a] * static_cast<int>(antes[0]);
            const auto y = payoffs[b] * static_cast<int>(antes[1]);
            const auto n = row.joint[a][b];
            result.both_profit += x > 0 && y > 0 ? n : 0;
            result.both_loss += x < 0 && y < 0 ? n : 0;
            result.any_profit += x > 0 || y > 0 ? n : 0;
            result.round_profit += x + y > 0 ? n : 0;
        }
    }
    return result;
}

std::ofstream file(const std::filesystem::path& path) {
    std::ofstream out(path);
    out.imbue(std::locale::classic());
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << std::setprecision(17);
    return out;
}

void json_interval(std::ostream& out, const Interval& ci, double scale = 1) {
    out << "{\"estimate\":" << ci.estimate / scale << ",\"se\":" << ci.se / scale
        << ",\"lower95\":" << ci.lower / scale << ",\"upper95\":" << ci.upper / scale << '}';
}
template <typename Array> void json_array(std::ostream& out, const Array& row) {
    out << '[';
    for (std::size_t i = 0; i < row.size(); ++i) {
        out << (i ? "," : "") << row[i];
    }
    out << ']';
}

constexpr std::array<std::string_view, 6> outcome_labels{
    "Inactive", "Fold", "Dealer unqualified", "Qualifying win", "Qualifying loss", "Qualifying tie"};

} // namespace

void export_simulation(const Simulation& run, const std::filesystem::path& output) {
    std::filesystem::create_directories(output);
    const auto name = "simulation-" + std::to_string(run.rounds);
    auto json = file(output / (name + ".json"));
    auto csv = file(output / (name + ".csv"));
    json << "{\n  \"schema\":1,\"ruleset\":\"" << ruleset << "\",\"visibility\":\"" << visibility
         << "\",\"revision\":\"" << TWO_HAND_REVISION
         << "\",\"artifact\":\"two-hand-holdem-hidden-numerators-v1\",\"method\":\"seeded Monte Carlo\""
         << ",\"seed\":" << run.seed << ",\"rounds\":" << run.rounds
         << ",\"blocker_draws\":" << blocker_samples << ",\"blocker_seed\":" << policy_seed
         << ",\n  \"payoffs_in_ante_units\":";
    json_array(json, payoffs);
    json << ",\"outcome_order\":[\"inactive\",\"fold\",\"dealer_unqualified\",\"win\",\"loss\",\"tie\"]"
         << ",\"final_hand_counts\":[";
    json_array(json, run.ranks[0]);
    json << ',';
    json_array(json, run.ranks[1]);
    json << "],\n  \"scenarios\":[\n";
    csv << "ruleset,visibility,revision,seed,rounds,scenario,metric,value\n";
    for (std::size_t i = 0; i < scenarios.size(); ++i) {
        const auto& scenario = scenarios[i];
        const auto& row = run.metrics[i];
        const auto sign = signs(row, scenario.antes);
        const auto ante = scenario.antes[0] + scenario.antes[1];
        const auto ev = mean_interval(row.net, run.rounds);
        const auto edge = edge_interval(row, run.rounds);
        const auto paired = mean_interval(row.paired, run.rounds);
        const auto n = static_cast<double>(run.rounds);
        const auto variance = ev.se * ev.se * n;
        const auto cov = covariance(row, scenario.antes, run.rounds);
        const auto corr = correlation(row, scenario.antes, run.rounds);
        json << (i ? ",\n" : "") << "    {\"name\":\"" << scenario.name << "\",\"antes\":";
        json_array(json, scenario.antes);
        json << ",\"visible_mask\":" << scenario.visible << ",\"net_sum\":" << row.net.sum
             << ",\"stake_sum\":" << row.stake << ",\"ante_sum\":" << ante * run.rounds
             << ",\"variance_round_net\":" << variance << ",\"covariance\":" << cov
             << ",\"correlation\":" << corr << ",\"ev_per_ante\":";
        json_interval(json, ev, ante);
        json << ",\"edge_per_total_stake\":";
        json_interval(json, edge);
        json << ",\"paired_ev_gain_vs_split_blind_per_round\":";
        json_interval(json, paired);
        json << ",\"both_positive\":" << sign.both_profit << ",\"both_negative\":" << sign.both_loss
             << ",\"any_positive\":" << sign.any_profit << ",\"round_positive\":" << sign.round_profit
             << ",\"round_positive_rate\":";
        json_interval(json, event_interval(sign.round_profit, run.rounds));
        json << ",\"played\":";
        json_array(json, row.played);
        json << ",\"outcomes\":[";
        json_array(json, row.outcomes[0]);
        json << ',';
        json_array(json, row.outcomes[1]);
        json << "],\"joint\":[";
        const auto line = [&](std::string_view metric, auto value) {
            csv << ruleset << ',' << visibility << ',' << TWO_HAND_REVISION << ',' << run.seed << ','
                << run.rounds << ",\"" << scenario.name << "\",\"" << metric << "\"," << value << '\n';
        };
        line("ante_a", scenario.antes[0]);
        line("ante_b", scenario.antes[1]);
        line("net_sum", row.net.sum);
        line("stake_sum", row.stake);
        line("edge_per_ante", -ev.estimate / ante);
        line("edge_per_total_stake", edge.estimate);
        line("edge_total_stake_lower95", edge.lower);
        line("edge_total_stake_upper95", edge.upper);
        line("ev_per_ante_lower95", ev.lower / ante);
        line("ev_per_ante_upper95", ev.upper / ante);
        line("paired_round_ev", paired.estimate);
        line("paired_round_ev_lower95", paired.lower);
        line("paired_round_ev_upper95", paired.upper);
        line("variance_round_net", variance);
        line("covariance", cov);
        line("correlation", corr);
        line("both_positive", sign.both_profit);
        line("both_negative", sign.both_loss);
        line("any_positive", sign.any_profit);
        line("round_positive", sign.round_profit);
        for (std::size_t h = 0; h < 2; ++h) {
            const std::string prefix = h == 0 ? "A " : "B ";
            line(prefix + "played", row.played[h]);
            for (std::size_t k = 0; k < outcome_labels.size(); ++k) {
                line(prefix + std::string(outcome_labels[k]), row.outcomes[h][k]);
            }
            for (std::size_t k = 0; k < casino_holdem::category_names.size(); ++k) {
                line(prefix + std::string(casino_holdem::category_names[k]), run.ranks[h][k]);
            }
        }
        for (std::size_t a = 0; a < bins; ++a) {
            if (a) {
                json << ',';
            }
            json_array(json, row.joint[a]);
            for (std::size_t b = 0; b < bins; ++b) {
                line("joint " + std::to_string(payoffs[a]) + " " + std::to_string(payoffs[b]), row.joint[a][b]);
            }
        }
        json << "]}";
    }
    json << "\n  ]\n}\n";
    json.close();
    csv.close();
}

void write_report(const Policy& policy, const Benchmark& bench, std::span<const Simulation> runs,
                  const std::filesystem::path& output) {
    std::filesystem::create_directories(output);
    auto out = file(output / "report.md");
    out << std::fixed << std::setprecision(9)
        << "# 2 Hand Casino Hold’em research report\n\n"
        << "Ruleset `" << ruleset << "` · Visibility `" << visibility
        << "` · Build `" << TWO_HAND_REVISION << "`\n\n"
        << "## Conditional exact benchmark\n\n";
    const auto base = static_cast<double>(policy.baseline_net()) / casino_holdem::full_deals;
    out << "The known single-hand EV is **" << base << "** per Ante. It also applies per Ante "
           "to two hands played with the single-hand policy, by linearity of expectation. "
           "The sampled benchmark uses " << bench.samples << " uniformly drawn visible states, seed "
        << bench.seed << ", with " << completions << " exact completions per state. The global dual-visible edge is a sampled estimate.\n\n"
        << "| Quantity | Per Ante | 95% CI |\n| --- | ---: | ---: |\n"
        << "| Value of exact second-pair information | " << bench.gain.estimate << " | ["
        << bench.gain.lower << ", " << bench.gain.upper << "] |\n"
        << "| Estimated optimal dual-visible EV | " << base + bench.gain.estimate << " | ["
        << base + bench.gain.lower << ", " << base + bench.gain.upper << "] |\n"
        << "| Sampled blocker-policy regret | " << bench.regret.estimate << " | ["
        << bench.regret.lower << ", " << bench.regret.upper << "] |\n\n"
        << "The exact conditional policy changed " << bench.changed << " of " << 2 * bench.samples
        << " decisions. The sampled blocker policy changed " << bench.approximate_changed
        << ". The exact conditional benchmark counted " << bench.tied << " equal-EV decisions.\n\n"
        << "## Seeded simulation\n\n"
        << "The first four scenarios initially stake two units in total. EV and Ante edge use the sum of "
           "original Antes. Total-stake edge includes Play. Variance and paired net use full-round units. "
           "Paired differences are relative to two hands ignoring other cards.\n\n"
        << "| Rounds | Scenario | EV / Ante | Edge / Ante | Edge / total stake | EV 95% CI | Variance | Correlation |\n"
        << "| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (const auto& run : runs) {
        export_simulation(run, output);
        for (std::size_t i = 0; i < scenarios.size(); ++i) {
            const auto& sc = scenarios[i];
            const auto& row = run.metrics[i];
            const auto n = static_cast<double>(run.rounds);
            const auto ante = sc.antes[0] + sc.antes[1];
            const auto ev = mean_interval(row.net, run.rounds);
            out << "| " << run.rounds << " | " << sc.name << " | " << ev.estimate / ante << " | "
                << -100 * ev.estimate / ante << "% | " << 100 * edge_interval(row, run.rounds).estimate
                << "% | [" << ev.lower / ante << ", " << ev.upper / ante << "] | "
                << ev.se * ev.se * n << " | ";
            if (sc.antes[1]) {
                out << correlation(row, sc.antes, run.rounds);
            } else {
                out << "—";
            }
            out << " |\n";
        }
    }
    const auto& final = runs.back();
    out << "\n## Joint round outcomes at " << final.rounds
        << " rounds\n\nWin means positive net. Inactive hands contribute zero.\n\n"
        << "| Scenario | Both positive | Both negative | At least one positive | Net round positive |\n"
        << "| --- | ---: | ---: | ---: | ---: |\n";
    for (std::size_t i = 0; i < scenarios.size(); ++i) {
        const auto sign = signs(final.metrics[i], scenarios[i].antes);
        const auto pct = [&](std::uint64_t hits) { return 100 * static_cast<double>(hits) / final.rounds; };
        out << "| " << scenarios[i].name << " | " << pct(sign.both_profit) << "% | "
            << pct(sign.both_loss) << "% | " << pct(sign.any_profit) << "% | "
            << pct(sign.round_profit) << "% |\n";
    }
    out << "\n## Per-hand settlements\n\n"
        << "| Scenario | Hand | Inactive | Fold | Dealer unqualified | Qualifying win | Qualifying loss | Qualifying tie |\n"
        << "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (std::size_t i = 0; i < scenarios.size(); ++i) {
        for (std::size_t h = 0; h < 2; ++h) {
            out << "| " << scenarios[i].name << " | " << (h == 0 ? 'A' : 'B') << " |";
            for (const auto count : final.metrics[i].outcomes[h]) {
                out << ' ' << count << " |";
            }
            out << '\n';
        }
    }
    out << "\n## Final hand frequencies\n\n"
        << "| Best five of seven | Hand A | Hand B |\n| --- | ---: | ---: |\n";
    for (std::size_t k = 0; k < casino_holdem::category_names.size(); ++k) {
        out << "| " << casino_holdem::category_names[k];
        for (const auto& hand : final.ranks) {
            out << " | " << 100.0 * static_cast<double>(hand[k]) / final.rounds << '%';
        }
        out << " |\n";
    }
    out << "\nEach JSON and CSV contains integer event totals and joint payoff cells. "
           "Per-hand settlement outcomes and final category counts include folded rounds.\n";
    out.close();
}

} // namespace two_hand
