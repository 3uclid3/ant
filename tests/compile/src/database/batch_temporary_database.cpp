// expected-error: passing .*database.*discards qualifiers

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto test() -> batch;

auto test() -> batch
{
    return database{schema::builder{}.build()}.make_batch();
}

}} // namespace ant
