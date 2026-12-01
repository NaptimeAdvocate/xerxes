#include "cli.hpp"
#include "anonymizer.hpp"
#include "error.hpp"
#include "setup.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace xerxes {
namespace {

constexpr std::string_view help = R"(
  HELP                                this list
  SETUP "sample"                      review of unknown words in a sample
  ANON "in" OUTPUT "out" [REMNUM]     sensitive words -> [ANONYMIZED]
  PSEUDO "in" OUTPUT "out" [REMNUM]   names -> [PERSON-nnnnnnn]
                                      other sensitive words -> [ANONYMIZED-nnnnnnn]
  EXIT                                exit

  REMNUM                              numbers anonymized as well

)";

std::vector<std::string> split(std::string_view line)
{
    std::vector<std::string> words;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ' || line[i] == '\t') {
            ++i;
        } else if (line[i] == '"') {
            const auto end = line.find('"', i + 1);
            if (end == std::string_view::npos)
                throw Error("missing closing quote");
            words.emplace_back(line.substr(i + 1, end - i - 1));
            i = end + 1;
        } else {
            const auto end = std::min(line.find_first_of(" \t\"", i), line.size());
            words.emplace_back(line.substr(i, end - i));
            i = end;
        }
    }
    return words;
}

std::string upper(std::string word)
{
    for (char& c : word)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return word;
}

std::string read_file(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw Error("cannot open " + to_utf8(path));
    return {std::istreambuf_iterator<char>(in), {}};
}

void write_file(const std::filesystem::path& path, std::string_view content)
{
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    if (!(out << content))
        throw Error("cannot write " + to_utf8(path));
}

CommandKind command_kind(const std::string& word)
{
    const auto name = upper(word);
    if (name == "HELP")
        return CommandKind::Help;
    if (name == "SETUP")
        return CommandKind::Setup;
    if (name == "ANON")
        return CommandKind::Anon;
    if (name == "PSEUDO")
        return CommandKind::Pseudo;
    if (name == "EXIT")
        return CommandKind::Exit;
    throw Error("unknown command " + word + ", type HELP");
}

} // namespace

std::optional<Command> parse_command(std::string_view line)
{
    const auto words = split(line);
    if (words.empty())
        return std::nullopt;

    Command command;
    command.kind = command_kind(words[0]);
    const bool anonymizes = command.kind == CommandKind::Anon || command.kind == CommandKind::Pseudo;
    const bool reads_file = anonymizes || command.kind == CommandKind::Setup;
    std::size_t i = 1;

    if (reads_file) {
        if (i == words.size())
            throw Error("must specify input path");
        command.input = to_path(words[i++]);
    }

    if (anonymizes) {
        for (; i < words.size(); ++i) {
            const auto option = upper(words[i]);
            if (option == "REMNUM") {
                command.remove_numbers = true;
            } else if (option == "OUTPUT") {
                if (++i == words.size())
                    break;
                command.output = to_path(words[i]);
            } else {
                throw Error("unknown option " + words[i]);
            }
        }
        if (command.output.empty())
            throw Error("must specify output path");
    }

    if (i < words.size())
        throw Error("unexpected argument " + words[i]);

    return command;
}

void execute(const Command& command, Lexicon& lexicon)
{
    switch (command.kind) {
    case CommandKind::Help:
        std::cout << help;
        break;
    case CommandKind::Setup:
        run_setup(read_file(command.input), lexicon);
        break;
    case CommandKind::Anon:
    case CommandKind::Pseudo: {
        const auto mode = command.kind == CommandKind::Anon ? Mode::Anon : Mode::Pseudo;
        write_file(command.output, anonymize(read_file(command.input), lexicon, mode, command.remove_numbers));
        std::cout << "saved to " << to_utf8(command.output) << '\n';
        break;
    }
    case CommandKind::Exit:
        break;
    }
}

} // namespace xerxes
