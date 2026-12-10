#include "caribbean_stud_poker/exact.hpp"
#include "caribbean_stud_poker/policy_table.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

using namespace caribbean_stud_poker;

void check(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<typename Exception, typename Call>
void check_throws(Call call, const char* message)
{
    try {
        call();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

class TestFile {
public:
    TestFile()
    {
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory_ = "caribbean-policy-test-" + std::to_string(timestamp);
        file_ = directory_ / "table.bin";
        check(std::filesystem::create_directory(directory_), "could not create test directory");
    }

    ~TestFile()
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

std::uint64_t count_set_bits(std::istream& input, std::uint64_t bytes)
{
    std::uint64_t bits = 0;
    for (std::uint64_t i = 0; i < bytes; ++i) {
        const auto byte = input.get();
        check(byte != std::char_traits<char>::eof(), "policy test payload ended early");
        bits += static_cast<unsigned>(std::popcount(static_cast<unsigned>(byte)));
    }
    return bits;
}

void check_table_counts(const std::filesystem::path& path, const ExactResult& exact)
{
    check(exact.visible_states % 8 == 0 && exact.player_hands % 8 == 0,
          "expected byte-aligned test regions");
    const auto visible_bytes = exact.visible_states / 8;
    const auto blind_bytes = exact.player_hands / 8;
    const auto file_size = std::filesystem::file_size(path);
    check(file_size > visible_bytes + blind_bytes, "policy file header is missing");
    std::ifstream input{path, std::ios::binary};
    input.seekg(static_cast<std::streamoff>(file_size - visible_bytes - blind_bytes));
    check(count_set_bits(input, visible_bytes) * 163'185 == exact.with_upcard.played,
          "serialized visible Play count differs from exact");
    check(count_set_bits(input, blind_bytes) * 47 * 163'185 == exact.without_upcard.played,
          "serialized blind Play count differs from exact");
}

void check_actions(const OptimalPolicyTable& table)
{
    const FiveCards sample{Card{12}, Card{24}, Card{35}, Card{45}, Card{1}};
    for (unsigned shift = 0; shift < 4; ++shift) {
        const auto rotate = [shift](Card card) {
            return Card{(card.id() + 13U * shift) % Card::deck_size};
        };
        auto player = sample;
        std::ranges::transform(player, player.begin(), rotate);
        const VisibleState play{player, rotate(Card{6})};
        const VisibleState fold{player, rotate(Card{0})};
        check(table.with_upcard(play) == Action::play, "expected Play with matching rank");
        check(table.with_upcard(fold) == Action::fold, "expected Fold with low unpaired upcard");
        check(table.without_upcard(player) == Action::play, "expected blind Play on ace-king sample");
    }

    const FiveCards first{Card{0}, Card{1}, Card{2}, Card{3}, Card{4}};
    const FiveCards last{Card{47}, Card{48}, Card{49}, Card{50}, Card{51}};
    check(table.with_upcard(VisibleState{first, Card{5}}) == Action::play,
          "lowest visible index must Play");
    check(table.with_upcard(VisibleState{last, Card{46}}) == Action::play,
          "highest visible index must Play");
    check(table.without_upcard(first) == Action::play && table.without_upcard(last) == Action::play,
          "blind endpoint hands must Play");
    check_throws<std::invalid_argument>([&] {
        static_cast<void>(table.without_upcard({Card{4}, Card{1}, Card{2}, Card{0}, Card{1}}));
    }, "duplicate player hand in blind lookup was accepted");
}

void replace_byte(const std::filesystem::path& path, std::streamoff offset, int replacement)
{
    std::fstream file{path, std::ios::in | std::ios::out | std::ios::binary};
    file.seekg(offset);
    const auto original = file.get();
    check(original != std::char_traits<char>::eof(), "could not read policy test byte");
    file.seekp(offset);
    file.put(static_cast<char>(replacement == -1 ? original ^ 1 : replacement));
    file.close();
    check(static_cast<bool>(file), "could not change policy test byte");
}

void test_policy_table()
{
    const TestFile file;
    const auto& path = file.path();
    const auto reject = [&path] { static_cast<void>(OptimalPolicyTable::load(path)); };

    OptimalPolicyTable table;
    const FiveCards sample{Card{12}, Card{24}, Card{35}, Card{45}, Card{1}};
    const VisibleState visible{sample, Card{6}};
    check_throws<std::logic_error>([&] { static_cast<void>(table.with_upcard(visible)); },
                                   "empty visible table lookup accepted");
    check_throws<std::logic_error>([&] { static_cast<void>(table.without_upcard(sample)); },
                                   "empty blind table lookup accepted");
    check_throws<std::logic_error>([&] { table.save(path); }, "empty table save accepted");
    check_throws<std::runtime_error>(reject, "missing policy file accepted");

    const auto exact = analyze_exact({}, &table);
    check_actions(table);
    table.save(path);
    check_table_counts(path, exact);
    check_actions(OptimalPolicyTable::load(path));

    const auto file_size = std::filesystem::file_size(path);
    replace_byte(path, 8, 2);
    check_throws<std::runtime_error>(reject, "wrong policy version accepted");
    table.save(path);
    replace_byte(path, 12, 0);
    check_throws<std::runtime_error>(reject, "wrong policy ruleset accepted");
    table.save(path);
    replace_byte(path, static_cast<std::streamoff>(file_size - 1), -1);
    check_throws<std::runtime_error>(reject, "bad policy checksum accepted");
    table.save(path);
    std::filesystem::resize_file(path, file_size - 1);
    check_throws<std::runtime_error>(reject, "truncated policy payload accepted");
    table.save(path);
    std::filesystem::resize_file(path, file_size + 1);
    check_throws<std::runtime_error>(reject, "policy file with trailing data accepted");
}

} // namespace

int main()
{
    try {
        test_policy_table();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
