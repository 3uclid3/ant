#include <ant/database.hpp>

#include <ant.testing/scene.hpp>
#include <ant/change_accumulator.hpp>

namespace ant { namespace {

auto invalid_changeset() -> void
{
    database database{testing::scene<"component 0">::make_schema()};
    change_accumulator accumulator{database.schema()};

    [[maybe_unused]] auto changes = database.changeset<create>(accumulator);
}

}} // namespace ant
