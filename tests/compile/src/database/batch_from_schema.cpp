// expected-error: private

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    batch changes{db.schema()};
}

}} // namespace ant
