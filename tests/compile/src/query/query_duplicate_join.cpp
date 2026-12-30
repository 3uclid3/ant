// expected-error: duplicate relation[+]role pair

#include <ant/database.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};
struct component
{};

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](query_of<join<relationship, child>, join<relationship, child, component>>) {});
}

}} // namespace ant
