#pragma once

#include <string_view>
#include <vector>

namespace xerxes {

enum class TokenKind { Word, Number, Phone, Email, Website, Identifier, Address, Date, Marker, Other };

struct Token {
    TokenKind kind;
    std::string_view text;
    bool sentence_start = false;
};

std::vector<Token> tokenize(std::string_view text);

} // namespace xerxes
