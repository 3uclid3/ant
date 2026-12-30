#include <ant/reflection/registry.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/reflection/schema_extension.hpp>
#include <ant/schema.hpp>

namespace ant::reflection { namespace {

using position = testing::component<0>;
using velocity = testing::component<1>;

using scene = testing::scene<R"(
    relation family one:parent many:child
    entity root 0=17
    entity left 0=22 1=7
    entity right 0=42
    entity empty
    link family root left
    link family root right
)">;
using family = scene::relation<"family">;

struct fixture
{
    registry types;
    database db{schema::configure().extend<schema_extension>(types).define<family>().define<position>().define<velocity>().build()};
    scene::entities entities{scene::setup(testing::database_scene_backend{db})};
};

TEST_CASE_FIXTURE(fixture, "reflection::registry::visit_components: borrows the selected entity's components")
{
    const auto inspect = db.inspect();
    std::vector<const std::size_t*> values;
    types.visit_components(inspect, entities.left, [&](const_value_ref component) {
        const auto fields = component.type().fields();
        REQUIRE_EQ(fields.size(), 1);
        values.push_back(fields.front().read(component).try_as<std::size_t>());
    });
    REQUIRE_EQ(values.size(), 2);
    CHECK(std::ranges::contains(values, &inspect.get<position>(entities.left)->value));
    CHECK(std::ranges::contains(values, &inspect.get<velocity>(entities.left)->value));
}

TEST_CASE_FIXTURE(fixture, "reflection::registry::visit_components: skips absent components and internal memberships")
{
    int count = 0;
    types.visit_components(db.inspect(), entities.right, [&](const_value_ref value) {
        REQUIRE_NE(value.try_as<position>(), nullptr);
        CHECK_EQ(value.try_as<position>()->value, 42);
        ++count;
    });
    CHECK_EQ(count, 1);
}

TEST_CASE_FIXTURE(fixture, "reflection::registry: visits no values for an entity without a row")
{
    types.visit_components(db.inspect(), entities.empty, [](const_value_ref) { FAIL("unexpected component"); });
    types.visit_relations(db.inspect(), entities.empty, [](relation_view) { FAIL("unexpected relation"); });
}

TEST_CASE_FIXTURE(fixture, "reflection::component::read: returns a value only when the entity has the component")
{
    const auto inspect = db.inspect();
    REQUIRE_EQ(types.components().size(), 2);
    const component& speed = types.components()[1];
    const auto value = speed.read(inspect, entities.left);
    REQUIRE(value.has_value());
    CHECK_EQ(value->try_as<velocity>(), inspect.get<velocity>(entities.left));
    CHECK_FALSE(speed.read(inspect, entities.root).has_value());
}

TEST_CASE_FIXTURE(fixture, "reflection::relation::read: returns partners for the selected role")
{
    REQUIRE_EQ(types.relations().size(), 1);
    const relation& entry = types.relations().front();
    const auto parents = entry.read(db.inspect(), entities.left, relation_end::second);
    REQUIRE_EQ(parents.size(), 1);
    CHECK_EQ(parents.front(), entities.root);
    CHECK(entry.read(db.inspect(), entities.left, relation_end::first).empty());
}

TEST_CASE_FIXTURE(fixture, "reflection::relation::read: returns an empty span for an invalid handle")
{
    REQUIRE_FALSE(types.relations().empty());
    CHECK(types.relations().front().read(db.inspect(), entity{999}, relation_end::first).empty());
}

TEST_CASE_FIXTURE(fixture, "reflection::component::read: returns no value for an invalid handle")
{
    REQUIRE_FALSE(types.components().empty());
    CHECK_FALSE(types.components().front().read(db.inspect(), entity{999}).has_value());
}

TEST_CASE_FIXTURE(fixture, "reflection::registry: visits no values for an invalid handle")
{
    const entity invalid{999};
    types.visit_components(db.inspect(), invalid, [](const_value_ref) { FAIL("unexpected component"); });
    types.visit_relations(db.inspect(), invalid, [](relation_view) { FAIL("unexpected relation"); });
}

TEST_CASE_FIXTURE(fixture, "reflection::registry::visit_relations: visits both children in a single callback")
{
    int count = 0;
    types.visit_relations(db.inspect(), entities.root, [&](relation_view view) {
        ++count;
        CHECK_EQ(view.index, relation_indexer::get<family>());
        CHECK_EQ(view.role, relation_end::first);
        REQUIRE_EQ(view.related.size(), 2);
        CHECK(std::ranges::contains(view.related, entities.left));
        CHECK(std::ranges::contains(view.related, entities.right));
    });
    CHECK_EQ(count, 1);
}

TEST_CASE_FIXTURE(fixture, "reflection::registry::visit_relations: visits the parent of a child")
{
    int count = 0;
    types.visit_relations(db.inspect(), entities.right, [&](relation_view view) {
        ++count;
        CHECK_EQ(view.role, relation_end::second);
        REQUIRE_EQ(view.related.size(), 1);
        CHECK_EQ(view.related.front(), entities.root);
    });
    CHECK_EQ(count, 1);
}

}} // namespace ant::reflection
