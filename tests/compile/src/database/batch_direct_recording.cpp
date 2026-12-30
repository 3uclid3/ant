// expected-error: no member named.*emplace_destroy

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test(batch& changes) -> void;

auto test(batch& changes) -> void
{
    changes.emplace_destroy(entity{});
}

}} // namespace ant
