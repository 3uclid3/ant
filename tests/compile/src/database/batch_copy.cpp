// expected-error: deleted

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test(batch& changes) -> void;

auto test(batch& changes) -> void
{
    batch copy{changes};
}

}} // namespace ant
