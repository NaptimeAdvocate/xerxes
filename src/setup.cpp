#include "setup.hpp"
#include "tokenizer.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace xerxes {
namespace {

struct Candidate {
    std::string word;
    std::string_view first;
    int count = 0;
};

// words outside base, specific, grammatical and denied, in order of appearance
std::vector<Candidate> unknown_words(std::string_view sample, const Lexicon& lexicon)
{
    std::vector<Candidate> candidates;
    std::unordered_map<std::string, std::size_t> index;
    for (const auto& token : tokenize(sample)) {
        if (token.kind != TokenKind::Word)
            continue;
        auto word = fold(token.text);
        if (lexicon.base.contains(word) || lexicon.specific.contains(word) || lexicon.grammatical.contains(word)
            || lexicon.denied.contains(word))
            continue;
        const auto [entry, inserted] = index.try_emplace(word, candidates.size());
        if (inserted)
            candidates.push_back({std::move(word), token.text});
        ++candidates[entry->second].count;
    }
    return candidates;
}

bool is_continuation(char c)
{
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

// line of the word, 40 bytes each side for context
std::string context(std::string_view sample, std::string_view word)
{
    constexpr std::size_t margin = 40;
    const auto position = static_cast<std::size_t>(word.data() - sample.data());
    const auto newline = sample.rfind('\n', position);
    const auto line_start = newline == std::string_view::npos ? 0 : newline + 1;
    const auto line_end = std::min(sample.find_first_of("\r\n", position), sample.size());

    auto start = position > line_start + margin ? position - margin : line_start;
    auto end = std::min(position + word.size() + margin, line_end);
    while (is_continuation(sample[start]))
        --start;
    while (end < line_end && is_continuation(sample[end]))
        ++end;

    return std::format("{}{}{}", start > line_start ? "..." : "", sample.substr(start, end - start),
                       end < line_end ? "..." : "");
}

std::string plural(std::size_t number, std::string_view noun)
{
    return std::format("{} {}{}", number, noun, number == 1 ? "" : "s");
}

// Julien, 3x, name list
//   Bonjour Julien, c'est Claire...
std::string describe(const Candidate& candidate, std::string_view sample, const Lexicon& lexicon)
{
    return std::format("{}, {}x{}\n  {}", candidate.first, candidate.count,
                       lexicon.names.contains(candidate.word) ? ", name list" : "", context(sample, candidate.first));
}

char ask()
{
    std::string answer;
    while (std::cout << "[a]ccept [r]eject [q]uit > " && std::getline(std::cin, answer)) {
        const char choice = answer.size() == 1 ? static_cast<char>(std::tolower(answer[0])) : '\0';
        if (choice == 'a' || choice == 'r' || choice == 'q')
            return choice;
    }
    return 'q';
}

} // namespace

void run_setup(std::string_view sample, Lexicon& lexicon)
{
    const auto candidates = unknown_words(sample, lexicon);
    std::cout << plural(candidates.size(), "unknown word") << '\n';

    std::size_t accepted = 0;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const auto& candidate = candidates[i];
        std::cout << std::format("({}/{}) {}\n", i + 1, candidates.size(), describe(candidate, sample, lexicon));
        const char answer = ask();
        if (answer == 'q')
            break;
        if (answer == 'a') {
            keep(lexicon, {candidate.word});
            ++accepted;
        }
    }
    std::cout << plural(accepted, "word") << " added to specific.txt\n";
}

void list_unknown(std::string_view sample, const Lexicon& lexicon)
{
    const auto candidates = unknown_words(sample, lexicon);
    for (const auto& candidate : candidates)
        std::cout << describe(candidate, sample, lexicon) << '\n';
    std::cout << plural(candidates.size(), "unknown word") << '\n';
}

} // namespace xerxes
