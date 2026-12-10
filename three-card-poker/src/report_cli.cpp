#include "report_cli.hpp"

#include "cli_arguments.hpp"
#include "report_data.hpp"
#include "report_format.hpp"
#include "report_revision.hpp"

#include <algorithm>
#include <iostream>

namespace {

using namespace three_card_poker;
using report::Format;

std::optional<Format> parse_format(std::string_view value)
{
    if (value == "markdown") {
        return Format::markdown;
    }
    if (value == "json") {
        return Format::json;
    }
    if (value == "csv") {
        return Format::csv;
    }
    return std::nullopt;
}

bool valid_revision(std::string_view value)
{
    constexpr std::string_view allowed =
        "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._+-";
    return !value.empty() && value.size() <= 128
        && std::ranges::all_of(value, [allowed](char ch) {
            return allowed.find(ch) != std::string_view::npos;
        });
}

struct CommandOptions {
    report::Options report;
    Format format = Format::markdown;
};

std::optional<CommandOptions> parse_options(int argc, char* argv[])
{
    if (argc % 2 != 0) {
        return std::nullopt;
    }
    CommandOptions options;
    auto& run = options.report;
    std::optional<std::uint64_t> seed;
    bool workers_seen = false;
    bool format_seen = false;
    for (int i = 2; i < argc; i += 2) {
        const std::string_view flag = argv[i];
        const std::string_view value = argv[i + 1];
        if (flag == "--rounds" && !run.rounds) {
            const auto rounds = cli::parse_unsigned(value);
            if (!rounds || *rounds == 0 || *rounds > max_simulation_rounds) {
                return std::nullopt;
            }
            run.rounds = *rounds;
        } else if (flag == "--seed" && !seed) {
            seed = cli::parse_unsigned(value);
            if (!seed) {
                return std::nullopt;
            }
        } else if (flag == "--workers" && !workers_seen) {
            const auto workers = cli::parse_unsigned(value);
            if (!workers || *workers == 0 || *workers > max_simulation_workers) {
                return std::nullopt;
            }
            run.workers = static_cast<std::uint32_t>(*workers);
            workers_seen = true;
        } else if (flag == "--format" && !format_seen) {
            const auto format = parse_format(value);
            if (!format) {
                return std::nullopt;
            }
            options.format = *format;
            format_seen = true;
        } else if (flag == "--revision" && run.revision.empty() && valid_revision(value)) {
            run.revision = value;
        } else {
            return std::nullopt;
        }
    }
    if (!run.rounds || !seed) {
        return std::nullopt;
    }
    run.seed = *seed;
    if (run.revision.empty()) {
        run.revision = THREE_CARD_POKER_REVISION;
    }
    return options;
}

} // namespace

int run_report_command(int argc, char* argv[])
{
    const auto options = parse_options(argc, argv);
    if (!options) {
        return 2;
    }
    const auto data = report::collect(options->report);
    report::write(std::cout, options->format, data);
    return std::cout ? 0 : 1;
}
