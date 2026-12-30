#include <ant/detail/changeset/lifecycle_registry.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/batch.hpp>
#include <ant/changeset.hpp>
#include <ant/detail/store/entity_location.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

struct fixture : scene_store<testing::scene<"component 1\nentity target 0">>
{
    lifecycle_registry _registry{storage.schema.component_range()};
    batch _changes{storage.schema};
    const entity_location location{storage.entities.locate(entities.target)};
};

TEST_CASE_FIXTURE(fixture, "lifecycle_registry::invoke_attach: invokes callbacks in registration order")
{
    vector<int> calls;

    _registry.on_attach<testing::component<0>>(basic_binding<entity, testing::component<0>&>(storage, [&calls](entity, testing::component<0>& value) {
        calls.push_back(0);
        value.value = 42;
    }));
    _registry.on_attach<testing::component<0>>(basic_binding<entity, testing::component<0>&>(storage, [&calls](entity, testing::component<0>& value) {
        calls.push_back(1);
        CHECK_EQ(value.value, 42u);
    }));

    _registry.invoke_attach<testing::component<0>>(_changes, entities.target, storage.catalog.at(location.table), location.row);

    CHECK_EQ(calls, vector<int>{0, 1});
}

TEST_CASE_FIXTURE(fixture, "lifecycle_registry: keeps attach and detach callbacks separate")
{
    int attaches = 0;
    int detaches = 0;

    _registry.on_attach<testing::component<0>>(basic_binding<entity, testing::component<0>&>(storage, [&attaches](entity, testing::component<0>&) { ++attaches; }));
    _registry.on_detach<testing::component<0>>(basic_binding<entity, const testing::component<0>&>(storage, [&detaches](entity, const testing::component<0>&) { ++detaches; }));

    table& target_table = storage.catalog.at(location.table);
    _registry.invoke_attach<testing::component<0>>(_changes, entities.target, target_table, location.row);
    _registry.invoke_detach<testing::component<0>>(_changes, entities.target, target_table, location.row);

    CHECK_EQ(attaches, 1);
    CHECK_EQ(detaches, 1);
}

TEST_CASE_FIXTURE(fixture, "lifecycle_registry: checks the required environment at each event")
{
    int calls = 0;
    _registry.on_attach<testing::component<0>>(basic_binding<entity, testing::component<0>&>(storage, [&calls](entity, testing::component<0>&, env_of<const testing::component<1>>) {
        ++calls;
    }));

    table& target_table = storage.catalog.at(location.table);
    _registry.invoke_attach<testing::component<0>>(_changes, entities.target, target_table, location.row);
    CHECK_EQ(calls, 0);

    storage.envs.set<testing::component<1>>();
    _registry.invoke_attach<testing::component<0>>(_changes, entities.target, target_table, location.row);
    CHECK_EQ(calls, 1);
}

TEST_CASE_FIXTURE(fixture, "lifecycle_registry: injects binding arguments")
{
    entity created{};
    _registry.on_detach<testing::component<0>>(basic_binding<entity, const testing::component<0>&>(
        storage,
        [&](entity actual, const testing::component<0>& value, changeset_of<create> changes) {
            CHECK_EQ(actual, entities.target);
            CHECK_EQ(value.value, 0u);
            created = changes.create();
        }));

    _registry.invoke_detach<testing::component<0>>(_changes, entities.target, storage.catalog.at(location.table), location.row);

    CHECK_NE(created, entities.target);
    CHECK(storage.entities.contains(created));
}

}} // namespace ant::detail
