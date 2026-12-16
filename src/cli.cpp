#include "cli.hpp"
#include "anonymizer.hpp"
#include "error.hpp"
#include "setup.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <cctype>
#include <format>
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
  UNKNOWN "sample"                    unknown words of a sample, no review
  ANON "in" OUTPUT "out" [REMNUM] [REMDATE]
                                      sensitive words -> [ANONYMIZED]
  PSEUDO "in" OUTPUT "out" [REMNUM] [REMDATE]
                                      names -> [PERSON-nnnnnnn]
                                      other sensitive words -> [ANONYMIZED-nnnnnnn]
  KEEP "word" ...                     word never anonymized (specific.txt)
  UNKEEP "word" ...                   word out of specific.txt
  DENY "word" ...                     word always anonymized (denied.txt)
  UNDENY "word" ...                   word out of denied.txt
  SPECIFIC                            words of specific.txt
  DENIED                              words of denied.txt
  EXIT                                exit

  REMNUM                              numbers anonymized as well
  REMDATE                             dates anonymized as well

)";

constexpr std::pair<std::string_view, CommandKind> commands[] = {
    {"HELP", CommandKind::Help},       {"SETUP", CommandKind::Setup},       {"UNKNOWN", CommandKind::Unknown},
    {"ANON", CommandKind::Anon},       {"PSEUDO", CommandKind::Pseudo},     {"KEEP", CommandKind::Keep},
    {"UNKEEP", CommandKind::Unkeep},   {"DENY", CommandKind::Deny},         {"UNDENY", CommandKind::Undeny},
    {"SPECIFIC", CommandKind::Specific}, {"DENIED", CommandKind::Denied}, {"EXIT", CommandKind::Exit},
};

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
    std::string text{std::istreambuf_iterator<char>(in), {}};
    if (!is_utf8(text))
        throw Error(to_utf8(path) + " is not a UTF-8 text file");
    return text;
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
    const auto command = std::ranges::find(commands, name, &std::pair<std::string_view, CommandKind>::first);
    if (command == std::ranges::end(commands))
        throw Error("unknown command " + word + ", type HELP");
    return command->second;
}

void print_words(const WordSet& words, std::string_view file)
{
    for (const auto& word : sorted(words))
        std::cout << word << '\n';
    std::cout << std::format("{} word{} in {}\n", words.size(), words.size() == 1 ? "" : "s", file);
}

void confirm(const std::vector<std::string>& words, std::string_view what)
{
    if (words.size() == 1)
        std::cout << words.front() << ' ' << what << '\n';
    else
        std::cout << words.size() << " words " << what << '\n';
}

void anonymize_file(const Command& command, const std::filesystem::path& input, const std::filesystem::path& output,
                    const Lexicon& lexicon)
{
    const auto mode = command.kind == CommandKind::Anon ? Mode::Anon : Mode::Pseudo;
    write_file(output, anonymize(read_file(input), lexicon, mode, command.remove_numbers, command.remove_dates));
}

void anonymize_folder(const Command& command, const Lexicon& lexicon)
{
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(command.input))
        if (entry.is_regular_file())
            files.push_back(entry.path());
    std::ranges::sort(files);
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::filesystem::path name = std::format("{:03}", i + 1);
        name += files[i].extension();
        anonymize_file(command, files[i], command.output / name, lexicon);
        std::cout << to_utf8(files[i].filename()) << " -> " << to_utf8(name) << '\n';
    }
}

} // namespace

std::optional<Command> parse_command(std::string_view line)
{
    const auto words = split(line);
    if (words.empty())
        return std::nullopt;

    Command command;
    command.kind = command_kind(words[0]);
    const auto kind = command.kind;
    const bool anonymizes = kind == CommandKind::Anon || kind == CommandKind::Pseudo;
    const bool reads_file = anonymizes || kind == CommandKind::Setup || kind == CommandKind::Unknown;
    const bool takes_word = kind == CommandKind::Keep || kind == CommandKind::Unkeep || kind == CommandKind::Deny
        || kind == CommandKind::Undeny;
    std::size_t i = 1;

    if (reads_file) {
        if (i == words.size())
            throw Error("must specify input path");
        command.input = to_path(words[i++]);
    }

    if (takes_word) {
        if (i == words.size())
            throw Error("must specify a word");
        while (i < words.size())
            command.words.push_back(words[i++]);
    }

    if (anonymizes) {
        for (; i < words.size(); ++i) {
            const auto option = upper(words[i]);
            if (option == "REMNUM") {
                command.remove_numbers = true;
            } else if (option == "REMDATE") {
                command.remove_dates = true;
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
    case CommandKind::Unknown:
        list_unknown(read_file(command.input), lexicon);
        break;
    case CommandKind::Anon:
    case CommandKind::Pseudo:
        if (std::filesystem::is_directory(command.input))
            anonymize_folder(command, lexicon);
        else
            anonymize_file(command, command.input, command.output, lexicon);
        std::cout << "saved to " << to_utf8(command.output) << '\n';
        break;
    case CommandKind::Keep:
        keep(lexicon, command.words);
        confirm(command.words, "kept");
        break;
    case CommandKind::Unkeep:
        unkeep(lexicon, command.words);
        confirm(command.words, "no longer kept");
        break;
    case CommandKind::Deny:
        deny(lexicon, command.words);
        confirm(command.words, "always anonymized");
        break;
    case CommandKind::Undeny:
        undeny(lexicon, command.words);
        confirm(command.words, "no longer always anonymized");
        break;
    case CommandKind::Specific:
        print_words(lexicon.specific, "specific.txt");
        break;
    case CommandKind::Denied:
        print_words(lexicon.denied, "denied.txt");
        break;
    case CommandKind::Exit:
        break;
    }
}

} // namespace xerxes
