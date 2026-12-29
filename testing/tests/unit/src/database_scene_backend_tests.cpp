#include <ant.testing/database_scene_backend.hpp>
#include <doctest/doctest.h>

#include <ant.testing/scene.hpp>

namespace ant::testing { namespace {

TEST_CASE("database_scene_backend: setup flushes component values onto the named entities")
{
    using sample = scene<"entity a 0=42\nentity b 0=17\nentity empty">;
    database db{sample::make_schema()};
    const auto entities = sample::setup(database_scene_backend{db});

    const auto inspect = db.inspect();
    REQUIRE_NE(inspect.get<component<0>>(entities.a), nullptr);
    REQUIRE_NE(inspect.get<component<0>>(entities.b), nullptr);
    CHECK_EQ(inspect.get<component<0>>(entities.a)->value, 42);
    CHECK_EQ(inspect.get<component<0>>(entities.b)->value, 17);
    CHECK(inspect.contains(entities.empty));
    CHECK_FALSE(inspect.has<component<0>>(entities.empty));
}

}} // namespace ant::testing
