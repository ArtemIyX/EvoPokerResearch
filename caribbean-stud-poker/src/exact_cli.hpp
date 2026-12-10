#pragma once

#include "caribbean_stud_poker/deal.hpp"

#include <filesystem>

namespace caribbean_stud_poker {

void print_exact(const std::filesystem::path& policy_path = {});
void print_solve(const VisibleState& visible);

} // namespace caribbean_stud_poker
