#include "report_format.hpp"

#include "report_data.hpp"
#include "simulation_statistics.hpp"

#include <cmath>
#include <concepts>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace three_card_poker::report {
namespace {

using statistics::Estimate;
using statistics::Interval;
using statistics::edge_per_staked;
using statistics::mean_estimate;
using statistics::wilson_interval;
using statistics::z95;

constexpr auto schema_version = 1;
constexpr std::string_view rng_name = "mt19937_64";
constexpr std::string_view deal_method = "partial Fisher-Yates with rejection before modulo";
constexpr std::string_view simulated_population = "simulated rounds";

double divide(auto numerator, auto denominator)
{
    return static_cast<double>(numerator) / static_cast<double>(denominator);
}

std::optional<double> rate(Rate sample)
{
    if (sample.total == 0) {
        return std::nullopt;
    }
    return divide(sample.count, sample.total);
}

std::optional<double> rate_delta(const RateRow& row)
{
    const auto exact = rate(row.exact);
    const auto simulated = rate(row.simulated);
    if (!exact || !simulated) {
        return std::nullopt;
    }
    return *simulated - *exact;
}

std::optional<Interval> normal_interval(Estimate estimate, double scale = 1.0)
{
    if (!estimate.standard_error) {
        return std::nullopt;
    }
    const auto center = estimate.value * scale;
    const auto radius = z95 * *estimate.standard_error * std::abs(scale);
    return Interval{center - radius, center + radius};
}

struct WagerView {
    std::uint64_t outcomes;
    std::uint64_t stake_sum;
    std::int64_t net_sum;
    std::optional<std::uint64_t> profitable;
    std::optional<double> hit_rate;
    std::optional<Interval> hit_rate_ci;
    double ev;
    std::optional<Interval> ev_ci;
    double edge_initial;
    std::optional<Interval> edge_initial_ci;
    double edge_staked;
    std::optional<Interval> edge_staked_ci;
};

struct WagerComparison {
    WagerView exact;
    WagerView simulated;
};

WagerComparison wager_comparison(const EconomicsRow& row, std::uint64_t rounds)
{
    const auto initial_scale = -100.0 / row.initial_stake;
    const auto exact_ev = divide(row.exact_net_sum, row.exact_outcomes);
    const auto ev = mean_estimate(row.simulated.net_sum, row.simulated.net_squared_sum, rounds);
    const auto stake_edge = edge_per_staked(row.simulated, rounds);
    return {
        {row.exact_outcomes, row.exact_stake_sum, row.exact_net_sum, row.exact_profitable,
         row.exact_profitable ? rate({*row.exact_profitable, row.exact_outcomes}) : std::nullopt,
         std::nullopt, exact_ev, std::nullopt, initial_scale * exact_ev, std::nullopt,
         -100.0 * divide(row.exact_net_sum, row.exact_stake_sum), std::nullopt},
        {rounds, row.simulated.stake_sum, row.simulated.net_sum, row.simulated.profitable,
         rate({row.simulated.profitable, rounds}), wilson_interval(row.simulated.profitable, rounds),
         ev.value, normal_interval(ev), initial_scale * ev.value, normal_interval(ev, initial_scale),
         stake_edge.value, normal_interval(stake_edge)}
    };
}

double strategy_ev(const StrategyRow& row)
{
    return divide(row.net_sum, row.outcomes);
}

double optimal_ev(const Data& data)
{
    return data.strategies[0].id == "optimal" ? strategy_ev(data.strategies[0])
                                             : strategy_ev(data.strategies[1]);
}

void json_value(std::ostream& out, std::string_view value)
{
    constexpr std::string_view hex = "0123456789abcdef";
    out << '"';
    for (const unsigned char ch : value) {
        switch (ch) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        default:
            if (ch < 32) {
                out << "\\u00" << hex[ch >> 4] << hex[ch & 15];
            } else {
                out << static_cast<char>(ch);
            }
        }
    }
    out << '"';
}

void json_value(std::ostream& out, std::integral auto value)
{
    out << value;
}

void json_value(std::ostream& out, double value)
{
    if (std::isfinite(value)) {
        out << value;
    } else {
        out << "null";
    }
}

void json_value(std::ostream& out, Interval interval)
{
    out << "{\"lower\":";
    json_value(out, interval.lower);
    out << ",\"upper\":";
    json_value(out, interval.upper);
    out << '}';
}

template<typename Value>
void json_value(std::ostream& out, const std::optional<Value>& value)
{
    if (value) {
        json_value(out, *value);
    } else {
        out << "null";
    }
}

class JsonObject {
public:
    explicit JsonObject(std::ostream& out) : out_(out) { out_ << '{'; }

    template<typename Value>
    void field(std::string_view key, const Value& value)
    {
        if (!first_) {
            out_ << ',';
        }
        first_ = false;
        json_value(out_, key);
        out_ << ':';
        if constexpr (std::invocable<Value, std::ostream&>) {
            value(out_);
        } else {
            json_value(out_, value);
        }
    }

    void end() { out_ << '}'; }

private:
    std::ostream& out_;
    bool first_ = true;
};

void json_array(std::ostream& out, const auto& rows, const auto& write_row)
{
    out << '[';
    bool first = true;
    for (const auto& row : rows) {
        if (!first) {
            out << ',';
        }
        first = false;
        write_row(out, row);
    }
    out << ']';
}

void json_sample(std::ostream& out, Rate sample, bool simulated)
{
    JsonObject object(out);
    object.field("count", sample.count);
    object.field("denominator", sample.total);
    object.field("rate", rate(sample));
    object.field("ci95", simulated ? wilson_interval(sample.count, sample.total) : std::nullopt);
    object.end();
}

void json_rate(std::ostream& out, const RateRow& row)
{
    JsonObject object(out);
    object.field("id", row.id);
    object.field("label", row.label);
    object.field("population", row.population);
    object.field("exact", [&](std::ostream& child) { json_sample(child, row.exact, false); });
    object.field("simulated", [&](std::ostream& child) { json_sample(child, row.simulated, true); });
    object.field("delta", rate_delta(row));
    object.end();
}

void json_wager(std::ostream& out, const WagerView& wager)
{
    JsonObject object(out);
    object.field("outcomes", wager.outcomes);
    object.field("stake_sum", wager.stake_sum);
    object.field("net_sum", wager.net_sum);
    object.field("profitable", wager.profitable);
    object.field("hit_rate", wager.hit_rate);
    object.field("hit_rate_ci95", wager.hit_rate_ci);
    object.field("ev", wager.ev);
    object.field("ev_ci95", wager.ev_ci);
    object.field("edge_per_initial_percent", wager.edge_initial);
    object.field("edge_per_initial_ci95", wager.edge_initial_ci);
    object.field("edge_per_staked_percent", wager.edge_staked);
    object.field("edge_per_staked_ci95", wager.edge_staked_ci);
    object.field("rtp_per_initial_percent", 100.0 - wager.edge_initial);
    object.field("rtp_per_staked_percent", 100.0 - wager.edge_staked);
    object.end();
}

void json_economics(std::ostream& out, const EconomicsRow& row, std::uint64_t rounds)
{
    const auto [exact, simulated] = wager_comparison(row, rounds);
    JsonObject object(out);
    object.field("id", row.id);
    object.field("label", row.label);
    object.field("exact_population", row.exact_population);
    object.field("initial_stake", row.initial_stake);
    object.field("exact", [&](std::ostream& child) { json_wager(child, exact); });
    object.field("simulated", [&](std::ostream& child) { json_wager(child, simulated); });
    object.field("delta", [&](std::ostream& child) {
        JsonObject delta(child);
        delta.field("ev", simulated.ev - exact.ev);
        delta.field("edge_per_initial_pp", simulated.edge_initial - exact.edge_initial);
        delta.field("edge_per_staked_pp", simulated.edge_staked - exact.edge_staked);
        delta.end();
    });
    object.end();
}

void json_strategy(std::ostream& out, const StrategyRow& row, double optimum)
{
    const auto ev = strategy_ev(row);
    JsonObject object(out);
    object.field("id", row.id);
    object.field("label", row.label);
    object.field("mode", "exact");
    object.field("outcomes", row.outcomes);
    object.field("played", row.played);
    object.field("stake_sum", row.stake_sum);
    object.field("net_sum", row.net_sum);
    object.field("play_rate", divide(row.played, row.outcomes));
    object.field("ev", ev);
    object.field("edge_per_ante_percent", -100.0 * ev);
    object.field("edge_per_staked_percent", -100.0 * divide(row.net_sum, row.stake_sum));
    object.field("ev_delta_from_optimal", ev - optimum);
    object.end();
}

void write_json(std::ostream& out, const Data& data)
{
    const auto& options = data.options;
    const auto optimum = optimal_ev(data);
    JsonObject root(out);
    root.field("schema_version", schema_version);
    root.field("metadata", [&](std::ostream& child) {
        JsonObject metadata(child);
        metadata.field("ruleset", ruleset_id);
        metadata.field("paytable", paytable_id);
        metadata.field("policy", policy_id);
        metadata.field("rounds", options.rounds);
        metadata.field("seed", std::to_string(options.seed));
        metadata.field("workers", options.workers);
        metadata.field("revision", options.revision);
        metadata.field("rng", rng_name);
        metadata.field("deal_method", deal_method);
        metadata.field("modes", [](std::ostream& modes) { modes << "[\"exact\",\"simulated\"]"; });
        metadata.end();
    });
    root.field("outcomes", [&](std::ostream& child) { json_array(child, data.outcomes, json_rate); });
    root.field("hand_frequencies", [&](std::ostream& child) {
        json_array(child, data.hand_frequencies, json_rate);
    });
    root.field("economics", [&](std::ostream& child) {
        json_array(child, data.economics, [&](std::ostream& row_out, const EconomicsRow& row) {
            json_economics(row_out, row, options.rounds);
        });
    });
    root.field("strategies", [&](std::ostream& child) {
        json_array(child, data.strategies, [&](std::ostream& row_out, const StrategyRow& row) {
            json_strategy(row_out, row, optimum);
        });
    });
    root.field("strategy_comparison", [&](std::ostream& child) {
        JsonObject strategy(child);
        strategy.field("player_hands", data.player_hands);
        strategy.field("disagreements", data.disagreements);
        strategy.field("equal_ev_hands", data.equal_ev_hands);
        strategy.end();
    });
    root.end();
    out << '\n';
}

void csv_value(std::ostream& out, std::string_view value)
{
    if (value.find_first_of(",\"\r\n") == std::string_view::npos) {
        out << value;
        return;
    }
    out << '"';
    for (const char ch : value) {
        if (ch == '"') {
            out << '"';
        }
        out << ch;
    }
    out << '"';
}

void csv_value(std::ostream& out, std::integral auto value)
{
    out << value;
}

void csv_value(std::ostream& out, double value)
{
    if (std::isfinite(value)) {
        out << value;
    }
}

template<typename Value>
void csv_value(std::ostream& out, const std::optional<Value>& value)
{
    if (value) {
        csv_value(out, *value);
    }
}

struct CsvRow {
    std::ostream& out;
    std::string_view section;
    std::string_view id;
    std::string_view label;
    std::string_view mode;
    std::string_view population;

    void metric(std::string_view metric_name, const auto& value, std::optional<Interval> ci = {},
                std::optional<std::uint64_t> count = {}, std::optional<std::uint64_t> denominator = {}) const
    {
        for (const auto field : {section, id, label, mode, population, metric_name}) {
            csv_value(out, field);
            out << ',';
        }
        csv_value(out, value);
        out << ',';
        if (ci) {
            csv_value(out, ci->lower);
        }
        out << ',';
        if (ci) {
            csv_value(out, ci->upper);
        }
        out << ',';
        csv_value(out, count);
        out << ',';
        csv_value(out, denominator);
        out << '\n';
    }
};

void csv_rates(std::ostream& out, std::string_view section, const std::vector<RateRow>& rows)
{
    for (const auto& row : rows) {
        const CsvRow exact{out, section, row.id, row.label, "exact", row.population};
        const CsvRow simulated{out, section, row.id, row.label, "simulated", row.population};
        const CsvRow delta{out, section, row.id, row.label, "delta", row.population};
        exact.metric("rate", rate(row.exact), {}, row.exact.count, row.exact.total);
        simulated.metric("rate", rate(row.simulated), wilson_interval(row.simulated.count, row.simulated.total),
                         row.simulated.count, row.simulated.total);
        delta.metric("rate", rate_delta(row));
    }
}

void csv_wager(const CsvRow& row, const WagerView& wager)
{
    row.metric("outcomes", wager.outcomes);
    row.metric("stake_sum", wager.stake_sum);
    row.metric("net_sum", wager.net_sum);
    row.metric("hit_rate", wager.hit_rate, wager.hit_rate_ci, wager.profitable, wager.outcomes);
    row.metric("ev", wager.ev, wager.ev_ci);
    row.metric("edge_per_initial_percent", wager.edge_initial, wager.edge_initial_ci);
    row.metric("edge_per_staked_percent", wager.edge_staked, wager.edge_staked_ci);
    row.metric("rtp_per_initial_percent", 100.0 - wager.edge_initial);
    row.metric("rtp_per_staked_percent", 100.0 - wager.edge_staked);
}

void write_csv(std::ostream& out, const Data& data)
{
    out << "section,id,label,mode,population,metric,value,ci95_lower,ci95_upper,count,denominator\n";
    const auto& options = data.options;
    const CsvRow metadata{out, "metadata", "", "", "", ""};
    metadata.metric("schema_version", schema_version);
    metadata.metric("ruleset", ruleset_id);
    metadata.metric("paytable", paytable_id);
    metadata.metric("policy", policy_id);
    metadata.metric("rounds", options.rounds);
    metadata.metric("seed", std::to_string(options.seed));
    metadata.metric("workers", options.workers);
    metadata.metric("revision", options.revision);
    metadata.metric("rng", rng_name);
    metadata.metric("deal_method", deal_method);
    csv_rates(out, "outcomes", data.outcomes);
    csv_rates(out, "hand_frequencies", data.hand_frequencies);
    for (const auto& row : data.economics) {
        const auto [exact, simulated] = wager_comparison(row, options.rounds);
        const CsvRow exact_row{out, "economics", row.id, row.label, "exact", row.exact_population};
        const CsvRow simulated_row{out, "economics", row.id, row.label, "simulated", simulated_population};
        const CsvRow basis{out, "economics", row.id, row.label, "", ""};
        const CsvRow comparison{out, "economics", row.id, row.label, "delta", ""};
        basis.metric("initial_stake", row.initial_stake);
        csv_wager(exact_row, exact);
        csv_wager(simulated_row, simulated);
        comparison.metric("ev", simulated.ev - exact.ev);
        comparison.metric("edge_per_initial_pp", simulated.edge_initial - exact.edge_initial);
        comparison.metric("edge_per_staked_pp", simulated.edge_staked - exact.edge_staked);
    }
    const auto optimum = optimal_ev(data);
    for (const auto& row : data.strategies) {
        const CsvRow strategy{out, "strategies", row.id, row.label, "exact", "deals"};
        const auto ev = strategy_ev(row);
        strategy.metric("play_rate", divide(row.played, row.outcomes), {}, row.played, row.outcomes);
        strategy.metric("stake_sum", row.stake_sum);
        strategy.metric("net_sum", row.net_sum);
        strategy.metric("ev", ev);
        strategy.metric("edge_per_ante_percent", -100.0 * ev);
        strategy.metric("edge_per_staked_percent", -100.0 * divide(row.net_sum, row.stake_sum));
        strategy.metric("ev_delta_from_optimal", ev - optimum);
    }
    const CsvRow strategy_comparison{out, "strategy_comparison", "", "", "exact", "player hands"};
    strategy_comparison.metric("player_hands", data.player_hands);
    strategy_comparison.metric("disagreements", data.disagreements);
    strategy_comparison.metric("equal_ev_hands", data.equal_ev_hands);
}

void markdown_value(std::ostream& out, std::optional<double> value, double scale = 1.0,
                    std::string_view suffix = {})
{
    if (value) {
        out << *value * scale << suffix;
    } else {
        out << "n/a";
    }
}

void markdown_interval(std::ostream& out, std::optional<Interval> interval, double scale = 1.0,
                       std::string_view suffix = {})
{
    if (interval) {
        out << '[' << interval->lower * scale << ", " << interval->upper * scale << ']' << suffix;
    } else {
        out << "n/a";
    }
}

void markdown_delta(std::ostream& out, std::optional<double> value, double scale,
                    std::string_view suffix = {})
{
    out << std::showpos;
    markdown_value(out, value, scale, suffix);
    out << std::noshowpos;
}

void markdown_rates(std::ostream& out, const std::vector<RateRow>& rows)
{
    out << "| Event | Eligible population | Exact count | Exact rate | Simulated count | "
           "Simulated rate | Simulated 95% Wilson CI | Delta (pp) |\n"
        << "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (const auto& row : rows) {
        out << "| " << row.label << " | " << row.population << " | " << row.exact.count << '/'
            << row.exact.total << " | ";
        markdown_value(out, rate(row.exact), 100.0, "%");
        out << " | " << row.simulated.count << '/' << row.simulated.total << " | ";
        markdown_value(out, rate(row.simulated), 100.0, "%");
        out << " | ";
        markdown_interval(out, wilson_interval(row.simulated.count, row.simulated.total), 100.0, "%");
        out << " | ";
        markdown_delta(out, rate_delta(row), 100.0);
        out << " |\n";
    }
}

void markdown_economics(std::ostream& out, const Data& data)
{
    out << "| Wager | Initial stake (units) | Exact hit rate | Simulated hit rate (95% Wilson CI) | "
           "Exact EV | Simulated EV (95% CI) | EV delta |\n"
        << "| --- | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (const auto& row : data.economics) {
        const auto [exact, simulated] = wager_comparison(row, data.options.rounds);
        out << "| " << row.label << " | " << row.initial_stake << " | ";
        markdown_value(out, exact.hit_rate, 100.0, "%");
        out << " | ";
        markdown_value(out, simulated.hit_rate, 100.0, "%");
        out << " ";
        markdown_interval(out, simulated.hit_rate_ci, 100.0, "%");
        out << " | " << exact.ev << " | " << simulated.ev << ' ';
        markdown_interval(out, simulated.ev_ci);
        out << " | ";
        markdown_delta(out, simulated.ev - exact.ev, 1.0);
        out << " |\n";
    }
    out << "\n| Wager | Stake basis | Exact edge | Simulated edge (95% CI) | Edge delta (pp) | "
           "Exact RTP | Simulated RTP |\n"
        << "| --- | --- | ---: | ---: | ---: | ---: | ---: |\n";
    for (const auto& row : data.economics) {
        const auto [exact, simulated] = wager_comparison(row, data.options.rounds);
        const auto line = [&](std::string_view basis, double before, double after, std::optional<Interval> ci) {
            out << "| " << row.label << " | " << basis << " | " << before << "% | " << after << "% ";
            markdown_interval(out, ci, 1.0, "%");
            out << " | ";
            markdown_delta(out, after - before, 1.0);
            out << " | " << 100.0 - before << "% | " << 100.0 - after << "% |\n";
        };
        line("Initial stake", exact.edge_initial, simulated.edge_initial, simulated.edge_initial_ci);
        line("Total stake", exact.edge_staked, simulated.edge_staked, simulated.edge_staked_ci);
    }
}

void write_markdown(std::ostream& out, const Data& data)
{
    const auto& options = data.options;
    out << std::fixed << std::setprecision(6)
        << "# Three Card Poker report\n\n"
        << "Ruleset \x60" << ruleset_id << "\x60, paytable \x60" << paytable_id
        << "\x60, code revision \x60" << options.revision << "\x60. Both modes use Q-6-4 with a one-unit Ante, "
           "one-unit Play when placed, and one unit on each side wager. The model uses a fair 52-card "
           "deck and a hidden dealer hand. See the [rules and paytables](rules.md).\n\n"
        << "Simulation used " << options.rounds << " rounds, seed \x60" << options.seed
        << "\x60 and " << options.workers << " requested worker(s). Deals use \x60" << rng_name
        << "\x60 and " << deal_method << ". Deltas are simulated minus exact. "
           "Confidence intervals describe sampling uncertainty in the simulated results.\n\n"
        << "## Main outcomes\n\n"
        << "Showdown rates use played rounds with a qualifying dealer. Positive net on all rounds "
           "uses Ante, Play, and Ante Bonus together.\n\n";
    markdown_rates(out, data.outcomes);
    out << "\n## Player hand frequencies\n\n"
        << "Straight flush includes Mini Royal. Exact counts use distinct player hands.\n\n";
    markdown_rates(out, data.hand_frequencies);
    out << "\n## Wager economics\n\n"
           "EV is signed net in units per round. Hit rate is the fraction of rounds with positive net. "
           "The exact combined hit rate is unavailable because the exact analysis enumerates the wager "
           "marginals. The combined EV sums those marginal means. Initial stake excludes Play, while "
           "total stake includes Play where placed. RTP is 100% minus house edge on the same basis. "
           "EV and edge intervals are approximate 95% intervals. The 6 Card Bonus royal-flush count "
           "above helps assess sampling uncertainty for its rare top payout.\n\n";
    markdown_economics(out, data);
    out << "\n## Exact strategy comparison\n\n"
        << "The solver compared Q-6-4 with the per-hand EV optimum across " << data.player_hands
        << " concrete player hands. The action differed on " << data.disagreements << " hands, and "
        << data.equal_ev_hands << " hands had equal Play and Fold EV.\n\n"
        << "| Policy | Play rate | EV per Ante (units) | Edge per Ante | Edge per total main stake | "
           "EV delta from optimal |\n"
        << "| --- | ---: | ---: | ---: | ---: | ---: |\n";
    const auto optimum = optimal_ev(data);
    for (const auto& row : data.strategies) {
        const auto ev = strategy_ev(row);
        out << "| " << row.label << " | " << 100.0 * divide(row.played, row.outcomes) << "% | "
            << ev << " | " << -100.0 * ev << "% | "
            << -100.0 * divide(row.net_sum, row.stake_sum) << "% | ";
        markdown_delta(out, ev - optimum, 1.0);
        out << " |\n";
    }
}

} // namespace

void write(std::ostream& out, Format format, const Data& data)
{
    std::ostringstream rendered;
    rendered.imbue(std::locale::classic());
    rendered << std::setprecision(std::numeric_limits<double>::max_digits10);
    switch (format) {
    case Format::markdown: write_markdown(rendered, data); break;
    case Format::json: write_json(rendered, data); break;
    case Format::csv: write_csv(rendered, data); break;
    }
    out << rendered.str();
}

} // namespace three_card_poker::report
