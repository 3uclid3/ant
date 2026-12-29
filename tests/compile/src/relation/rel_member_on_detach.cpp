// expected-error: no matching function .*on_detach<

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.on_detach<child_member>([](entity, const child_member&) {});
}

}} // namespace ant
