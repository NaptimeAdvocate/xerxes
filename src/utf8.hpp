#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace xerxes {

char32_t decode(std::string_view text, std::size_t& pos);
bool is_letter(char32_t c);
bool is_upper(char32_t c);
bool is_utf8(std::string_view text);
std::string fold(std::string_view word);

std::filesystem::path to_path(std::string_view utf8);
std::string to_utf8(const std::filesystem::path& path);

} // namespace xerxes
