#include "console.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace xerxes {

void enable_utf8_console()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

} // namespace xerxes
