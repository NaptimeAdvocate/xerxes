#include "anonymizer.hpp"
#include "pseudonyms.hpp"
#include "tokenizer.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <vector>

namespace xerxes {
namespace {

enum class Verdict { Keep, Person, Redact };
enum class StreetPart { None, Filler, Name };

constexpr std::string_view street_types[] = {"rue", "avenue", "boulevard", "bd", "impasse", "allee", "chemin", "place",
                                             "quai", "route", "square", "passage", "cours", "voie", "sentier", "ruelle",
                                             "cite", "residence", "lotissement", "hameau", "faubourg", "esplanade", "promenade"};
constexpr std::string_view street_number_parts[] = {" ", ",", "bis", "ter"};
constexpr std::string_view street_fillers[] = {" ", "-", "l'", "d'", "de", "du", "des", "la", "le", "les"};
constexpr std::string_view titles[] = {"monsieur", "madame", "mademoiselle", "docteur", "maitre", "professeur",
                                       "m", "mme", "mlle", "dr", "me", "pr"};

bool listed(const auto& list, std::string_view word)
{
    return std::ranges::find(list, word) != std::ranges::end(list);
}

bool street_start(const std::vector<Token>& tokens, std::size_t i)
{
    if (tokens[i].kind != TokenKind::Word || !listed(street_types, fold(tokens[i].text)))
        return false;
    while (i > 0 && listed(street_number_parts, fold(tokens[i - 1].text)))
        --i;
    return i > 0 && tokens[i - 1].kind == TokenKind::Number;
}

StreetPart street_part(const Token& token, const Token& previous, const Lexicon& lexicon)
{
    const auto word = fold(token.text);
    if (token.kind == TokenKind::Number || token.kind == TokenKind::Identifier)
        return StreetPart::Name;
    if (token.kind == TokenKind::Word && (previous.text == "-" || !lexicon.grammatical.contains(word)))
        return StreetPart::Name;
    return listed(street_fillers, word) ? StreetPart::Filler : StreetPart::None;
}

std::vector<Token> merge_addresses(const std::vector<Token>& tokens, const Lexicon& lexicon)
{
    std::vector<Token> merged;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const bool street = street_start(tokens, i);
        merged.push_back(street ? Token{TokenKind::Other, tokens[i].text} : tokens[i]);
        if (!street)
            continue;
        std::size_t first = 0;
        std::size_t last = 0;
        for (auto k = i + 1; k < tokens.size(); ++k) {
            const auto part = street_part(tokens[k], tokens[k - 1], lexicon);
            if (part == StreetPart::None)
                break;
            if (part == StreetPart::Name) {
                first = first ? first : k;
                last = k;
            }
        }
        if (!first)
            continue;
        const auto start = tokens[first].text.data();
        const auto end = tokens[last].text.data() + tokens[last].text.size();
        merged.insert(merged.end(), tokens.begin() + i + 1, tokens.begin() + first);
        merged.push_back({TokenKind::Address, {start, end}});
        i = last;
    }
    return merged;
}

bool capitalized(std::string_view word)
{
    std::size_t pos = 0;
    return is_upper(decode(word, pos));
}

// Pierre at sentence start: a name if capitalized mid-sentence elsewhere in the file
// People named Pierre are a pain why why whyyy but I mean at the same time who uses the
// word "pierre" in a conversation so maybe we should just assume Pierre is always a name
WordSet capitalized_mid_sentence(const std::vector<Token>& tokens)
{
    WordSet words;
    for (const auto& token : tokens)
        if (token.kind == TokenKind::Word && !token.sentence_start && capitalized(token.text))
            words.insert(fold(token.text));
    return words;
}

WordSet names_after_titles(const std::vector<Token>& tokens)
{
    WordSet words;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].kind != TokenKind::Word || !listed(titles, fold(tokens[i].text)))
            continue;
        auto next = i + 1;
        while (next < tokens.size() && (tokens[next].text == " " || tokens[next].text == "."))
            ++next;
        if (next < tokens.size() && tokens[next].kind == TokenKind::Word && !tokens[next].sentence_start
            && capitalized(tokens[next].text))
            words.insert(fold(tokens[next].text));
    }
    return words;
}

Verdict classify(const Token& token, const Lexicon& lexicon, const WordSet& title_names,
                 const WordSet& mid_sentence_capitals, bool remove_numbers)
{
    switch (token.kind) {
    case TokenKind::Other:
    case TokenKind::Marker:
        return Verdict::Keep;
    case TokenKind::Number:
        return remove_numbers ? Verdict::Redact : Verdict::Keep;
    case TokenKind::Phone:
    case TokenKind::Email:
    case TokenKind::Identifier:
    case TokenKind::Address:
        return Verdict::Redact;
    case TokenKind::Word:
        break;
    }

    const auto word = fold(token.text);
    const bool name = lexicon.names.contains(word) || title_names.contains(word);
    if (lexicon.denied.contains(word))
        return name ? Verdict::Person : Verdict::Redact;
    if (lexicon.specific.contains(word) || lexicon.grammatical.contains(word) || listed(titles, word))
        return Verdict::Keep;
    const bool known = lexicon.base.contains(word);
    if (name && (!known || (capitalized(token.text) && mid_sentence_capitals.contains(word))))
        return Verdict::Person;
    return known ? Verdict::Keep : Verdict::Redact;
}

} // namespace

std::string anonymize(std::string_view text, const Lexicon& lexicon, Mode mode, bool remove_numbers)
{
    const auto tokens = merge_addresses(tokenize(text), lexicon);
    const auto title_names = names_after_titles(tokens);
    const auto mid_sentence_capitals = capitalized_mid_sentence(tokens);
    Pseudonyms pseudonyms;
    std::string output;
    for (const auto& token : tokens) {
        const auto verdict = classify(token, lexicon, title_names, mid_sentence_capitals, remove_numbers);
        if (verdict == Verdict::Keep)
            output += token.text;
        else if (mode == Mode::Anon || token.kind == TokenKind::Number)
            output += "[ANONYMIZED]";
        else
            output += pseudonyms.get(verdict == Verdict::Person ? "PERSON" : "ANONYMIZED", fold(token.text));
    }
    return output;
}

} // namespace xerxes
