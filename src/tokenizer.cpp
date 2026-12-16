// It is currently 1am and I am very much convinced I have missed some edge cases here
// good luck and sorry
#include "tokenizer.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <regex>

namespace xerxes {
namespace {

constexpr std::string_view elisions[] = {"c", "d", "j", "l", "m", "n", "s", "t", "qu", "jusqu", "lorsqu", "puisqu", "quoiqu"};
constexpr std::string_view titles[] = {"m", "mme", "mlle", "dr", "me", "pr"};

const std::regex website(R"(([Hh]ttps?://|[Ww]ww\.)\S*[\w/]|\w[\w-]*(\.[\w-]+)*\.(fr|com|net|org|eu)\b(/(\S*[\w/])?)?)");
const std::regex date(R"((\d{1,2}([-./])\d{1,2}\2(19|20)\d\d|(19|20)\d\d-\d\d-\d\d(T[\d:]+)?)(?!\w))");
const std::regex identifier(R"((?=([A-Z-]*\d){3})(?=[\d-]*[A-Z])[A-Z\d]+(-[A-Z\d]+)+(?!\w))");
const std::regex slash_phone(R"(\d\d(/\d\d){4}(?!\d))");

bool listed(const auto& list, std::string_view word)
{
    return std::ranges::find(list, word) != std::ranges::end(list);
}

bool is_digit(char32_t c)
{
    return c >= '0' && c <= '9';
}

bool is_apostrophe(char32_t c)
{
    return c == '\'' || c == U'’';
}

char byte_at(std::string_view text, std::size_t pos)
{
    return pos < text.size() ? text[pos] : '\0';
}

bool digit_at(std::string_view text, std::size_t pos)
{
    return is_digit(byte_at(text, pos));
}

char32_t code_point_at(std::string_view text, std::size_t pos)
{
    return pos < text.size() ? decode(text, pos) : U'\0';
}

std::size_t match_length(std::string_view rest, const std::regex& pattern)
{
    if (!digit_at(rest, 0) && !is_letter(code_point_at(rest, 0)))
        return 0;
    std::match_results<std::string_view::const_iterator> match;
    std::regex_search(rest.begin(), rest.end(), match, pattern, std::regex_constants::match_continuous);
    return match.length();
}

std::size_t marker_length(std::string_view rest)
{
    constexpr std::string_view redacted = "[ANONYMIZED]";
    if (rest.starts_with(redacted))
        return redacted.size();
    for (const std::string_view prefix : {"[ANONYMIZED-", "[PERSON-"}) {
        const auto length = prefix.size() + 8;
        if (rest.starts_with(prefix) && byte_at(rest, length - 1) == ']'
            && std::all_of(rest.begin() + prefix.size(), rest.begin() + length - 1, is_digit))
            return length;
    }
    return 0;
}

std::size_t email_length(std::string_view rest)
{
    constexpr std::u32string_view symbols = U"._-+%@";
    std::size_t length = 0;
    while (length < rest.size()) {
        auto next = length;
        const auto c = decode(rest, next);
        if (!is_letter(c) && !is_digit(c) && symbols.find(c) == std::u32string_view::npos)
            break;
        length = next;
    }
    while (length > 0 && (rest[length - 1] == '.' || rest[length - 1] == '-'))
        --length;
    return rest.substr(0, length).find('@') == std::string_view::npos ? 0 : length;
}

std::size_t phone_length(std::string_view rest)
{
    if (const auto length = match_length(rest, slash_phone))
        return length;
    std::size_t length = byte_at(rest, 0) == '+' ? 1 : 0;
    int digits = 0;
    while (digit_at(rest, length)) {
        ++length;
        ++digits;
        const char separator = byte_at(rest, length);
        if ((separator == ' ' || separator == '.' || separator == '-') && digit_at(rest, length + 1))
            ++length;
    }
    return digits >= 10 ? length : 0;
}

// 2026, 1,5, 1er, 14h30
std::size_t number_length(std::string_view rest)
{
    std::size_t length = 0;
    while (length < rest.size()) {
        auto next = length;
        const auto c = decode(rest, next);
        const bool decimal = (c == '.' || c == ',') && digit_at(rest, length - 1) && digit_at(rest, next);
        if (!is_digit(c) && !is_letter(c) && !decimal)
            break;
        length = next;
    }
    return length;
}

std::size_t word_length(std::string_view rest)
{
    std::size_t length = 0;
    while (length < rest.size()) {
        auto next = length;
        const auto c = decode(rest, next);
        const bool apostrophe = is_apostrophe(c) && is_letter(code_point_at(rest, next));
        if (!is_letter(c) && !is_digit(c) && !apostrophe)
            break;
        length = next;
    }
    return length;
}

// c'est -> c' + est, aujourd'hui -> aujourd'hui
std::size_t elision_length(std::string_view word)
{
    for (std::size_t pos = 0; pos < word.size();) {
        const auto start = pos;
        if (is_apostrophe(decode(word, pos)))
            return listed(elisions, fold(word.substr(0, start))) ? pos : 0;
    }
    return 0;
}

} // namespace

std::vector<Token> tokenize(std::string_view text)
{
    std::vector<Token> tokens;
    bool sentence_start = true;
    std::size_t pos = 0;

    const auto add = [&](TokenKind kind, std::size_t length) {
        tokens.push_back({kind, text.substr(pos, length), kind == TokenKind::Word && sentence_start});
        if (kind != TokenKind::Other)
            sentence_start = false;
        pos += length;
    };

    while (pos < text.size()) {
        const auto rest = text.substr(pos);
        std::size_t char_length = 0;
        const auto c = decode(rest, char_length);

        if (const auto length = marker_length(rest)) {
            add(TokenKind::Marker, length);
        } else if (const auto length = email_length(rest)) {
            add(TokenKind::Email, length);
        } else if (const auto length = match_length(rest, website)) {
            add(TokenKind::Website, length);
        } else if (const auto length = match_length(rest, date)) {
            add(TokenKind::Date, length);
        } else if (const auto length = match_length(rest, identifier)) {
            add(TokenKind::Identifier, length);
        } else if (const auto length = phone_length(rest)) {
            add(TokenKind::Phone, length);
        } else if (is_digit(c)) {
            add(TokenKind::Number, number_length(rest));
        } else if (is_letter(c)) {
            const auto word = rest.substr(0, word_length(rest));
            if (const auto length = elision_length(word))
                add(TokenKind::Other, length);
            else if (std::ranges::any_of(word, is_digit))
                add(TokenKind::Identifier, word.size());
            else
                add(TokenKind::Word, word.size());
        } else {
            const bool after_title = !tokens.empty() && tokens.back().kind == TokenKind::Word
                && listed(titles, fold(tokens.back().text));
            add(TokenKind::Other, char_length);
            // ':' for "Speaker: Utterance" transcript lines
            if (c == '\n' || c == '!' || c == '?' || c == U'…' || c == ':' || (c == '.' && !after_title))
                sentence_start = true;
        }
    }
    return tokens;
}

} // namespace xerxes
