#include "ultimate_texas_holdem/exact_run.hpp"
#include "ultimate_texas_holdem/flop.hpp"
#include "ultimate_texas_holdem/river_decision.hpp"
#include "ultimate_texas_holdem/simulation.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using namespace ultimate_texas_holdem;

template <typename Work>
auto profile(std::string_view name, unsigned count, Work work) {
    const auto start = Clock::now();
    const auto digest = work();
    const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << name << ',' << count << ',' << seconds << ',' << digest << '\n';
    return digest;
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::invalid_argument("usage: profile_kernels EXACT_POLICY_DIRECTORY");
        std::mt19937_64 random(42);
        constexpr unsigned river_count = 32'768;
        constexpr unsigned lookup_count = 250'000;
        constexpr unsigned flop_repeats = 12;
        std::vector<Deal> deals;
        deals.reserve(lookup_count);
        for (unsigned i = 0; i < lookup_count; ++i) deals.push_back(sample_deal(random));
        std::cout << "kernel,work_items,seconds,digest\n";
        const auto river = [&](auto decide) {
            std::uint64_t digest = 0;
            for (unsigned i = 0; i < river_count; ++i) {
                digest = digest * 1'099'511'628'211ULL + decide(deals[i].river_view());
            }
            return digest;
        };
        const auto direct = profile("river-direct", river_count, [&] {
            return river([](const RiverView& view) { return solve_river(view).play(); });
        });
        if (profile("river-action", river_count, [&] { return river(play_river); }) != direct) {
            throw std::runtime_error("river policy differs from direct enumeration");
        }

        const FlopView view({parse_card("Ks"), parse_card("As")},
                            {parse_card("Ah"), parse_card("Js"), parse_card("2d")});
        const auto flop = profile("flop-direct", flop_repeats, [&] {
            std::int64_t net = 0;
            for (unsigned i = 0; i < flop_repeats; ++i) net += solve_flop(view).check.net;
            return net;
        });
        if (profile("flop-batched", flop_repeats, [&] {
                std::int64_t net = 0;
                for (unsigned i = 0; i < flop_repeats; ++i) {
                    const auto rows = ultimate_texas_holdem::count_flop(view.flop());
                    const auto row = std::ranges::find(rows, view.player(), &FlopDecision::player);
                    if (row == rows.end()) throw std::runtime_error("flop profile hole pair missing");
                    net += row->check.net;
                }
                return net;
            }) != flop) {
            throw std::runtime_error("flop batch differs from direct enumeration");
        }

        const auto start = Clock::now();
        const auto policy = ExactPolicy::load(argv[1]);
        std::cout << "policy-load,1755," << std::chrono::duration<double>(Clock::now() - start).count()
                  << ',' << policy.benchmark().net_half_ante[0] << '\n';
        // Exclude the one-time setup of a derived lookup map.
        static_cast<void>(policy.flop(deals.front().flop_view()));
        profile("flop-lookup", lookup_count, [&] {
            std::uint64_t digest = 0;
            for (const auto& deal : deals) {
                digest = digest * 1'099'511'628'211ULL + static_cast<unsigned>(policy.flop(deal.flop_view()));
            }
            return digest;
        });
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
