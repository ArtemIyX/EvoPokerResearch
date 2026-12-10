#pragma once

#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

namespace three_card_poker::cli {

inline std::optional<std::uint64_t> parse_unsigned(std::string_view value)
{
    if (value.empty()) {
        return std::nullopt;
    }
    std::uint64_t number{};
    const auto* end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return number;
}

} // namespace three_card_poker::cli
