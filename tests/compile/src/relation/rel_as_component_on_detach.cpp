// expected-error: no matching function .*on_detach<|relationship.*component

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.on_detach<parenthood>([](entity, const parenthood&) {});
}

}} // namespace ant
