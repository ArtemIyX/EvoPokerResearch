#include "casino_holdem/analysis.hpp"

#include <chrono>
#include <fstream>
#include <string>

namespace casino_holdem {
namespace {

constexpr std::size_t table_size = std::size_t{flop_count} * pair_count;
const std::string header = "casino-holdem-policy-v1\n" + std::string(ruleset) +
    "\nflop-colex-22100/pair-colex-1326/hole-classes-169\n";

std::uint64_t checksum(std::span<const std::uint8_t> flop, std::span<const std::uint8_t> hole) {
    auto hash = std::uint64_t{14695981039346656037ULL};
    for (const auto group : {flop, hole}) {
        for (auto value : group) {
            hash = (hash ^ value) * 1099511628211ULL;
        }
    }
    return hash;
}

std::size_t position(const Visible& visible) {
    return std::size_t{flop_index(visible.flop())} * pair_count + pair_index(visible.player());
}

} // namespace

PolicyTable::PolicyTable() : flop_(table_size, 0) {}
bool PolicyTable::play_flop(const Visible& visible) const { return flop_[position(visible)] != 0; }
bool PolicyTable::play_hole(const Hole& hole) const { return hole_[hole_class(hole)] != 0; }
void PolicyTable::set_flop(const Visible& visible) { flop_[position(visible)] = 1; }
void PolicyTable::set_hole(unsigned type) { hole_.at(type) = 1; }

void PolicyTable::save(const std::filesystem::path& path) const {
    if (path.empty() || !path.has_filename()) {
        throw std::invalid_argument("policy path must name a file");
    }
    auto temporary = path;
    temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if (!std::filesystem::create_directory(temporary)) {
        throw std::runtime_error("unable to reserve a temporary policy directory");
    }
    const auto pending = temporary / "policy";
    const auto cleanup = [&] {
        std::error_code ignored;
        std::filesystem::remove(pending, ignored);
        std::filesystem::remove(temporary, ignored);
    };
    try {
        std::ofstream out(pending, std::ios::binary);
        out << header << checksum(flop_, hole_) << '\n';
        out.write(reinterpret_cast<const char*>(flop_.data()), static_cast<std::streamsize>(flop_.size()));
        out.write(reinterpret_cast<const char*>(hole_.data()), static_cast<std::streamsize>(hole_.size()));
        out.close();
        if (!out) {
            throw std::runtime_error("policy write failed");
        }
        std::filesystem::rename(pending, path);
    } catch (...) {
        cleanup();
        throw;
    }
    cleanup();
}

PolicyTable PolicyTable::load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string actual(header.size(), '\0');
    in.read(actual.data(), static_cast<std::streamsize>(actual.size()));
    if (actual != header) {
        throw std::invalid_argument("unrecognized policy ruleset, version or dimensions");
    }
    std::uint64_t hash = 0;
    in >> hash;
    if (in.get() != '\n') {
        throw std::invalid_argument("invalid policy checksum field");
    }
    PolicyTable result;
    in.read(reinterpret_cast<char*>(result.flop_.data()), static_cast<std::streamsize>(result.flop_.size()));
    in.read(reinterpret_cast<char*>(result.hole_.data()), static_cast<std::streamsize>(result.hole_.size()));
    if (!in || in.peek() != std::char_traits<char>::eof() || hash != checksum(result.flop_, result.hole_) ||
        std::ranges::any_of(result.flop_, [](auto value) { return value > 1; }) ||
        std::ranges::any_of(result.hole_, [](auto value) { return value > 1; })) {
        throw std::invalid_argument("corrupt policy data");
    }
    return result;
}

} // namespace casino_holdem
