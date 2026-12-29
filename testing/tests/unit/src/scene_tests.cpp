#include <ant.testing/scene.hpp>
#include <doctest/doctest.h>

#include <cstddef>
#include <span>
#include <type_traits>

#include <ant.testing/component.hpp>
#include <ant/entity.hpp>

namespace ant::testing { namespace {

using sample = scene<R"(
    component 8
    relation adoption one:guardian many:dependent
    entity first
    entity second 3=42
    link adoption second first
)">;

struct recording_backend
{
    auto begin(std::size_t count) -> void;

    template<typename Component>
    auto attach(std::size_t owner, std::size_t value) -> void;

    template<typename Relation>
    auto link(std::size_t first, std::size_t second) -> void;

    auto build(std::span<entity> handles) -> void;

    std::size_t step{};
};

auto recording_backend::begin(std::size_t count) -> void
{
    CHECK_EQ(step++, 0);
    CHECK_EQ(count, 2);
}

template<typename Component>
auto recording_backend::attach(std::size_t owner, std::size_t value) -> void
{
    static_assert(std::is_same_v<Component, component<3>>);
    CHECK_EQ(step++, 1);
    CHECK_EQ(owner, 1);
    CHECK_EQ(value, 42);
}

template<typename Relation>
auto recording_backend::link(std::size_t first, std::size_t second) -> void
{
    static_assert(std::is_same_v<Relation, sample::relation<"adoption">>);
    static_assert(std::is_same_v<typename Relation::first_role, sample::role<"guardian">>);
    static_assert(std::is_same_v<typename Relation::second_role, sample::role<"dependent">>);
    CHECK_EQ(step++, 2);
    CHECK_EQ(first, 1);
    CHECK_EQ(second, 0);
}

auto recording_backend::build(std::span<entity> handles) -> void
{
    CHECK_EQ(step++, 3);
    REQUIRE_EQ(handles.size(), 2);
    handles[0] = entity{91};
    handles[1] = entity{27};
}

TEST_CASE("scene: setup returns the backend's handles in declaration order")
{
    recording_backend backend;
    auto entities = sample::setup(backend);
    static_assert(std::is_same_v<decltype(entities), sample::entities>);
    CHECK_EQ(backend.step, 4);
    CHECK_EQ(entities.first, entity{91});
    CHECK_EQ(entities.second, entity{27});
}

TEST_CASE("scene: setup generates a sparse schema once per component and relation")
{
    using description = scene<R"(
        relation family one:parent many:child
        entity root 7=42
        entity left 7
        entity right 2
        link family root left
        link family root right
    )">;
    const auto types = description::make_schema();
    CHECK_EQ(types.component_count(), 4);
    CHECK_EQ(types.relation_count(), 1);
    CHECK_FALSE(types.is_defined<component<0>>());
    CHECK(types.is_defined<component<2>>());
    CHECK(types.is_defined<description::relation<"family">>());
    CHECK(types.is_defined<component<7>>());
}

TEST_CASE("scene: setup can reserve types needed only by the action")
{
    using description = scene<R"(
        component 1 2
        relation family one:parent many:child
        entity a 1
    )">;
    const auto types = description::make_schema();
    CHECK_EQ(types.component_count(), 4);
    CHECK(types.is_defined<description::relation<"family">>());
    CHECK(types.is_defined<component<2>>());
}

TEST_CASE("scene: componentless entities need no schema declarations")
{
    using description = scene<"entity a">;
    const auto types = description::make_schema();
    CHECK(types.component_empty());
    CHECK(types.relation_empty());
}

TEST_CASE("scene: declared relations generate named types even without links")
{
    using description = scene<R"(
        relation family one:parent many:child
        relation adoption one:parent many:child
        entity a
        entity b
        link family a b
    )">;
    const auto types = description::make_schema();
    using Family = description::relation<"family">;
    using Adoption = description::relation<"adoption">;
    static_assert(!std::is_same_v<Family, Adoption>);
    CHECK(types.is_defined<Family>());
    CHECK(types.is_defined<Adoption>());
    CHECK_EQ(types.relation_count(), 2);
}

}} // namespace ant::testing
