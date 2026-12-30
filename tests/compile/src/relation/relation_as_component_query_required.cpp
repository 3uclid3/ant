// expected-error: (relationship.*component|template constraint failure.*query)

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](query_of<parenthood>) {});
}

}} // namespace ant
