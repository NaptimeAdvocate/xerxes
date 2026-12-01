cmake_minimum_required(VERSION 3.20)
project(xerxes LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# build/compile_commands.json, for editors
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(xerxes
    src/main.cpp
    src/anonymizer.cpp
    src/cli.cpp
    src/console.cpp
    src/lexicon.cpp
    src/pseudonyms.cpp
    src/setup.cpp
    src/tokenizer.cpp
    src/utf8.cpp
)

target_compile_definitions(xerxes PRIVATE XERXES_DICTIONARY_DIR="${CMAKE_SOURCE_DIR}/dictionaries")
target_compile_options(xerxes PRIVATE -Wall -Wextra -Wpedantic)

# standalone executable, no MinGW DLLs
if(MINGW)
    target_link_options(xerxes PRIVATE -static)
endif()
