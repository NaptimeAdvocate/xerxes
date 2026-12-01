#pragma once

#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace xerxes {

class Pseudonyms {
public:
    std::string get(std::string_view prefix, const std::string& word);

private:
    int unique_number();

    std::mt19937 random_{std::random_device{}()};
    std::unordered_map<std::string, std::string> assigned_;
    std::unordered_set<int> used_;
};

} // namespace xerxes
