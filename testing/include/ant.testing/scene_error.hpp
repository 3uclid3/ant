#pragma once

#include <stdexcept>

namespace ant::testing {

struct scene_error : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

} // namespace ant::testing
