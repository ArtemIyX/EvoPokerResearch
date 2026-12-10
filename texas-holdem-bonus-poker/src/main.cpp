#include "thbp/simulation.hpp"

#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <span>

namespace {

using namespace thbp;
using casino_holdem::parse_card;

template <typename Number>
Number number(std::string_view argument) {
    Number value{};
    const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != argument.data() + argument.size()) {
        throw std::invalid_argument("invalid numeric argument");
    }
    return value;
}

void help(std::ostream& out) {
    out << "Texas Hold'em Bonus Poker (" << ruleset << ")\n"
        << "  thbp_cli turn HOLE1 HOLE2 FLOP1 FLOP2 FLOP3 TURN\n"
        << "  thbp_cli flop HOLE1 HOLE2 FLOP1 FLOP2 FLOP3 [profile]\n"
        << "  thbp_cli exact WORKERS OUTPUT_DIR [CANONICAL_FLOPS]\n"
        << "  thbp_cli simulate POLICY ROUNDS SEED OUTPUT_DIR [profile]\n";
}

template <typename T, std::size_t N>
void array_json(std::ostream& out, const std::array<T, N>& values) {
    out << '[';
    for (unsigned index = 0; index < values.size(); ++index) {
        if (index != 0) out << ',';
        out << values[index];
    }
    out << ']';
}

void totals_json(std::ostream& out, const Totals& totals) {
    out << "{\"rounds\":" << totals.deals() << ",\"net\":" << totals.net()
        << ",\"stake\":" << totals.stake() << ",\"outcomes\":";
    array_json(out, totals.outcomes);
    out << ",\"wager_stakes\":";
    array_json(out, totals.wager_stakes);
    out << ",\"wager_nets\":";
    array_json(out, totals.wager_nets);
    out << ",\"payoffs\":";
    array_json(out, totals.payoffs);
    out << ",\"showdown_ranks\":";
    array_json(out, totals.ranks);
    out << '}';
}

void print_counts(Showdowns counts) {
    std::cout << "deals=" << counts.deals() << " wins=" << counts.wins_below_straight
        + counts.wins_straight_or_better << " losses=" << counts.losses << " ties=" << counts.ties
        << " marginal_net=" << counts.play_net() << " action="
        << (counts.play_net() > 0 ? "bet" : "check") << '\n';
}

void exact(unsigned workers, const std::filesystem::path& output, unsigned partitions) {
    const auto result = solve_exact(workers, partitions);
    if ((result.full() && result.deals() != full_deals) || result.deals() != result.totals[0].deals()) {
        throw std::logic_error("exact coverage mismatch");
    }
    std::filesystem::create_directories(output);
    std::ofstream out{output / "exact.json"};
    std::ofstream hands{output / "hands.csv"};
    if (!out || !hands) throw std::runtime_error("cannot open exact exports");
    out << std::setprecision(12);
    out << "{\"schema\":1,\"ruleset\":\"" << ruleset << "\",\"full\":"
        << (result.full() ? "true" : "false") << ",\"workers\":" << workers
        << ",\"canonical_flops\":" << result.partitions << ",\"concrete_flops\":"
        << result.concrete_flops << ",\"rounds\":" << result.deals()
        << ",\"seconds\":" << result.seconds << ",\"all_ranks\":";
    std::array<std::uint64_t, categories> all_ranks{};
    for (const auto& hand : result.hands) {
        for (unsigned category = 0; category < all_ranks.size(); ++category) {
            all_ranks[category] += hand.all_ranks[category];
        }
    }
    array_json(out, all_ranks);
    out << ",\"policies\":{";
    for (unsigned policy = 0; policy < policy_names.size(); ++policy) {
        if (policy != 0) out << ',';
        out << '"' << policy_names[policy] << "\":{\"reoptimized\":";
        totals_json(out, result.totals[policy]);
        out << ",\"frozen\":";
        totals_json(out, result.frozen_preflop[policy]);
        out << '}';
        const auto& totals = result.totals[policy];
        std::cout << policy_names[policy] << " deals=" << totals.deals() << " net=" << totals.net()
                  << " stake=" << totals.stake() << '\n';
    }
    out << "}}\n";
    hands << "hand,policy,rounds,continue_net,fold_net,action\n";
    for (unsigned category = 0; category < result.hands.size(); ++category) {
        const auto& hand = result.hands[category];
        for (unsigned policy = 0; policy < policy_names.size(); ++policy) {
            hands << casino_holdem::hole_name(category) << ',' << policy_names[policy] << ','
                  << hand.deals << ',' << hand.continuation[policy].net() << ','
                  << fold_net * static_cast<std::int64_t>(hand.deals) << ','
                  << (hand.play(policy) ? "continue" : "fold") << '\n';
        }
    }
    out.close();
    hands.close();
    if (!out || !hands) throw std::runtime_error("cannot write exact exports");
    if (result.full()) result.policy.save(output / "policy.bin");
    std::cout << "canonical_flops=" << result.partitions << " concrete_flops="
              << result.concrete_flops << " seconds=" << result.seconds << '\n';
}

void interval_json(std::ostream& out, Interval interval) {
    array_json(out, std::array{interval.estimate, interval.low, interval.high});
}

void simulate_to(const std::filesystem::path& policy_path, std::uint64_t rounds,
                 std::uint64_t seed, const std::filesystem::path& output, bool profile_run) {
    const auto load_start = std::chrono::steady_clock::now();
    const auto policy = Policy::load(policy_path);
    const auto load_seconds = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - load_start).count();
    SimulationProfile profile;
    const auto result = simulate(policy, rounds, seed, profile_run ? &profile : nullptr);
    std::filesystem::create_directories(output);
    std::ofstream out{output / "simulation.json"};
    if (!out) throw std::runtime_error("cannot open simulation JSON");
    out << std::setprecision(16)
        << "{\"schema\":1,\"ruleset\":\"" << ruleset
        << "\",\"stream\":\"" << stream_version << "\",\"workers\":1,\"seed\":" << seed
        << ",\"rounds\":" << rounds << ",\"seconds\":" << result.seconds
        << ",\"load_seconds\":" << load_seconds << ",\"all_ranks\":";
    array_json(out, result.all_ranks);
    out << ",\"policies\":{";
    for (unsigned restriction = 0; restriction < policy_names.size(); ++restriction) {
        if (restriction != 0) out << ',';
        out << '"' << policy_names[restriction] << "\":{";
        for (const bool frozen : {false, true}) {
            if (frozen) out << ',';
            const auto index = frozen && restriction > 0 ? policy_names.size() + restriction - 1 : restriction;
            out << (frozen ? "\"frozen\":{" : "\"reoptimized\":{") << "\"totals\":";
            totals_json(out, result.totals[index]);
            const auto& moments = result.moments[index];
            out << ",\"net_squared\":" << moments.net_squared
                << ",\"stake_squared\":" << moments.stake_squared
                << ",\"net_stake\":" << moments.net_stake << ",\"ev\":";
            const auto ev = mean_interval(moments, rounds);
            interval_json(out, ev);
            out << ",\"ante_edge\":";
            interval_json(out, {-ev.estimate, -ev.high, -ev.low});
            out << ",\"total_wager_edge\":";
            interval_json(out, edge_interval(moments, rounds));
            out << ",\"paired_net_squared\":" << (index == 0 ? 0 : result.paired[index - 1].net_squared)
                << ",\"optimal_minus_policy_ev\":";
            interval_json(out, index == 0 ? Interval{} : mean_interval(result.paired[index - 1], rounds));
            out << '}';
        }
        out << '}';
        const auto& totals = result.totals[restriction];
        std::cout << policy_names[restriction] << " deals=" << totals.deals() << " net="
                  << totals.net() << " stake=" << totals.stake() << '\n';
    }
    out << "}}\n";
    out.close();
    if (!out) throw std::runtime_error("cannot write simulation JSON");
    std::cout << "seed=" << seed << " seconds=" << result.seconds
              << " load_seconds=" << load_seconds << '\n';
    if (profile_run) {
        std::cout << "samples=" << profile.samples << " draw_seconds=" << profile.draw_seconds
                  << " lookup_seconds=" << profile.lookup_seconds << " score_seconds=" << profile.score_seconds
                  << " settlement_seconds=" << profile.settlement_seconds << '\n';
    }
}

} // namespace

int main(int argc, char** argv) try {
    const std::span args{argv, static_cast<std::size_t>(argc)};
    const std::string_view command = args.size() > 1 ? args[1] : "--help";
    if (command == "--help" && args.size() <= 2) {
        help(std::cout);
        return 0;
    }
    if (command == "exact" && (args.size() == 4 || args.size() == 5)) {
        exact(number<unsigned>(args[2]), args[3],
              args.size() == 5 ? number<unsigned>(args[4]) : canonical_flops);
        return 0;
    }
    const bool profiling = args.size() > 2 && std::string_view{args.back()} == "profile";
    if (command == "simulate" && (args.size() == 6 || (args.size() == 7 && profiling))) {
        simulate_to(args[2], number<std::uint64_t>(args[3]), number<std::uint64_t>(args[4]), args[5],
                    args.size() == 7);
        return 0;
    }
    if ((command == "turn" && args.size() == 8)
        || (command == "flop" && (args.size() == 7 || (args.size() == 8 && profiling)))) {
        const Hole player{parse_card(args[2]), parse_card(args[3])};
        const Flop flop{parse_card(args[4]), parse_card(args[5]), parse_card(args[6])};
        if (command == "turn") {
            print_counts(solve_turn(player, flop, parse_card(args[7])));
        } else {
            FlopProfile profile;
            const auto result = solve_flop_grouped(player, flop, profiling ? &profile : nullptr);
            print_counts(result.counts);
            if (profiling) {
                std::cout << "score_seconds=" << profile.score_seconds << " sort_seconds=" << profile.sort_seconds
                          << " count_seconds=" << profile.count_seconds << '\n';
            }
            for (unsigned policy = 0; policy < policy_names.size(); ++policy) {
                std::cout << policy_names[policy] << " continue_net=" << result.continue_net(policy) << '\n';
            }
        }
        return 0;
    }
    help(std::cerr);
    return 2;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
