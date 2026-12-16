#include "utf8.hpp"

#include <algorithm>

namespace xerxes {
namespace {

struct Folding {
    char32_t letter;
    std::string_view ascii;
};

constexpr Folding foldings[] = {
    {U'à', "a"}, {U'á', "a"}, {U'â', "a"}, {U'ã', "a"}, {U'ä', "a"}, {U'å', "a"}, {U'æ', "ae"},
    {U'ç', "c"},
    {U'è', "e"}, {U'é', "e"}, {U'ê', "e"}, {U'ë', "e"},
    {U'ì', "i"}, {U'í', "i"}, {U'î', "i"}, {U'ï', "i"},
    {U'ñ', "n"},
    {U'ò', "o"}, {U'ó', "o"}, {U'ô', "o"}, {U'õ', "o"}, {U'ö', "o"}, {U'ø', "o"}, {U'œ', "oe"},
    {U'ß', "ss"},
    {U'ù', "u"}, {U'ú', "u"}, {U'û', "u"}, {U'ü', "u"},
    {U'ý', "y"}, {U'ÿ', "y"},
    {U'’', "'"},
};

char32_t lower(char32_t c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
        return c + 0x20;
    if (c == U'Œ')
        return U'œ';
    if (c == U'Ÿ')
        return U'ÿ';
    return c;
}

} // namespace

char32_t decode(std::string_view text, std::size_t& pos)
{
    const auto lead = static_cast<unsigned char>(text[pos]);
    if (lead < 0x80) {
        ++pos;
        return lead;
    }
    const int length = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
    char32_t c = lead & (0x7F >> length);
    for (int i = 1; i < length; ++i)
        c = (c << 6) | (static_cast<unsigned char>(text[pos + i]) & 0x3F);
    pos += length;
    return c;
}

bool is_letter(char32_t c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7)
        || (c >= 0x1E00 && c <= 0x1EFF);
}

bool is_upper(char32_t c)
{
    return lower(c) != c;
}

bool is_utf8(std::string_view text)
{
    int expected = 0;
    for (const unsigned char c : text) {
        if (c == 0 || ((c & 0xC0) == 0x80) != (expected > 0))
            return false;
        expected = expected > 0 ? expected - 1 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    }
    return expected == 0;
}

std::string fold(std::string_view word)
{
    std::string folded;
    for (std::size_t pos = 0; pos < word.size();) {
        const auto start = pos;
        const auto c = lower(decode(word, pos));
        const auto folding = std::ranges::find(foldings, c, &Folding::letter);
        if (c < 0x80)
            folded += static_cast<char>(c);
        else if (folding != std::ranges::end(foldings))
            folded += folding->ascii;
        else
            folded += word.substr(start, pos - start);
    }
    return folded;
}

std::filesystem::path to_path(std::string_view utf8)
{
    return std::u8string(utf8.begin(), utf8.end());
}

std::string to_utf8(const std::filesystem::path& path)
{
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

} // namespace xerxes
