#include "testing/scene_backend.hpp"
#include <doctest/doctest.h>

#include <algorithm>
#include <array>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/schema.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using testing::component;
using testing::scene;
using testing::scene_error;
using testing::scene_text;

struct fixture
{
    schema types{schema::builder().define<component<1>>().define<component<0>>().build()};
    entity_registry registry;
    catalog tables{types};
};

TEST_CASE("scene_backend: a sparse component retains its value alongside memberships")
{
    using description = scene<R"(
        relation family one:parent many:child
        entity root 7=42
        entity left 7
        entity right 2
        link family root left
        link family root right
    )">;
    auto [storage, entities] = scene_store<description>{};
    const auto loc = storage.entities.locate(entities.root);
    CHECK_EQ(storage.catalog.at(loc.table).at<component<7>>(loc.row).value, 42);
}

TEST_CASE("scene_backend: reserved types do not create extra entities")
{
    using description = scene<R"(
        component 1 2
        relation family one:parent many:child
        entity a 1
    )">;
    auto [storage, entities] = scene_store<description>{};
    CHECK_EQ(storage.entities.size(), 1);
    const auto loc = storage.entities.locate(entities.a);
    CHECK_EQ(loc.table, storage.catalog.index_of(component_bitset_of<component<1>>()));
}

TEST_CASE("scene_backend: a componentless entity has no table")
{
    using description = scene<"entity a">;
    auto [storage, entities] = scene_store<description>{};
    CHECK(storage.entities.contains(entities.a));
    CHECK(storage.catalog.empty());
}

TEST_CASE_FIXTURE(fixture, "scene: indexed values and defaults follow their component types")
{
    const auto [a, b] = scene<"entity a 0=42 1\nentity b">::setup(scene_backend{types, registry, tables});
    const auto loc = registry.locate(a);
    const auto& table = tables.at(loc.table);
    CHECK_EQ(table.at<component<0>>(loc.row).value, 42);
    CHECK_EQ(table.at<component<1>>(loc.row).value, 1);
    CHECK(registry.contains(b));
    CHECK_EQ(registry.locate(b).table, entity_location::invalid.table);
}

TEST_CASE("scene: links construct both memberships alongside indexed components")
{
    using description = scene<R"(
        relation family one:parent many:child
        entity root 1=9
        entity left
        entity right
        link family root left
        link family root right
    )">;
    auto [storage, entities] = scene_store<description>{};
    using family = description::relation<"family">;
    using children = relation_member<family, family::first_role>;
    using owner = relation_member<family, family::second_role>;
    const auto loc = storage.entities.locate(entities.root);
    const auto& table = storage.catalog.at(loc.table);
    CHECK_EQ(table.at<component<1>>(loc.row).value, 9);
    CHECK(std::ranges::equal(table.at<children>(loc.row).related, std::array{entities.left, entities.right}));
    for (auto e : {entities.left, entities.right})
    {
        const auto pos = storage.entities.locate(e);
        CHECK_EQ(storage.catalog.at(pos.table).at<owner>(pos.row).related, entities.root);
    }
}

TEST_CASE("scene: relation names select independent memberships on the same entity")
{
    using description = scene<R"(
        relation family one:parent many:child
        relation pairing one:parent one:child
        entity a
        entity b
        entity c
        link pairing a b
        link family c a
    )">;
    auto [storage, entities] = scene_store<description>{};
    using family = description::relation<"family">;
    using pairing = description::relation<"pairing">;
    const auto loc = storage.entities.locate(entities.a);
    const auto& table = storage.catalog.at(loc.table);
    using partner = relation_member<pairing, pairing::first_role>;
    using owner = relation_member<family, family::second_role>;
    CHECK_EQ(table.at<partner>(loc.row).related, entities.b);
    CHECK_EQ(table.at<owner>(loc.row).related, entities.c);
}

TEST_CASE_FIXTURE(fixture, "scene: a missing component fails before any entity is allocated")
{
    scene_backend storage{types, registry, tables};
    CHECK_THROWS_AS(scene<"entity a 0 2">::setup(storage), scene_error);
    CHECK(registry.empty());
    const auto entities = scene<"entity b">::setup(storage);
    CHECK_EQ(registry.locate(entities.b).table, entity_location::invalid.table);
}

TEST_CASE_FIXTURE(fixture, "scene: a missing relation fails before any entity is allocated")
{
    using description = scene<R"(
        relation adoption one:guardian many:dependent
        entity a
        entity b
        link adoption a b
    )">;
    CHECK_THROWS_AS(description::setup(scene_backend{types, registry, tables}), scene_error);
    CHECK(registry.empty());
}

TEST_CASE("scene: conflicting single memberships fail before entity creation")
{
    using description = scene<R"(
        relation family one:parent many:child
        entity a
        entity b
        entity c
        link family a c
        link family b c
    )">;
    auto types = description::make_schema();
    entity_registry registry;
    catalog tables{types};
    CHECK_THROWS_AS(description::setup(scene_backend{types, registry, tables}), scene_error);
    CHECK(registry.empty());
}

TEST_CASE("scene_backend: a link targets the named relation when roles are shared")
{
    using description = scene<R"(
        relation family one:parent many:child
        relation adoption one:parent many:child
        entity a
        entity b
        link family a b
    )">;
    auto [storage, entities] = scene_store<description>{};
    using Family = description::relation<"family">;
    using member = relation_member<Family, Family::second_role>;
    const auto loc = storage.entities.locate(entities.b);
    CHECK_EQ(storage.catalog.at(loc.table).at<member>(loc.row).related, entities.a);
}

TEST_CASE("scene: a many-to-one declaration collects the first role on the second endpoint")
{
    using description = scene<R"(
        relation employment many:worker one:company
        entity alice
        entity bob
        entity company
        link employment alice company
        link employment bob company
    )">;
    auto [storage, entities] = scene_store<description>{};

    using employment = description::relation<"employment">;
    using workers = relation_member<employment, employment::second_role>;
    using employer = relation_member<employment, employment::first_role>;
    const auto company = storage.entities.locate(entities.company);
    CHECK(std::ranges::equal(storage.catalog.at(company.table).at<workers>(company.row).related, std::array{entities.alice, entities.bob}));
    const auto alice = storage.entities.locate(entities.alice);
    CHECK_EQ(storage.catalog.at(alice.table).at<employer>(alice.row).related, entities.company);
}

TEST_CASE("scene: many-to-many declarations collect partners at both ends")
{
    constexpr scene_text declaration{"relation enrollment many:student many:course\n"};
    using enrollment = scene<declaration>::relation<"enrollment">;
    using courses = relation_member<enrollment, enrollment::first_role>;
    using students = relation_member<enrollment, enrollment::second_role>;
    using description = scene<declaration + scene_text{R"(
        entity alice
        entity bob
        entity math
        entity art
        link enrollment alice math
        link enrollment alice art
        link enrollment bob math
    )"}>;
    auto [storage, entities] = scene_store<description>{};
    const auto alice = storage.entities.locate(entities.alice);
    const auto math = storage.entities.locate(entities.math);
    CHECK(std::ranges::equal(storage.catalog.at(alice.table).at<courses>(alice.row).related, std::array{entities.math, entities.art}));
    CHECK(std::ranges::equal(storage.catalog.at(math.table).at<students>(math.row).related, std::array{entities.alice, entities.bob}));
}

}} // namespace ant::detail
