// expected-error: relationship.*component

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db, change_accumulator& changes) -> void;

auto test(database& db, change_accumulator& changes) -> void
{
    db.execute([](changeset_of<attach<int, parenthood>>) {}, changes);
}

}} // namespace ant
