#include "lexicon.hpp"
#include "error.hpp"
#include "utf8.hpp"

#include <fstream>

namespace xerxes {
namespace {

WordSet load_words(const std::filesystem::path& file)
{
    WordSet words;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
        if (!line.empty())
            words.insert(fold(line));
    return words;
}

// missing base.txt, names.txt, grammatical.txt (this means you deleted the file you dimwit)
WordSet load_required(const std::filesystem::path& file)
{
    if (!std::filesystem::exists(file))
        throw Error("missing " + to_utf8(file));
    return load_words(file);
}

} // namespace

Lexicon load_lexicon(const std::filesystem::path& directory)
{
    return {
        .base = load_required(directory / "base.txt"),
        .names = load_required(directory / "names.txt"),
        .grammatical = load_required(directory / "grammatical.txt"),
        .specific = load_words(directory / "specific.txt"),
        .specific_file = directory / "specific.txt",
    };
}

void add_specific(Lexicon& lexicon, const std::string& word)
{
    lexicon.specific.insert(word);
    std::ofstream(lexicon.specific_file, std::ios::app) << word << '\n';
}

} // namespace xerxes
