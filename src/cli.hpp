#pragma once

#include "lexicon.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xerxes {

enum class CommandKind { Help, Setup, Unknown, Anon, Pseudo, Keep, Unkeep, Deny, Undeny, Specific, Denied, Exit };

struct Command {
    CommandKind kind;
    std::filesystem::path input;
    std::filesystem::path output;
    std::vector<std::string> words;
    bool remove_numbers = false;
    bool remove_dates = false;
};

std::optional<Command> parse_command(std::string_view line);
void execute(const Command& command, Lexicon& lexicon);

} // namespace xerxes
