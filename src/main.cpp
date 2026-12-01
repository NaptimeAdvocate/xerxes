#include "cli.hpp"
#include "console.hpp"
#include "error.hpp"
#include "lexicon.hpp"
#include "utf8.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace {
// beautiful ascii
constexpr std::string_view banner = R"(
▀\    ▀\ ▀\▀\▀\▀\ ▀\▀\▀\▀\ ▀\    ▀\ ▀\▀\▀\▀\ ▀\▀\▀\▀\
  ▀\▀\   ▀\       ▀\    ▀\   ▀\▀\   ▀\       ▀\
   ▀\    ▀\▀\▀\   ▀\▀\▀\▀\    ▀\    ▀\▀\▀\   ▀\▀\▀\▀\
  ▀\▀\   ▀\       ▀\  ▀\     ▀\▀\   ▀\             ▀\
 ▀\  ▀\  ▀\       ▀\   ▀\   ▀\  ▀\  ▀\             ▀\
▀\    ▀\ ▀\▀\▀\▀\ ▀\    ▀\ ▀\    ▀\ ▀\▀\▀\▀\ ▀\▀\▀\▀\

Data anonymizer. To see what commands you can use, type HELP

)";

} // namespace

int main()
{
    xerxes::enable_utf8_console();
    std::cout << banner;

    xerxes::Lexicon lexicon;
    try {
        lexicon = xerxes::load_lexicon(xerxes::to_path(XERXES_DICTIONARY_DIR));
    } catch (const xerxes::Error& error) {
        std::cout << "error: " << error.what() << '\n';
        return 1;
    }

    std::string line;
    while (std::cout << "xerxes> " && std::getline(std::cin, line)) {
        try {
            const auto command = xerxes::parse_command(line);
            if (!command)
                continue;
            if (command->kind == xerxes::CommandKind::Exit)
                break;
            xerxes::execute(*command, lexicon);
        } catch (const xerxes::Error& error) {
            std::cout << "error: " << error.what() << '\n';
        }
    }
}
