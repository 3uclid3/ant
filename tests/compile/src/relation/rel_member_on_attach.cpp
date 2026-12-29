// expected-error: no matching function .*on_attach<

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.on_attach<parent_member>([](entity, parent_member&) {});
}

}} // namespace ant
