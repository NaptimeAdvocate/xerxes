#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

namespace xerxes {

using WordSet = std::unordered_set<std::string>;

struct Lexicon {
    WordSet base;
    WordSet names;
    WordSet grammatical;
    WordSet specific;
    WordSet denied;
    std::filesystem::path directory;
};

Lexicon load_lexicon(const std::filesystem::path& directory);
std::vector<std::string> sorted(const WordSet& words);

void keep(Lexicon& lexicon, const std::vector<std::string>& words);
void unkeep(Lexicon& lexicon, const std::vector<std::string>& words);
void deny(Lexicon& lexicon, const std::vector<std::string>& words);
void undeny(Lexicon& lexicon, const std::vector<std::string>& words);

} // namespace xerxes
