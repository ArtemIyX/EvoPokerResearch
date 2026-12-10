#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ultimate_texas_holdem {

// Configuration identifies the payload schema, enumeration settings and tie-break.
// A missing checkpoint returns nullopt. Invalid or incompatible files throw.
[[nodiscard]] std::optional<std::string> load_checkpoint(
    const std::filesystem::path& path, std::string_view configuration, std::uint64_t partition);

// The caller creates the parent directory. Publication is a rename within that directory.
void save_checkpoint(const std::filesystem::path& path, std::string_view configuration,
                     std::uint64_t partition, std::string_view payload);

} // namespace ultimate_texas_holdem
