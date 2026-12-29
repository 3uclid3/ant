#include <ant/database.hpp>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>

namespace ant { namespace {

auto invalid_query() -> void
{
    database database{testing::scene<"component 0">::make_schema()};

    [[maybe_unused]] auto query = database.compile_query<testing::component<0>>();
}

}} // namespace ant
