// expected-error: root query requires a component or a join

#include <ant/database.hpp>

namespace ant { namespace {

struct component
{};

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](query_of<exclude<component>>) {});
}

}} // namespace ant
