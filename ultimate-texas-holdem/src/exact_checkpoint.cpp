#include "ultimate_texas_holdem/exact_checkpoint.hpp"

#include "ultimate_texas_holdem/rules.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <fstream>
#include <stdexcept>

namespace ultimate_texas_holdem {
namespace {

constexpr std::string_view magic = "uth-exact-checkpoint-v1\n";
constexpr std::uint64_t max_config_size = 64 * 1024;
constexpr std::uint64_t max_payload_size = 64 * 1024 * 1024;
constexpr std::size_t encoded_word_size = 8;
constexpr std::uint64_t header_size = magic.size() + ruleset.size() + 4 * encoded_word_size;

std::array<char, encoded_word_size> encode(std::uint64_t word) {
    std::array<char, encoded_word_size> bytes{};
    for (auto& byte : bytes) {
        byte = static_cast<char>(word & 0xff);
        word >>= 8;
    }
    return bytes;
}

void write_word(std::ostream& out, std::uint64_t word) {
    const auto bytes = encode(word);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::uint64_t read_word(std::istream& in) {
    std::array<char, encoded_word_size> bytes{};
    if (!in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
        throw std::invalid_argument("truncated exact checkpoint header");
    }
    std::uint64_t value = 0;
    for (auto it = bytes.rbegin(); it != bytes.rend(); ++it) {
        value = (value << 8) | static_cast<unsigned char>(*it);
    }
    return value;
}

std::uint64_t checksum(std::string_view config, std::uint64_t partition, std::string_view payload) {
    std::uint64_t hash = 14695981039346656037ULL;
    const auto add = [&](std::string_view bytes) {
        for (const auto byte : bytes) {
            hash ^= static_cast<unsigned char>(byte);
            hash *= 1099511628211ULL;
        }
    };
    const auto partition_bytes = encode(partition);
    const auto config_size_bytes = encode(config.size());
    add(std::string_view(config_size_bytes.data(), config_size_bytes.size()));
    add(config);
    add(std::string_view(partition_bytes.data(), partition_bytes.size()));
    add(payload);
    return hash;
}

std::string read_bytes(std::istream& in, std::size_t size) {
    std::string result(size, '\0');
    if (!in.read(result.data(), static_cast<std::streamsize>(size))) {
        throw std::invalid_argument("truncated exact checkpoint");
    }
    return result;
}

void write_bytes(std::ostream& out, std::string_view bytes) {
    if (!bytes.empty()) {
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
}

class PendingCheckpoint {
public:
    explicit PendingCheckpoint(const std::filesystem::path& destination)
        : directory_(reserve(destination)), file_(directory_ / "partition") {}

    ~PendingCheckpoint() {
        std::error_code ignored;
        std::filesystem::remove(file_, ignored);
        std::filesystem::remove(directory_, ignored);
    }

    PendingCheckpoint(const PendingCheckpoint&) = delete;
    PendingCheckpoint& operator=(const PendingCheckpoint&) = delete;

    [[nodiscard]] const std::filesystem::path& file() const { return file_; }

private:
    static std::filesystem::path reserve(const std::filesystem::path& destination) {
        static std::atomic_uint64_t sequence{};
        const auto start = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 64; ++attempt) {
            auto path = destination;
            path += ".pending-" + std::to_string(start) + "-" +
                    std::to_string(sequence.fetch_add(1, std::memory_order_relaxed));
            if (std::filesystem::create_directory(path)) {
                return path;
            }
        }
        throw std::runtime_error("could not reserve exact checkpoint staging directory");
    }

    std::filesystem::path directory_;
    std::filesystem::path file_;
};

} // namespace

std::optional<std::string> load_checkpoint(const std::filesystem::path& path,
                                           std::string_view configuration, std::uint64_t partition) {
    if (!std::filesystem::exists(path)) {
        return std::nullopt;
    }
    if (!std::filesystem::is_regular_file(path)) {
        throw std::invalid_argument("exact checkpoint must be a regular file");
    }
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        throw std::runtime_error("could not open exact checkpoint");
    }
    const auto length = in.tellg();
    if (length < 0 || !in.seekg(0)) {
        throw std::runtime_error("could not measure exact checkpoint");
    }
    if (read_bytes(in, magic.size()) != magic || read_bytes(in, ruleset.size()) != ruleset) {
        throw std::invalid_argument("incompatible exact checkpoint format or ruleset");
    }
    const auto config_size = read_word(in);
    const auto actual_partition = read_word(in);
    const auto payload_size = read_word(in);
    const auto expected_checksum = read_word(in);
    if (config_size > max_config_size || payload_size > max_payload_size ||
        static_cast<std::uint64_t>(length) != header_size + config_size + payload_size) {
        throw std::invalid_argument("invalid exact checkpoint length");
    }
    const auto actual_config = read_bytes(in, static_cast<std::size_t>(config_size));
    if (actual_config != configuration || actual_partition != partition) {
        throw std::invalid_argument("incompatible exact checkpoint configuration or partition");
    }
    auto payload = read_bytes(in, static_cast<std::size_t>(payload_size));
    if (checksum(actual_config, actual_partition, payload) != expected_checksum) {
        throw std::invalid_argument("exact checkpoint checksum mismatch");
    }
    return payload;
}

void save_checkpoint(const std::filesystem::path& path, std::string_view configuration,
                     std::uint64_t partition, std::string_view payload) {
    if (!path.has_filename() || configuration.empty() || configuration.size() > max_config_size ||
        payload.size() > max_payload_size) {
        throw std::invalid_argument("invalid exact checkpoint path or size");
    }
    const PendingCheckpoint pending(path);
    std::ofstream out(pending.file(), std::ios::binary);
    if (!out) {
        throw std::runtime_error("could not create exact checkpoint");
    }
    write_bytes(out, magic);
    write_bytes(out, ruleset);
    write_word(out, configuration.size());
    write_word(out, partition);
    write_word(out, payload.size());
    write_word(out, checksum(configuration, partition, payload));
    write_bytes(out, configuration);
    write_bytes(out, payload);
    out.close();
    if (!out) {
        throw std::runtime_error("could not write exact checkpoint");
    }
    std::filesystem::rename(pending.file(), path);
}

} // namespace ultimate_texas_holdem
