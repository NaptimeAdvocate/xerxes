#include "pseudonyms.hpp"

#include <format>

namespace xerxes {

std::string Pseudonyms::get(std::string_view prefix, const std::string& word)
{
    auto& pseudonym = assigned_[std::string(prefix) + ' ' + word];
    if (pseudonym.empty())
        pseudonym = std::format("[{}-{:07}]", prefix, unique_number());
    return pseudonym;
}

int Pseudonyms::unique_number()
{
    std::uniform_int_distribution<int> numbers(0, 9'999'999);
    int number;
    do
        number = numbers(random_);
    while (!used_.insert(number).second);
    return number;
}

} // namespace xerxes
