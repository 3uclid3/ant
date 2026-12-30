#include <ant/database.hpp>
#include <doctest/doctest.h>

#include <array>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>

#include "testing/expect_assert.hpp"

namespace ant { namespace {

template<typename T>
concept can_record_destroy = requires(T& changes) { changes.emplace_destroy(entity{}); };

static_assert(!std::is_default_constructible_v<batch>);
static_assert(std::is_constructible_v<batch, const schema&>);
static_assert(!std::is_constructible_v<batch, schema&&>);
static_assert(!std::is_invocable_v<decltype(&database::make_batch), database&&>);
static_assert(!std::is_copy_constructible_v<batch>);
static_assert(!std::is_copy_assignable_v<batch>);
static_assert(!std::is_move_assignable_v<batch>);
static_assert(!can_record_destroy<batch>);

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
    batch foreign = other.make_batch();
};

TEST_CASE_FIXTURE(ownership_fixture, "database::execute: rejects a foreign batch before invoking the system")
{
    bool ran = false;
    testing::expect_assert([&] { db.execute([&](changeset_of<create>) { ran = true; }, foreign); }, "batch belongs to another database");
    CHECK_FALSE(ran);
}

TEST_CASE_FIXTURE(ownership_fixture, "binding::invoke: rejects a foreign batch before invoking the system")
{
    bool ran = false;
    auto system = db.bind([&](changeset_of<create>) { ran = true; });
    testing::expect_assert([&] { system.invoke(foreign); }, "batch belongs to another database");
    CHECK_FALSE(ran);
}

TEST_CASE_FIXTURE(ownership_fixture, "database::flush: rejects a foreign batch before consuming any changes")
{
    using pair = ownership_scene::relation<"pair">;
    const auto local = ownership_scene::setup(testing::database_scene_backend{db});
    const auto remote = ownership_scene::setup(testing::database_scene_backend{other});
    REQUIRE_EQ(local.a, remote.a);
    REQUIRE_EQ(local.b, remote.b);

    std::array batches{db.make_batch(), std::move(foreign)};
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

using value = testing::component<0>;
using spawn = changeset_of<create, attach<value>>;
using set_value = changeset_of<set_env<value>>;

struct batch_fixture
{
    database db{testing::scene<"component 0">::make_schema()};
    batch changes = db.make_batch();
};

TEST_CASE_FIXTURE(batch_fixture, "database::execute: creates the identity immediately and publishes the row at flush")
{
    const auto e = db.execute(
        [](spawn cs) {
            const auto id = cs.create();
            cs.attach<value>(id, 42);
            return id;
        },
        changes);

    CHECK(db.inspect().contains(e));
    db.execute([&](query_of<const value> rows) { CHECK_FALSE(rows.row(e).has_value()); });
    db.flush(std::span{&changes, 1});
    db.execute([&](query_of<const value> rows) {
        auto row = rows.row(e);
        REQUIRE(row.has_value());
        CHECK_EQ(row->get<value>().value, 42u);
    });
}

TEST_CASE_FIXTURE(batch_fixture, "binding::invoke: changeset writes into the provided batch")
{
    auto record = db.bind([](set_value cs) { cs.set_env<value>(42); });
    record.invoke(changes);

    CHECK_FALSE(db.inspect().has_env<value>());
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 42u);
}

TEST_CASE_FIXTURE(batch_fixture, "batch: move construction transfers pending changes and leaves an empty reusable source")
{
    db.execute([](set_value cs) { cs.set_env<value>(12); }, changes);
    std::vector<batch> batches;
    batches.push_back(std::move(changes));
    batches.reserve(batches.capacity() + 1);
    CHECK_EQ(&changes.schema(), &db.schema());
    CHECK_EQ(&batches.front().schema(), &db.schema());

    db.flush(std::span{&changes, 1});
    CHECK_FALSE(db.inspect().has_env<value>());
    db.flush(batches);
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 12u);

    db.execute([](set_value cs) { cs.set_env<value>(42); }, changes);
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 42u);
}

TEST_CASE_FIXTURE(batch_fixture, "database::flush: an empty span and a consumed batch have no effect")
{
    db.flush(std::span<batch>{});
    db.execute([](set_value cs) { cs.set_env<value>(12); }, changes);
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has_env<value>());
    db.execute([](env_of<value> env) { env.get<value>().value = 17; });
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 17u);

    db.execute([](set_value cs) { cs.set_env<value>(42); }, changes);
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 42u);
}

TEST_CASE_FIXTURE(batch_fixture, "database::flush: the first attachment in input order wins")
{
    std::array batches{db.make_batch(), db.make_batch()};
    auto e = db.execute([](changeset_of<create> cs) { return cs.create(); }, batches[0]);

    auto record = [&](batch& target, unsigned n) {
        db.execute([&](changeset_of<attach<value>> cs) { cs.attach<value>(e, n); }, target);
    };
    SUBCASE("recording order within one batch")
    {
        record(batches[0], 12);
        record(batches[0], 42);
    }
    SUBCASE("span order across batches")
    {
        record(batches[1], 42);
        record(batches[0], 12);
    }
    db.flush(batches);
    REQUIRE(db.inspect().has<value>(e));
    CHECK_EQ(db.inspect().get<value>(e)->value, 12u);
}

TEST_CASE_FIXTURE(batch_fixture, "database::flush: the first environment set in input order wins")
{
    std::array batches{db.make_batch(), db.make_batch()};
    unsigned n = 0;
    auto record = db.bind([&](set_value cs) { cs.set_env<value>(n); });
    SUBCASE("recording order within one batch")
    {
        n = 12;
        record.invoke(batches[0]);
        n = 42;
        record.invoke(batches[0]);
    }
    SUBCASE("span order across batches")
    {
        n = 42;
        record.invoke(batches[1]);
        n = 12;
        record.invoke(batches[0]);
    }
    db.flush(batches);
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 12u);
}

TEST_CASE("database::flush: detaching an absent component leaves a rowless entity alive")
{
    using scene = testing::scene<"component 0\nentity empty">;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    auto batch = db.make_batch();
    db.on_detach<testing::component<0>>([](entity, const testing::component<0>&) { FAIL("unexpected detach"); });
    db.execute([&](changeset_of<detach<testing::component<0>>> cs) { cs.detach<testing::component<0>>(entities.empty); }, batch);
    db.flush(std::span{&batch, 1});
    CHECK(db.inspect().contains(entities.empty));
    CHECK_FALSE(db.inspect().has<testing::component<0>>(entities.empty));
}

TEST_CASE("database::flush: detach callbacks record changes for the next round")
{
    using scene = testing::scene<"component 1\nentity target 0=42">;
    using saved = testing::component<1>;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    auto changes = db.make_batch();

    db.on_detach<value>([&](entity actual, const value& removed, changeset_of<set_env<saved>> cs) {
        CHECK_EQ(actual, entities.target);
        cs.set_env<saved>(removed.value);
    });
    db.on_detach<value>([](entity, const value&, env_of<const saved*> env) {
        CHECK_FALSE(env.has<saved>());
    });

    db.execute([&](changeset_of<detach<value>> cs) { cs.detach<value>(entities.target); }, changes);
    db.flush(std::span{&changes, 1});

    REQUIRE(db.inspect().has_env<saved>());
    CHECK_EQ(db.inspect().get_env<saved>()->value, 42u);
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

    auto changes = db.make_batch();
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

    auto changes = db.make_batch();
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
