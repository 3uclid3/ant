#include <ant/reflection/relation.hpp>
#include <doctest/doctest.h>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>
#include <ant/inspector.hpp>
#include <ant/reflection/detail/relation_vtable.hpp>

namespace ant::reflection { namespace {

using scene = testing::scene<R"(
    relation family one:parent many:child
    entity root
    entity left
    link family root left
)">;
using family = scene::relation<"family">;

struct fixture
{
    database db{scene::make_schema()};
    scene::entities entities{scene::setup(testing::database_scene_backend{db})};
    inspector inspect{db.inspect()};
    relation entry{detail::relation_vtable_of<family>()};
};

TEST_CASE_FIXTURE(fixture, "reflection::relation::read: returns partners for the selected role")
{
    const auto parents = entry.read(inspect, entities.left, relation_end::second);
    REQUIRE_EQ(parents.size(), 1);
    CHECK_EQ(parents.front(), entities.root);
    CHECK(entry.read(inspect, entities.left, relation_end::first).empty());
}

TEST_CASE_FIXTURE(fixture, "reflection::relation::read: returns an empty span for an invalid handle")
{
    CHECK(entry.read(inspect, entity{999}, relation_end::first).empty());
}

}} // namespace ant::reflection
