#include <ant/database.hpp>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>

namespace ant { namespace {

auto invalid_env() -> void
{
    database database{testing::scene<"component 0">::make_schema()};

    [[maybe_unused]] auto environment = database.env<testing::component<0>>();
}

}} // namespace ant
