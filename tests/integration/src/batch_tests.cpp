#include <doctest/doctest.h>

#include <span>
#include <utility>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

using scene = testing::scene<"component 0">;
using value = testing::component<0>;
using set_value = changeset_of<set_env<value>>;

TEST_CASE("batch: creation is immediate and attachment becomes visible on flush")
{
    database db{scene::make_schema()};
    batch changes{db.schema()};
    const auto e = db.execute(
        [](changeset_of<create, attach<value>> cs) {
            const auto id = cs.create();
            cs.attach<value>(id, 42);
            return id;
        },
        changes);

    CHECK(db.inspect().contains(e));
    CHECK_FALSE(db.inspect().has<value>(e));
    db.flush(std::span{&changes, 1});
    REQUIRE(db.inspect().has<value>(e));
    CHECK_EQ(db.inspect().get<value>(e)->value, 42u);
}

TEST_CASE("batch: move construction transfers pending changes and leaves an empty reusable source")
{
    database db{scene::make_schema()};
    batch changes{db.schema()};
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

TEST_CASE("batch: a reusable binding records into the batch supplied at each invocation")
{
    database db{scene::make_schema()};
    batch first{db.schema()};
    batch second{db.schema()};
    unsigned n = 12;
    auto record = db.bind([&](set_value cs) { cs.set_env<value>(n); });

    record.invoke(first);
    n = 42;
    record.invoke(second);
    CHECK_FALSE(db.inspect().has_env<value>());

    db.flush(std::span{&first, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 12u);
    db.flush(std::span{&second, 1});
    REQUIRE(db.inspect().has_env<value>());
    CHECK_EQ(db.inspect().get_env<value>()->value, 42u);
}

}} // namespace ant
