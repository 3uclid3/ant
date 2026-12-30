// expected-error: no matching function.*batch

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test() -> void;

auto test() -> void
{
    batch changes{};
}

}} // namespace ant
