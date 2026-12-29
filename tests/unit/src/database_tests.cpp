#include <ant/database.hpp>
#include <doctest/doctest.h>

#include <array>
#include <span>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>

#include "testing/expect_assert.hpp"

namespace ant { namespace {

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
    change_accumulator foreign{other.schema()};
};

TEST_CASE_FIXTURE(ownership_fixture, "database::execute: rejects a foreign accumulator before invoking the system")
{
    bool ran = false;
    testing::expect_assert([&] { db.execute([&](changeset_of<create>) { ran = true; }, foreign); }, "accumulator belongs to another database");
    CHECK_FALSE(ran);
}

TEST_CASE_FIXTURE(ownership_fixture, "binding::invoke: rejects a foreign accumulator before invoking the system")
{
    bool ran = false;
    auto system = db.bind([&](changeset_of<create>) { ran = true; });
    testing::expect_assert([&] { system.invoke(foreign); }, "accumulator belongs to another database");
    CHECK_FALSE(ran);
}

TEST_CASE_FIXTURE(ownership_fixture, "database::flush: rejects a foreign accumulator before consuming any changes")
{
    using pair = ownership_scene::relation<"pair">;
    const auto local = ownership_scene::setup(testing::database_scene_backend{db});
    const auto remote = ownership_scene::setup(testing::database_scene_backend{other});
    REQUIRE_EQ(local.a, remote.a);
    REQUIRE_EQ(local.b, remote.b);

    std::array batch{change_accumulator{db.schema()}, std::move(foreign)};
    batch[0].emplace_attach<testing::component<0>>(local.a);
    batch[1].emplace_link<pair, pair::first_role, pair::second_role>(remote.a, remote.b);

    testing::expect_assert([&] { db.flush(batch); }, "accumulator belongs to another database");
    CHECK_EQ(batch[0].size(), 1);
    CHECK_EQ(batch[1].size(), 1);
    CHECK_FALSE(db.inspect().has<testing::component<0>>(local.a));
    db.execute([&](query_of<join<pair, pair::second_role>> rows) { CHECK_FALSE(rows.row(local.a).has_value()); });
}
#endif

TEST_CASE("database::flush: detaching an absent component leaves a rowless entity alive")
{
    using scene = testing::scene<"component 0\nentity empty">;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    change_accumulator batch{db.schema()};
    db.on_detach<testing::component<0>>([](entity, const testing::component<0>&) { FAIL("unexpected detach"); });
    batch.emplace_detach<testing::component<0>>(entities.empty);
    db.flush(std::span{&batch, 1});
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

    change_accumulator accumulator{db.schema()};
    const entity e = db.execute(
        [](changeset_of<create, attach<testing::component<0>>> cs) {
            const entity e = cs.create();
            cs.attach<testing::component<0>>(e);
            return e;
        },
        accumulator);

    db.flush(std::span<change_accumulator>{&accumulator, 1});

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

    change_accumulator accumulator{db.schema()};
    const entity e = db.execute(
        [](changeset_of<create, attach<testing::component<0>>> cs) {
            const entity e = cs.create();
            cs.attach<testing::component<0>>(e, 42);
            return e;
        },
        accumulator);

    db.flush(std::span<change_accumulator>{&accumulator, 1});

    CHECK_EQ(detach_calls, 1);
    CHECK_FALSE(db.inspect().contains(e));
}

}} // namespace ant
