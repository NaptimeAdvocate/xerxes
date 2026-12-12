#pragma once

#include "lexicon.hpp"

#include <string>
#include <string_view>

namespace xerxes {

enum class Mode { Anon, Pseudo };

std::string anonymize(std::string_view text, const Lexicon& lexicon, Mode mode, bool remove_numbers,
                      bool remove_dates = false);

} // namespace xerxes
