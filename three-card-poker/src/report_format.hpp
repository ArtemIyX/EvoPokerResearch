#pragma once

#include <iosfwd>

namespace three_card_poker::report {

struct Data;
enum class Format { markdown, json, csv };

void write(std::ostream& out, Format format, const Data& data);

} // namespace three_card_poker::report
