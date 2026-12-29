// expected-error: template constraint failure.*has_role

#include <ant/database.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};
struct other_role;
struct component
{};

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](query_of<component, join<relationship, child, component, join<relationship, other_role, component>>>) {});
}

}} // namespace ant
