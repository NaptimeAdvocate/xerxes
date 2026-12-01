#pragma once

#include <stdexcept>

namespace xerxes {

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

} // namespace xerxes
