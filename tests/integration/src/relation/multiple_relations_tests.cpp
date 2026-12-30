#include <doctest/doctest.h>

#include <span>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

struct source;
struct target;
struct owns : rel<one<source>, many<target>>
{};
struct manages : owns
{};

using objects = testing::scene<"entity owner\nentity manager\nentity item">;
using owned = query_of<join<owns, source>>;
using managed = query_of<join<manages, source>>;

TEST_CASE("relationships: an indirectly derived relation with the same roles can be linked and unlinked independently")
{
    database db{schema::builder{}.define<owns>().define<manages>().build()};
    const auto entities = objects::setup(testing::database_scene_backend{db});
    batch changes = db.make_batch();
    db.execute(
        [&](changeset_of<link<owns, manages>> cs) {
            cs.link<owns, source, target>(entities.owner, entities.item);
            cs.link<manages, source, target>(entities.manager, entities.item);
        },
        changes);
    db.flush(std::span{&changes, 1});

    db.execute([&](owned items, managed tasks) {
        auto item = items.row(entities.item);
        auto task = tasks.row(entities.item);
        REQUIRE(item.has_value());
        REQUIRE(task.has_value());
        CHECK_EQ((item->join<owns, source>().entity()), entities.owner);
        CHECK_EQ((task->join<manages, source>().entity()), entities.manager);
    });

    db.execute(
        [&](changeset_of<unlink<owns>> cs) {
            cs.unlink<owns, source, target>(entities.owner, entities.item);
        },
        changes);
    db.flush(std::span{&changes, 1});
    db.execute([&](owned items, managed tasks) {
        CHECK_FALSE(items.row(entities.item).has_value());
        auto task = tasks.row(entities.item);
        REQUIRE(task.has_value());
        CHECK_EQ((task->join<manages, source>().entity()), entities.manager);
    });

    db.execute(
        [&](changeset_of<unlink<manages>> cs) {
            cs.unlink<manages, source, target>(entities.manager, entities.item);
        },
        changes);
    db.flush(std::span{&changes, 1});
    db.execute([&](owned items, managed tasks) {
        CHECK_FALSE(items.row(entities.item).has_value());
        CHECK_FALSE(tasks.row(entities.item).has_value());
    });
}

TEST_CASE("relationships: destruction releases single and collection memberships across relation types")
{
    using scene = testing::scene<R"(
        relation ownership one:owner many:item
        relation assignment one:driver one:vehicle
        entity person
        entity car
        entity bike
        link ownership person car
        link ownership person bike
        link assignment person car
    )">;
    using ownership = scene::relation<"ownership">;
    using assignment = scene::relation<"assignment">;
    using items = query_of<join<ownership, ownership::first_role>>;
    using vehicles = query_of<join<assignment, assignment::first_role>>;

    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    batch changes = db.make_batch();
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.person); }, changes);
    db.flush(std::span{&changes, 1});

    CHECK_FALSE(db.inspect().contains(entities.person));
    CHECK(db.inspect().contains(entities.car));
    CHECK(db.inspect().contains(entities.bike));
    db.execute([&](items belongings, vehicles cars) {
        CHECK_FALSE(belongings.row(entities.car).has_value());
        CHECK_FALSE(belongings.row(entities.bike).has_value());
        CHECK_FALSE(cars.row(entities.car).has_value());
    });
}

}} // namespace ant
