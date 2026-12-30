// expected-error: private

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test() -> void;

auto test() -> void
{
    batch changes{schema::builder{}.build()};
}

}} // namespace ant
