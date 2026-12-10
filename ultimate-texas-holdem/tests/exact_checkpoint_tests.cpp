#include "ultimate_texas_holdem/exact_checkpoint.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {

using ultimate_texas_holdem::load_checkpoint;
using ultimate_texas_holdem::save_checkpoint;

class TestDirectory {
public:
    TestDirectory() : path(std::filesystem::temp_directory_path() /
        ("uth-checkpoint-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        if (!std::filesystem::create_directory(path)) {
            throw std::runtime_error("could not create checkpoint test directory");
        }
    }

    ~TestDirectory() {
        std::error_code ignored;
        std::filesystem::remove(path / "partition.uth", ignored);
        std::filesystem::remove(path, ignored);
    }

    TestDirectory(const TestDirectory&) = delete;
    TestDirectory& operator=(const TestDirectory&) = delete;

    const std::filesystem::path path;
};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template<class Function>
void require_invalid(Function operation, std::string_view message) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(std::string(message));
}

void checkpoint_contract() {
    const TestDirectory directory;
    const auto file = directory.path / "partition.uth";
    constexpr std::string_view config = "partition-v1/full-deck/fold-on-tie";
    constexpr std::uint64_t index = 0x1234'5678'0000'0002ULL;
    const std::string payload{"\0\n\xff" "exact", 8};

    require(!load_checkpoint(file, config, index), "absent partition should be pending");
    save_checkpoint(file, config, index, payload);
    require(load_checkpoint(file, config, index) == payload, "binary payload round trip");
    require_invalid([&] { (void)load_checkpoint(file, "different schema", index); },
                    "configuration mismatch accepted");
    require_invalid([&] { (void)load_checkpoint(file, config, index + 1); },
                    "partition mismatch accepted");

    {
        std::fstream bytes(file, std::ios::in | std::ios::out | std::ios::binary);
        bytes.seekp(-1, std::ios::end);
        bytes.put('!');
        bytes.close();
        require(static_cast<bool>(bytes), "could not mutate checkpoint payload");
    }
    require_invalid([&] { (void)load_checkpoint(file, config, index); },
                    "payload corruption accepted");

    save_checkpoint(file, config, index, payload);
    std::filesystem::resize_file(file, std::filesystem::file_size(file) - 1);
    require_invalid([&] { (void)load_checkpoint(file, config, index); },
                    "truncated checkpoint accepted");

    save_checkpoint(file, config, index, payload);
    {
        std::ofstream bytes(file, std::ios::binary | std::ios::app);
        bytes.put('!');
        bytes.close();
        require(static_cast<bool>(bytes), "could not append checkpoint byte");
    }
    require_invalid([&] { (void)load_checkpoint(file, config, index); },
                    "trailing checkpoint bytes accepted");

    save_checkpoint(file, config, index, {});
    require(load_checkpoint(file, config, index) == std::string{}, "empty payload round trip");
    require_invalid([&] { save_checkpoint(file, "", index, "invalid config"); },
                    "empty configuration accepted");
    require(load_checkpoint(file, config, index) == std::string{}, "invalid save overwrote checkpoint");
    require(std::distance(std::filesystem::directory_iterator(directory.path),
                          std::filesystem::directory_iterator{}) == 1,
            "staging data leaked after publication");
}

} // namespace

int main() {
    try {
        checkpoint_contract();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
