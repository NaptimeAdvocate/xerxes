#pragma once

#include "lexicon.hpp"

#include <string_view>

namespace xerxes {

void run_setup(std::string_view sample, Lexicon& lexicon);
void list_unknown(std::string_view sample, const Lexicon& lexicon);

} // namespace xerxes
