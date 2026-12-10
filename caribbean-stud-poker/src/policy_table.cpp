#include "caribbean_stud_poker/policy_table.hpp"

#include "hand_index.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>

namespace caribbean_stud_poker {
namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t hand_count = detail::choose[Card::deck_size][detail::hand_size];
constexpr std::size_t upcards_per_hand = Card::deck_size - detail::hand_size;
constexpr std::size_t visible_count = hand_count * upcards_per_hand;
constexpr std::size_t payload_bytes = (visible_count + hand_count + 7) / 8;

constexpr std::string_view magic = "CSPOLICY";
constexpr std::uint32_t format_version = 1;
constexpr auto header_bytes = magic.size() + 4 + ruleset_id.size() + 8 + 8 + 8;
using Header = std::array<std::uint8_t, header_bytes>;

std::size_t visible_index(std::size_t hand, const FiveCards& player, Card upcard) noexcept
{
    // Exclude the five occupied card IDs from the upcard ordinal.
    std::size_t ordinal = upcard.id();
    for (const Card card : player) {
        ordinal -= card.id() < upcard.id();
    }
    return hand * upcards_per_hand + ordinal;
}

void set_play(Bytes& bytes, std::size_t bit) noexcept
{
    bytes[bit / 8] |= static_cast<std::uint8_t>(1U << (bit % 8));
}

Action read_action(const Bytes& bytes, std::size_t bit) noexcept
{
    return (bytes[bit / 8] & (1U << (bit % 8))) != 0 ? Action::play : Action::fold;
}

std::uint64_t checksum(const Bytes& bytes) noexcept
{
    // FNV-1a over the action payload.
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

Header make_header(std::uint64_t hash)
{
    Header header{};
    auto position = std::copy(magic.begin(), magic.end(), header.begin());
    const auto write_integer = [&position](std::uint64_t value, unsigned bytes) {
        // Explicit little-endian widths independent of host integer layout.
        for (unsigned index = 0; index < bytes; ++index) {
            *position++ = static_cast<std::uint8_t>(value & 0xFFU);
            value >>= 8U;
        }
    };
    write_integer(format_version, 4);
    position = std::copy(ruleset_id.begin(), ruleset_id.end(), position);
    write_integer(visible_count, 8);
    write_integer(hand_count, 8);
    write_integer(hash, 8);
    return header;
}

class PendingFile {
public:
    explicit PendingFile(const std::filesystem::path& destination)
        : directory_(destination)
    {
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory_ += ".tmp-" + std::to_string(timestamp);
        file_ = directory_ / "policy";
        if (!std::filesystem::create_directory(directory_)) {
            throw std::runtime_error("could not reserve a temporary policy output path");
        }
    }

    PendingFile(const PendingFile&) = delete;
    PendingFile& operator=(const PendingFile&) = delete;

    ~PendingFile()
    {
        std::error_code ignored;
        std::filesystem::remove(file_, ignored);
        std::filesystem::remove(directory_, ignored);
    }

    const std::filesystem::path& path() const noexcept { return file_; }

private:
    std::filesystem::path directory_;
    std::filesystem::path file_;
};

} // namespace

void OptimalPolicyTable::initialize()
{
    actions_.assign(payload_bytes, 0);
}

void OptimalPolicyTable::require_ready() const
{
    if (actions_.size() != payload_bytes) {
        throw std::logic_error("optimal policy table is empty");
    }
}

void OptimalPolicyTable::record_upcard_play(std::size_t hand_index, const FiveCards& player,
                                           Card upcard) noexcept
{
    set_play(actions_, visible_index(hand_index, player, upcard));
}

void OptimalPolicyTable::record_blind_play(std::size_t hand_index) noexcept
{
    set_play(actions_, visible_count + hand_index);
}

Action OptimalPolicyTable::with_upcard(const VisibleState& visible) const
{
    require_ready();
    static const detail::HandIndex index{std::span<const Card>{}};
    const auto player = visible.player();
    return read_action(actions_, visible_index(index(player), player, visible.dealer_upcard()));
}

Action OptimalPolicyTable::without_upcard(FiveCards player) const
{
    require_ready();
    std::ranges::sort(player, {}, &Card::id);
    if (std::ranges::adjacent_find(player) != player.end()) {
        throw std::invalid_argument("duplicate player card in optimal policy lookup");
    }
    static const detail::HandIndex index{std::span<const Card>{}};
    return read_action(actions_, visible_count + index(player));
}

void OptimalPolicyTable::save(const std::filesystem::path& path) const
{
    require_ready();
    if (path.empty() || !path.has_filename()) {
        throw std::invalid_argument("policy file path must name a file");
    }
    const auto header = make_header(checksum(actions_));
    const PendingFile pending{path};
    std::ofstream output{pending.path(), std::ios::binary};
    if (!output) {
        throw std::runtime_error("could not open policy file for writing");
    }
    output.write(reinterpret_cast<const char*>(header.data()),
                 static_cast<std::streamsize>(header.size()));
    output.write(reinterpret_cast<const char*>(actions_.data()),
                 static_cast<std::streamsize>(actions_.size()));
    output.close();
    if (!output) {
        throw std::runtime_error("could not write complete policy file");
    }
    std::filesystem::rename(pending.path(), path);
}

OptimalPolicyTable OptimalPolicyTable::load(const std::filesystem::path& path)
{
    std::ifstream input{path, std::ios::binary};
    if (!input) {
        throw std::runtime_error("could not open policy file");
    }
    Header header{};
    input.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (!input) {
        throw std::runtime_error("policy file header is truncated");
    }
    const auto expected = make_header(0);
    if (!std::equal(header.begin(), header.end() - 8, expected.begin())) {
        throw std::runtime_error("incompatible policy file format, ruleset, or dimensions");
    }

    OptimalPolicyTable table;
    table.initialize();
    input.read(reinterpret_cast<char*>(table.actions_.data()),
               static_cast<std::streamsize>(table.actions_.size()));
    if (!input) {
        throw std::runtime_error("policy file action payload is truncated");
    }
    if (input.peek() != std::char_traits<char>::eof() || input.bad()) {
        throw std::runtime_error("policy file has trailing data or a read error");
    }
    if (header != make_header(checksum(table.actions_))) {
        throw std::runtime_error("policy file checksum mismatch");
    }
    return table;
}

} // namespace caribbean_stud_poker
