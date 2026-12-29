#include <ant/database.hpp>

namespace {

struct position
{};

[[maybe_unused]] auto execute(ant::database& db) -> void
{
    db.execute([](ant::query_of<const position>) {});
}

} // namespace
