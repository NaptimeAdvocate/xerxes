#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

namespace xerxes {

using WordSet = std::unordered_set<std::string>;

struct Lexicon {
    WordSet base;
    WordSet names;
    WordSet grammatical;
    WordSet specific;
    std::filesystem::path specific_file;
};

Lexicon load_lexicon(const std::filesystem::path& directory);
void add_specific(Lexicon& lexicon, const std::string& word);

} // namespace xerxes
