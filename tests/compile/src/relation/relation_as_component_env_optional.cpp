// expected-error: (relationship.*component|template constraint failure.*env)

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](env_of<const parenthood*>) {});
}

}} // namespace ant
