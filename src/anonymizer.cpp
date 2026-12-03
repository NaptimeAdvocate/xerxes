#include "anonymizer.hpp"
#include "pseudonyms.hpp"
#include "tokenizer.hpp"
#include "utf8.hpp"

#include <vector>

namespace xerxes {
namespace {

enum class Verdict { Keep, Person, Redact };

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

Verdict classify(const Token& token, const Lexicon& lexicon, const WordSet& mid_sentence_capitals, bool remove_numbers)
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
        return Verdict::Redact;
    case TokenKind::Word:
        break;
    }

    const auto word = fold(token.text);
    const bool name = lexicon.names.contains(word);
    if (lexicon.denied.contains(word))
        return name ? Verdict::Person : Verdict::Redact;
    if (lexicon.specific.contains(word) || lexicon.grammatical.contains(word))
        return Verdict::Keep;
    const bool known = lexicon.base.contains(word);
    if (name && (!known || (capitalized(token.text) && mid_sentence_capitals.contains(word))))
        return Verdict::Person;
    return known ? Verdict::Keep : Verdict::Redact;
}

} // namespace

std::string anonymize(std::string_view text, const Lexicon& lexicon, Mode mode, bool remove_numbers)
{
    const auto tokens = tokenize(text);
    const auto mid_sentence_capitals = capitalized_mid_sentence(tokens);
    Pseudonyms pseudonyms;
    std::string output;
    for (const auto& token : tokens) {
        const auto verdict = classify(token, lexicon, mid_sentence_capitals, remove_numbers);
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
