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
constexpr std::string_view months[] = {"janvier", "fevrier", "mars",      "avril",   "mai",      "juin",
                                       "juillet", "aout",    "septembre", "octobre", "novembre", "decembre"};
// People named Pierre are a pain why why whyyy but I mean at the same time who uses the
// word "pierre" in a conversation so maybe we should just assume Pierre is always a name
constexpr std::string_view first_names[] = {"aime", "aimee", "ange", "blanche", "claire", "desire", "fleur", "honore",
                                            "jean", "lois", "manuel", "maria", "marie", "marin", "marine", "max",
                                            "noel", "peter", "pierre", "reine", "roman", "rose", "thomas", "victoire"};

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

bool number_at(const std::vector<Token>& tokens, std::size_t i, std::size_t min_size, std::size_t max_size)
{
    return i < tokens.size() && tokens[i].kind == TokenKind::Number && tokens[i].text.size() >= min_size
        && tokens[i].text.size() <= max_size;
}

bool text_at(const std::vector<Token>& tokens, std::size_t i, std::string_view text)
{
    return i < tokens.size() && tokens[i].text == text;
}

bool month_at(const std::vector<Token>& tokens, std::size_t i)
{
    return i < tokens.size() && tokens[i].kind == TokenKind::Word && listed(months, fold(tokens[i].text));
}

std::size_t date_length(const std::vector<Token>& tokens, std::size_t i)
{
    if (number_at(tokens, i, 1, 2) && text_at(tokens, i + 1, "/") && number_at(tokens, i + 2, 1, 2))
        return text_at(tokens, i + 3, "/") && number_at(tokens, i + 4, 2, 4) ? 5 : 3;
    const bool day = number_at(tokens, i, 1, 3) && text_at(tokens, i + 1, " ") && month_at(tokens, i + 2);
    const auto month = day ? i + 2 : i;
    const bool year = text_at(tokens, month + 1, " ") && number_at(tokens, month + 2, 4, 4);
    if (!month_at(tokens, month) || (!day && !year))
        return 0;
    return month - i + (year ? 3 : 1);
}

std::vector<Token> merge_dates(const std::vector<Token>& tokens)
{
    std::vector<Token> merged;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto length = date_length(tokens, i);
        if (!length) {
            merged.push_back(tokens[i]);
            continue;
        }
        const auto start = tokens[i].text.data();
        const auto end = tokens[i + length - 1].text.data() + tokens[i + length - 1].text.size();
        merged.push_back({TokenKind::Date, {start, end}});
        i += length - 1;
    }
    return merged;
}

std::vector<Token> merge_phrases(const std::vector<Token>& tokens, const Lexicon& lexicon)
{
    std::size_t longest = 0;
    for (const auto* words : {&lexicon.specific, &lexicon.denied})
        for (const auto& word : *words)
            longest = std::max(longest, word.size());
    std::vector<Token> merged;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        auto last = i;
        std::string phrase;
        for (auto k = i; k < tokens.size() && phrase.size() < longest; ++k) {
            phrase += normalize(tokens[k].text);
            if (k > i && (lexicon.specific.contains(phrase) || lexicon.denied.contains(phrase)))
                last = k;
        }
        if (last == i) {
            merged.push_back(tokens[i]);
            continue;
        }
        const auto start = tokens[i].text.data();
        const auto end = tokens[last].text.data() + tokens[last].text.size();
        merged.push_back({TokenKind::Word, {start, end}, tokens[i].sentence_start});
        i = last;
    }
    return merged;
}

bool capitalized(std::string_view word)
{
    std::size_t pos = 0;
    return is_upper(decode(word, pos));
}

// Petit at sentence start: a name if capitalized mid-sentence elsewhere in the file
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
                 const WordSet& mid_sentence_capitals, bool remove_numbers, bool remove_dates)
{
    switch (token.kind) {
    case TokenKind::Other:
    case TokenKind::Marker:
        return Verdict::Keep;
    case TokenKind::Number:
        return remove_numbers ? Verdict::Redact : Verdict::Keep;
    case TokenKind::Date:
        return remove_numbers || remove_dates ? Verdict::Redact : Verdict::Keep;
    case TokenKind::Phone:
    case TokenKind::Email:
    case TokenKind::Website:
    case TokenKind::Identifier:
    case TokenKind::Address:
        return Verdict::Redact;
    case TokenKind::Word:
        break;
    }

    const auto word = normalize(token.text);
    const bool name = lexicon.names.contains(word) || title_names.contains(word);
    if (lexicon.denied.contains(word))
        return name ? Verdict::Person : Verdict::Redact;
    if (lexicon.specific.contains(word) || lexicon.grammatical.contains(word) || listed(titles, word))
        return Verdict::Keep;
    const bool known = lexicon.base.contains(word);
    const bool likely_name = listed(first_names, word) || mid_sentence_capitals.contains(word);
    if (name && (!known || (capitalized(token.text) && likely_name)))
        return Verdict::Person;
    return known ? Verdict::Keep : Verdict::Redact;
}

} // namespace

std::string anonymize(std::string_view text, const Lexicon& lexicon, Mode mode, bool remove_numbers, bool remove_dates)
{
    auto tokens = merge_addresses(tokenize(text), lexicon);
    if (remove_dates)
        tokens = merge_dates(tokens);
    tokens = merge_phrases(tokens, lexicon);
    const auto title_names = names_after_titles(tokens);
    const auto mid_sentence_capitals = capitalized_mid_sentence(tokens);
    const auto verdict_of = [&](const Token& token) {
        return classify(token, lexicon, title_names, mid_sentence_capitals, remove_numbers, remove_dates);
    };
    Pseudonyms pseudonyms;
    std::string output;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto& token = tokens[i];
        const auto verdict = verdict_of(token);
        auto text = token.text;
        while (verdict == Verdict::Person && i + 2 < tokens.size()
               && (tokens[i + 1].text == " " || tokens[i + 1].text == "-")
               && verdict_of(tokens[i + 2]) == Verdict::Person) {
            i += 2;
            text = {text.data(), tokens[i].text.data() + tokens[i].text.size()};
        }
        if (verdict == Verdict::Keep)
            output += text;
        else if (mode == Mode::Anon || token.kind == TokenKind::Number || token.kind == TokenKind::Date)
            output += "[ANONYMIZED]";
        else
            output += pseudonyms.get(verdict == Verdict::Person ? "PERSON" : "ANONYMIZED", normalize(text));
    }
    return output;
}

} // namespace xerxes
