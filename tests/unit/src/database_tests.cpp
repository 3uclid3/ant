#include <ant/database.hpp>
#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <span>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>

#include "testing/expect_assert.hpp"

namespace ant { namespace {

TEST_CASE("database::execute: preserves a reference returned by a named system")
{
    database db{testing::scene<"component 0">::make_schema()};
    int value = 42;
    auto read = [&](query_of<const testing::component<0>>) -> int& { return value; };

    CHECK_EQ(&db.execute(read), &value);
}

TEST_CASE("database::execute: returns a move-only result from a const system with a batch")
{
    database db{testing::scene<"component 0">::make_schema()};
    batch changes{db.schema()};
    const auto spawn = [](changeset_of<create> cs) { return std::make_unique<entity>(cs.create()); };

    const auto created = db.execute(spawn, changes);

    REQUIRE(created);
    CHECK(db.inspect().contains(*created));
}

#if ANT_ASSERT_ENABLED
using ownership_scene = testing::scene<R"(
    component 0
    relation pair one:left one:right
    entity a
    entity b
)">;

struct ownership_fixture
{
    database db{ownership_scene::make_schema()};
    database other{ownership_scene::make_schema()};
    batch foreign{other.schema()};
};

TEST_CASE_FIXTURE(ownership_fixture, "database::execute: rejects a foreign batch before invoking the system")
{
    bool ran = false;
    testing::expect_assert([&] { db.execute([&](changeset_of<create>) { ran = true; }, foreign); }, "batch belongs to another database");
    CHECK_FALSE(ran);
}

TEST_CASE_FIXTURE(ownership_fixture, "database::flush: rejects a foreign batch before consuming any changes")
{
    using pair = ownership_scene::relation<"pair">;
    const auto local = ownership_scene::setup(testing::database_scene_backend{db});
    const auto remote = ownership_scene::setup(testing::database_scene_backend{other});
    REQUIRE_EQ(local.a, remote.a);
    REQUIRE_EQ(local.b, remote.b);

    std::array batches{batch{db.schema()}, std::move(foreign)};
    db.execute([&](changeset_of<attach<testing::component<0>>> cs) { cs.attach<testing::component<0>>(local.a, 42); }, batches[0]);
    other.execute(
        [&](changeset_of<link<pair>> cs) {
            cs.link<pair, pair::first_role, pair::second_role>(remote.a, remote.b);
        },
        batches[1]);

    testing::expect_assert([&] { db.flush(batches); }, "batch belongs to another database");
    CHECK_FALSE(db.inspect().has<testing::component<0>>(local.a));
    db.execute([&](query_of<join<pair, pair::second_role>> rows) { CHECK_FALSE(rows.row(local.a).has_value()); });

    db.flush(std::span{batches}.first(1));
    other.flush(std::span{batches}.last(1));
    REQUIRE(db.inspect().has<testing::component<0>>(local.a));
    CHECK_EQ(db.inspect().get<testing::component<0>>(local.a)->value, 42u);
    other.execute([&](query_of<join<pair, pair::second_role>> rows) { CHECK(rows.row(remote.a).has_value()); });
}
#endif

TEST_CASE("database::flush: detaching an absent component leaves a rowless entity alive")
{
    using scene = testing::scene<"component 0\nentity empty">;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    batch changes{db.schema()};
    db.on_detach<testing::component<0>>([](entity, const testing::component<0>&) { FAIL("unexpected detach"); });
    db.execute([&](changeset_of<detach<testing::component<0>>> cs) { cs.detach<testing::component<0>>(entities.empty); }, changes);
    db.flush(std::span{&changes, 1});
    CHECK(db.inspect().contains(entities.empty));
    CHECK_FALSE(db.inspect().has<testing::component<0>>(entities.empty));
}

TEST_CASE("database::flush: executes cascading lifecycle changes until empty")
{
    database db{testing::scene<"component 0 1 2">::make_schema()};

    db.on_attach<testing::component<0>>([](entity e, testing::component<0>&, changeset_of<attach<testing::component<1>>> changes) {
        changes.attach<testing::component<1>>(e, 42);
    });
    db.on_attach<testing::component<1>>([](entity e, testing::component<1>&, changeset_of<attach<testing::component<2>>> changes) {
        changes.attach<testing::component<2>>(e, 24);
    });

    batch changes{db.schema()};
    const entity e = db.execute(
        [](changeset_of<create, attach<testing::component<0>>> cs) {
            const entity e = cs.create();
            cs.attach<testing::component<0>>(e);
            return e;
        },
        changes);

    db.flush(std::span{&changes, 1});

    const inspector inspect = db.inspect();
    REQUIRE_NE(inspect.get<testing::component<1>>(e), nullptr);
    REQUIRE_NE(inspect.get<testing::component<2>>(e), nullptr);
    CHECK_EQ(inspect.get<testing::component<1>>(e)->value, 42);
    CHECK_EQ(inspect.get<testing::component<2>>(e)->value, 24);
}

TEST_CASE("database::flush: lifecycle changes can destroy an entity")
{
    database db{testing::scene<"component 0">::make_schema()};

    db.on_attach<testing::component<0>>([](entity e, testing::component<0>&, changeset_of<destroy> changes) {
        changes.destroy(e);
    });

    int detach_calls = 0;
    db.on_detach<testing::component<0>>([&detach_calls](entity, const testing::component<0>& component) {
        CHECK_EQ(component.value, 42);
        ++detach_calls;
    });

    batch changes{db.schema()};
    const entity e = db.execute(
        [](changeset_of<create, attach<testing::component<0>>> cs) {
            const entity e = cs.create();
            cs.attach<testing::component<0>>(e, 42);
            return e;
        },
        changes);

    db.flush(std::span{&changes, 1});

    CHECK_EQ(detach_calls, 1);
    CHECK_FALSE(db.inspect().contains(e));
}

}} // namespace ant
