#include "lexicon.hpp"
#include "error.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <fstream>

namespace xerxes {
namespace {

WordSet load_words(const std::filesystem::path& file)
{
    WordSet words;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
        if (!line.empty())
            words.insert(normalize(line));
    return words;
}

// missing base.txt, names.txt, grammatical.txt (this means you deleted the file you dimwit)
WordSet load_required(const std::filesystem::path& file)
{
    if (!std::filesystem::exists(file))
        throw Error("missing " + to_utf8(file));
    return load_words(file);
}

void save_words(const std::filesystem::path& file, const WordSet& words)
{
    std::ofstream out(file);
    for (const auto& word : sorted(words))
        out << word << '\n';
}

void save(const Lexicon& lexicon)
{
    save_words(lexicon.directory / "specific.txt", lexicon.specific);
    save_words(lexicon.directory / "denied.txt", lexicon.denied);
}

} // namespace

Lexicon load_lexicon(const std::filesystem::path& directory)
{
    return {
        .base = load_required(directory / "base.txt"),
        .names = load_required(directory / "names.txt"),
        .grammatical = load_required(directory / "grammatical.txt"),
        .specific = load_words(directory / "specific.txt"),
        .denied = load_words(directory / "denied.txt"),
        .directory = directory,
    };
}

std::string normalize(std::string_view words)
{
    auto normalized = fold(words);
    std::ranges::replace(normalized, '-', ' ');
    return normalized;
}

std::vector<std::string> sorted(const WordSet& words)
{
    std::vector<std::string> list(words.begin(), words.end());
    std::ranges::sort(list);
    return list;
}

void keep(Lexicon& lexicon, const std::vector<std::string>& words)
{
    for (const auto& word : words) {
        lexicon.denied.erase(normalize(word));
        lexicon.specific.insert(normalize(word));
    }
    save(lexicon);
}

void unkeep(Lexicon& lexicon, const std::vector<std::string>& words)
{
    for (const auto& word : words)
        lexicon.specific.erase(normalize(word));
    save(lexicon);
}

void deny(Lexicon& lexicon, const std::vector<std::string>& words)
{
    for (const auto& word : words) {
        lexicon.specific.erase(normalize(word));
        lexicon.denied.insert(normalize(word));
    }
    save(lexicon);
}

void undeny(Lexicon& lexicon, const std::vector<std::string>& words)
{
    for (const auto& word : words)
        lexicon.denied.erase(normalize(word));
    save(lexicon);
}

} // namespace xerxes
