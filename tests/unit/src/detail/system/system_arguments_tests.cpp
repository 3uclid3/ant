#include <ant/detail/system/system_arguments.hpp>
#include <doctest/doctest.h>

#include <iterator>
#include <memory>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>

#include "testing/scene_backend.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using component0 = testing::component<0>;
using component1 = testing::component<1>;
using environment = env_of<const component0>;
using optional_environment = env_of<const component0*>;
using query0 = query_of<const component0>;
using query1 = query_of<const component1>;
using changes = changeset_of<set_env<component1>>;

using fixture = scene_store<testing::scene<"component 0 1">>;

using distinct_queries_fixture = scene_store<testing::scene<R"(
    entity first 0
    entity second 1
    entity third 1
)">>;

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: returns an environment value")
{
    storage.envs.set<component0>(42);

    system_arguments<type_list<environment>> arguments;
    const auto result = arguments.invoke(storage, [](environment env) {
        return env.get<component0>().value;
    });

    CHECK_EQ(result, 42u);
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: invokes a void callable")
{
    int calls = 0;

    system_arguments<type_list<optional_environment>> arguments;
    arguments.invoke(storage, [&calls](optional_environment) { ++calls; });

    CHECK_EQ(calls, 1);
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: preserves a reference return")
{
    storage.envs.set<component0>(42);

    system_arguments<type_list<environment>> arguments;
    auto read = [](environment env) -> const component0& { return env.get<component0>(); };

    CHECK_EQ(&arguments.invoke(storage, read), storage.envs.get<component0>());
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: returns a move-only value")
{
    system_arguments<type_list<optional_environment>> arguments;

    auto result = arguments.invoke(storage, [](optional_environment) { return std::make_unique<int>(42); });

    REQUIRE(result);
    CHECK_EQ(*result, 42);
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: supplies a missing optional environment component")
{
    system_arguments<type_list<optional_environment>> arguments;

    CHECK_FALSE(arguments.invoke(storage, [](optional_environment env) { return env.has<component0>(); }));
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: writes through the supplied environment")
{
    storage.envs.set<component0>(1);

    system_arguments<type_list<env_of<component0>>> arguments;
    arguments.invoke(storage, [](env_of<component0> env) { env.get<component0>().value = 42; });

    CHECK_EQ(storage.envs.get<component0>()->value, 42u);
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: forwards supplied arguments before injected arguments")
{
    storage.envs.set<component0>(3);
    system_arguments<type_list<environment>> arguments;
    int result = 0;
    auto value = std::make_unique<int>(7);

    arguments.invoke(storage, [](int& output, std::unique_ptr<int> input, environment env) { output = *input + static_cast<int>(env.get<component0>().value); }, result, std::move(value));

    CHECK_EQ(result, 10);
    CHECK_FALSE(value);
}

TEST_CASE_FIXTURE(scene_store<testing::scene<"entity selected 0=42">>, "system_arguments::invoke: compiles a query on first invocation")
{
    system_arguments<type_list<query0>> arguments;

    arguments.invoke(storage, [e = entities.selected](query0 query) {
        const auto row = query.row(e);
        REQUIRE(row.has_value());
        CHECK_EQ(row->get<component0>().value, 42u);
    });
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: refreshes a query when a matching table is added")
{
    auto count = [](query0 query) { return std::distance(query.begin(), query.end()); };

    system_arguments<type_list<query0>> arguments;
    CHECK_EQ(arguments.invoke(storage, count), 0u);

    testing::scene<"entity added 0 1">::setup(scene_backend{storage.schema, storage.entities, storage.catalog});
    CHECK_EQ(arguments.invoke(storage, count), 1u);
}

TEST_CASE_FIXTURE(distinct_queries_fixture, "system_arguments::invoke: supplies distinct queries in declared order")
{
    system_arguments<type_list<query1, query0>> arguments;
    arguments.invoke(storage, [](query1 first_query, query0 second_query) {
        CHECK_EQ(std::distance(first_query.begin(), first_query.end()), 2u);
        CHECK_EQ(std::distance(second_query.begin(), second_query.end()), 1u);
    });
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: records changes in the provided accumulator without applying them")
{
    change_accumulator accumulator{storage.schema};
    system_arguments<type_list<changes>> arguments;
    arguments.invoke(storage, accumulator, [](changes change) { change.set_env<component1>(42); });

    REQUIRE_EQ(accumulator.size(), 1u);
    CHECK(std::holds_alternative<set_change>(*accumulator.begin()));
    CHECK_FALSE(storage.envs.has<component1>());
}

TEST_CASE_FIXTURE(scene_store<testing::scene<"component 1\nentity initial 0">>, "system_arguments::invoke: injects mixed argument kinds in declared order")
{
    storage.envs.set<component0>(42);

    change_accumulator accumulator{storage.schema};
    system_arguments<type_list<query0, changes, environment>> arguments;

    const auto result = arguments.invoke(storage, accumulator, [](query0 query, changes change, environment env) {
        change.set_env<component1>(env.get<component0>().value);
        return std::distance(query.begin(), query.end()) + env.get<component0>().value;
    });

    CHECK_EQ(result, 43u);
    CHECK_EQ(accumulator.size(), 1u);
}

TEST_CASE_FIXTURE(fixture, "system_arguments::invoke: preserves move-only callable state between invocations")
{
    system_arguments<type_list<optional_environment>> arguments;
    auto callable = [state = std::make_unique<int>(0)](optional_environment) mutable { return ++*state; };

    CHECK_EQ(arguments.invoke(storage, callable), 1);
    CHECK_EQ(arguments.invoke(storage, callable), 2);
}

TEST_CASE_FIXTURE(distinct_queries_fixture, "system_arguments::invoke: supplies a prefix before interleaved queries and changes")
{
    change_accumulator accumulator{storage.schema};
    auto system = [](entity e, component0& value, query1 first, changes change, query0 second) {
        CHECK_FALSE(first.row(e).has_value());
        CHECK(second.row(e).has_value());
        change.set_env<component1>(++value.value);
    };
    system_arguments_for<decltype(system), entity, component0&> arguments;
    component0 value{41};

    arguments.invoke(storage, accumulator, system, entities.first, value);

    CHECK_EQ(value.value, 42u);
    CHECK_EQ(accumulator.size(), 1u);
}

}} // namespace ant::detail
