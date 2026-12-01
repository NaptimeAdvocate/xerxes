#pragma once

#include "lexicon.hpp"

#include <filesystem>
#include <optional>
#include <string_view>

namespace xerxes {

enum class CommandKind { Help, Setup, Anon, Pseudo, Exit };

struct Command {
    CommandKind kind;
    std::filesystem::path input;
    std::filesystem::path output;
    bool remove_numbers = false;
};

std::optional<Command> parse_command(std::string_view line);
void execute(const Command& command, Lexicon& lexicon);

} // namespace xerxes
