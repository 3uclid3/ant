// expected-error: env_signature_traits: .*relationship.*component

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](env_of<const parent_member*>) {});
}

}} // namespace ant
