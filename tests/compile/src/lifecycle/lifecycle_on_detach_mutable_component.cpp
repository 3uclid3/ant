// expected-error: no match for call to .*lambda.*const .*component<0>&

#include <ant/database.hpp>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>

namespace ant { namespace {

[[maybe_unused]] auto register_callback() -> void
{
    database db{testing::scene<"component 0">::make_schema()};
    auto callback = [](entity, testing::component<0>&, query_of<const testing::component<0>>) {};
    db.on_detach<testing::component<0>>(callback);
}

}} // namespace ant
