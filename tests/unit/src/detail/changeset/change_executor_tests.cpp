#include <ant/detail/changeset/change_executor.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <span>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/batch.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/changeset/change_coalescer.hpp>
#include <ant/detail/changeset/coalesced_change.hpp>
#include <ant/detail/changeset/lifecycle_registry.hpp>
#include <ant/detail/relation/relation_member.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/detail/store/env_registry.hpp>
#include <ant/detail/store/store.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

template<testing::scene_text Text>
struct fixture : scene_store<testing::scene<Text>>
{
    auto emplace_destroy(entity e) -> void;

    template<std::size_t... I, typename... V>
    auto emplace_attach(entity e, V... values) -> void;

    template<std::size_t... I>
    auto emplace_detach(entity e) -> void;

    template<std::size_t... I, typename... V>
    auto emplace_set(V... values) -> void;

    template<std::size_t... I>
    auto emplace_unset() -> void;

    auto execute() -> void;

    template<std::size_t I>
    auto check_component(entity_location loc, std::size_t val) -> void;

    template<std::size_t... I, typename... V>
    auto check_entity(entity e, V... values) -> void;

    schema& _schema{this->storage.schema};
    entity_registry& _entity_registry{this->storage.entities};
    catalog& _catalog{this->storage.catalog};
    env_registry& _env_registry{this->storage.envs};
    change_accumulator _accumulator{_schema};
    batch _lifecycle_batch{_schema};
    change_coalescer _coalescer{_schema, _entity_registry, _catalog};
    lifecycle_registry _lifecycle_registry{this->storage.schema.component_range()};
    change_executor _executor{this->storage, _lifecycle_registry};
};

template<testing::scene_text Text>
auto fixture<Text>::emplace_destroy(entity e) -> void
{
    _accumulator.emplace_destroy(e);
}

template<testing::scene_text Text>
template<std::size_t... I, typename... V>
auto fixture<Text>::emplace_attach(entity e, V... values) -> void
{
    static_assert(sizeof...(I) == sizeof...(V), "number of components must match number of values");
    (_accumulator.emplace_attach<testing::component<I>>(e, values), ...);
}

template<testing::scene_text Text>
template<std::size_t... I>
auto fixture<Text>::emplace_detach(entity e) -> void
{
    (_accumulator.emplace_detach<testing::component<I>>(e), ...);
}

template<testing::scene_text Text>
template<std::size_t... I, typename... V>
auto fixture<Text>::emplace_set(V... values) -> void
{
    static_assert(sizeof...(I) == sizeof...(V), "number of components must match number of values");
    (_accumulator.emplace_set<testing::component<I>>(values), ...);
}

template<testing::scene_text Text>
template<std::size_t... I>
auto fixture<Text>::emplace_unset() -> void
{
    (_accumulator.emplace_unset<testing::component<I>>(), ...);
}

template<testing::scene_text Text>
auto fixture<Text>::execute() -> void
{
    _coalescer.consume(_accumulator);
    coalesced_changes changes = _coalescer.coalesce();
    _executor.execute(changes, _lifecycle_batch);
}

template<testing::scene_text Text>
template<std::size_t I>
auto fixture<Text>::check_component(entity_location loc, std::size_t val) -> void
{
    const table& t = _catalog.at(loc.table);
    const std::size_t col = t.column_of(component_indexer::get<testing::component<I>>());

    CHECK_EQ(t.at<testing::component<I>>(loc.row, col).value, val);
}

template<testing::scene_text Text>
template<std::size_t... I, typename... V>
auto fixture<Text>::check_entity(entity e, V... values) -> void
{
    static_assert(sizeof...(I) == sizeof...(V), "number of components must match number of values");

    const entity_location loc = _entity_registry.locate(e);

    CHECK_EQ(loc.table, _catalog.index_of(component_bitset_of<testing::component<I>...>()));

    REQUIRE_NE(loc.table, entity_location::invalid.table);
    REQUIRE_NE(loc.row, entity_location::invalid.row);

    const table& t = _catalog.at(loc.table);

    REQUIRE(t.contains(e));
    REQUIRE_EQ(t.entity_at(loc.row), e);

    (check_component<I>(loc, static_cast<std::size_t>(values)), ...);
}

constexpr testing::scene_text relations{R"(
    relation parenthood one:parent many:child
    relation mentorship one:mentor many:mentee
)"};

using definitions = testing::scene<relations>;
using parenthood = definitions::relation<"parenthood">;
using mentorship = definitions::relation<"mentorship">;
using parent = definitions::role<"parent">;
using child = definitions::role<"child">;
using mentee = definitions::role<"mentee">;

using mentee_member = relation_member<mentorship, mentee>;
using child_member = relation_member<parenthood, child>;
using parent_member = relation_member<parenthood, parent>;

template<testing::scene_text Text>
struct relation_fixture : scene_store<testing::scene<relations + Text>>
{
    template<typename Member>
    auto related(entity owner) const -> const auto&;

    using scene_store<testing::scene<relations + Text>>::storage;
    change_accumulator accumulator{storage.schema};
    batch lifecycle_batch{storage.schema};
    lifecycle_registry lifecycle{storage.schema.component_range()};
    change_executor executor{storage, lifecycle};
    coalesced_changes changes;
};

template<testing::scene_text Text>
template<typename Member>
auto relation_fixture<Text>::related(entity owner) const -> const auto&
{
    const auto location = storage.entities.locate(owner);
    return storage.catalog.at(location.table).template at<Member>(location.row).related;
}

auto replace_parent(table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes) -> void
{
    REQUIRE_EQ(inserts.size(), 1);
    CHECK(removes.empty());
    target.at<child_member>(row).related = inserts.front();
}

auto replace_children(table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes) -> void
{
    auto& children = target.at<parent_member>(row).related;
    std::erase_if(children, [&](entity e) { return std::ranges::contains(removes, e); });
    children.insert(children.end(), inserts.begin(), inserts.end());
}

struct single_component_scenario_fixture : fixture<R"(
    component 1
    entity first 0=10
    entity survivor 0=20
    entity last 0=30
)">
{
    const std::size_t source{_entity_registry.locate(entities.first).table};
};

struct attachment_scenario_fixture : single_component_scenario_fixture
{
    attachment_scenario_fixture();

    int attaches{0};
};

struct detachment_scenario_fixture : fixture<R"(
    entity first 0=10 1=11
    entity survivor 0=20 1=21
    entity last 0=30 1=31
)">
{
    detachment_scenario_fixture();

    const std::size_t source{_entity_registry.locate(entities.first).table};
    int first_detaches{0};
    int last_detaches{0};
};

struct single_component_conflict_scenario_fixture : fixture<R"(
    component 1
    entity target 0=10
    entity survivor 0=20
)">
{
    single_component_conflict_scenario_fixture();

    const std::size_t source{_entity_registry.locate(entities.target).table};
    int attaches{0};
    int detaches{0};
};

struct two_component_conflict_scenario_fixture : fixture<R"(
    entity target 0=10 1=11
    entity survivor 0=20 1=21
)">
{
    two_component_conflict_scenario_fixture();

    const std::size_t source{_entity_registry.locate(entities.target).table};
    int attaches{0};
    int detaches{0};
};

struct swap_scenario_fixture : fixture<R"(
    component 1
    entity target 0=10
    entity survivor 0=20
)">
{
    swap_scenario_fixture();

    const entity_location vacated{_entity_registry.locate(entities.target)};
};

attachment_scenario_fixture::attachment_scenario_fixture()
{
    _lifecycle_registry.on_attach<testing::component<1>>(basic_binding<entity, testing::component<1>&>(
        storage,
        [this](entity actual, testing::component<1>& value) {
            ++attaches;
            CHECK_EQ(actual, entities.last);
            CHECK_EQ(value.value, 40);
            check_entity<0, 1>(actual, 30, 40);
        }));
}

detachment_scenario_fixture::detachment_scenario_fixture()
{
    _lifecycle_registry.on_detach<testing::component<0>>(basic_binding<entity, const testing::component<0>&>(
        storage,
        [this](entity actual, const testing::component<0>& value) {
            REQUIRE((actual == entities.first || actual == entities.last));
            if (actual == entities.first)
            {
                ++first_detaches;
                CHECK_EQ(value.value, 10);
            }
            else
            {
                ++last_detaches;
                CHECK_EQ(value.value, 30);
            }
        }));
}

single_component_conflict_scenario_fixture::single_component_conflict_scenario_fixture()
{
    _lifecycle_registry.on_attach<testing::component<1>>(basic_binding<entity, testing::component<1>&>(
        storage,
        [this](entity, testing::component<1>&) { ++attaches; }));
    _lifecycle_registry.on_detach<testing::component<0>>(basic_binding<entity, const testing::component<0>&>(
        storage,
        [this](entity actual, const testing::component<0>& value) {
            ++detaches;
            CHECK_EQ(actual, entities.target);
            CHECK_EQ(value.value, 10);
        }));
}

two_component_conflict_scenario_fixture::two_component_conflict_scenario_fixture()
{
    _lifecycle_registry.on_attach<testing::component<0>>(basic_binding<entity, testing::component<0>&>(
        storage,
        [this](entity, testing::component<0>&) { ++attaches; }));
    _lifecycle_registry.on_detach<testing::component<0>>(basic_binding<entity, const testing::component<0>&>(
        storage,
        [this](entity actual, const testing::component<0>& value) {
            ++detaches;
            CHECK_EQ(actual, entities.target);
            CHECK_EQ(value.value, 10);
        }));
}

swap_scenario_fixture::swap_scenario_fixture()
{
    const entity_location previous = _entity_registry.locate(entities.survivor);
    REQUIRE_EQ(previous.table, vacated.table);
    REQUIRE_NE(previous.row, vacated.row);
}

using single_replacement_fixture = relation_fixture<R"(
    entity a
    entity b
    entity first
    entity untouched
    entity last

    link parenthood a first
    link parenthood a untouched
    link parenthood b last
)">;

TEST_CASE_FIXTURE(single_replacement_fixture, "change_executor::execute: single replacements target each owner independently")
{
    const auto& [a, b, first, untouched, last] = entities;
    changes.relation_one_end_changes.push_back({component_indexer::get<child_member>(), last, a, replace_parent});
    changes.relation_one_end_changes.push_back({component_indexer::get<child_member>(), first, b, replace_parent});
    REQUIRE_FALSE(changes.empty());

    executor.execute(changes, lifecycle_batch);

    CHECK_EQ(related<child_member>(first), b);
    CHECK_EQ(related<child_member>(untouched), a);
    CHECK_EQ(related<child_member>(last), a);
    CHECK(changes.empty());
}

using collection_replacement_fixture = relation_fixture<R"(
    entity a
    entity b
    entity c
    entity d
    entity e
    entity owner

    link parenthood owner a
    link parenthood owner b
    link parenthood owner c
)">;

TEST_CASE_FIXTURE(collection_replacement_fixture, "change_executor::execute: collection replacements forward all inserts and removals")
{
    const auto& [a, b, c, d, e, owner] = entities;
    changes.relation_many_end_changes.push_back({component_indexer::get<parent_member>(), owner, {d, e}, {a, c}, replace_children});
    REQUIRE_FALSE(changes.empty());

    executor.execute(changes, lifecycle_batch);

    CHECK(std::ranges::is_permutation(related<parent_member>(owner), std::array{b, d, e}));
    CHECK(changes.empty());
}

using reparenting_fixture = relation_fixture<R"(
    entity from
    entity to
    entity moving
    entity staying
    entity sibling

    link parenthood from moving
    link parenthood from staying
    link parenthood to sibling
)">;

TEST_CASE_FIXTURE(reparenting_fixture, "change_executor::execute: reparenting updates both collections and the single membership")
{
    const auto& [from, to, moving, staying, sibling] = entities;
    changes.relation_one_end_changes.push_back({component_indexer::get<child_member>(), moving, to, replace_parent});
    changes.relation_many_end_changes.push_back({component_indexer::get<parent_member>(), from, {}, {moving}, replace_children});
    changes.relation_many_end_changes.push_back({component_indexer::get<parent_member>(), to, {moving}, {}, replace_children});

    executor.execute(changes, lifecycle_batch);

    CHECK_EQ(related<child_member>(moving), to);
    CHECK(std::ranges::equal(related<parent_member>(from), std::array{staying}));
    CHECK(std::ranges::is_permutation(related<parent_member>(to), std::array{sibling, moving}));
}

using single_swap_fixture = relation_fixture<R"(
    component 0
    entity a
    entity b
    entity removed
    entity owner

    link parenthood a removed
    link parenthood a owner
)">;

TEST_CASE_FIXTURE(single_swap_fixture, "change_executor::execute: replacement survives swap-back destruction and an archetype change")
{
    const auto& [a, b, removed, owner] = entities;
    accumulator.emplace_attach<testing::component<0>>(owner);
    change_coalescer coalescer{storage.schema, storage.entities, storage.catalog};
    coalescer.consume(accumulator);
    changes = coalescer.coalesce();
    changes.destroy_entities.push_back({.entity = removed, .logical_detach_components = component_bitset_of<child_member>()});
    changes.relation_one_end_changes.push_back({component_indexer::get<child_member>(), owner, b, replace_parent});

    executor.execute(changes, lifecycle_batch);

    CHECK_FALSE(storage.entities.contains(removed));
    CHECK(storage.catalog.at(storage.entities.locate(owner).table).components().test(component_indexer::get<testing::component<0>>()));
    CHECK_EQ(related<child_member>(owner), b);
}

using collection_swap_fixture = relation_fixture<R"(
    component 0
    entity a
    entity b
    entity c
    entity removed
    entity owner

    link parenthood removed a
    link parenthood owner b
    link parenthood owner c
)">;

TEST_CASE_FIXTURE(collection_swap_fixture, "change_executor::execute: collection update survives swap-back destruction and an archetype change")
{
    const auto& [a, b, c, removed, owner] = entities;
    const auto before = storage.entities.locate(owner);
    REQUIRE_NE(before.row, storage.entities.locate(removed).row);

    accumulator.emplace_attach<testing::component<0>>(owner);
    change_coalescer coalescer{storage.schema, storage.entities, storage.catalog};
    coalescer.consume(accumulator);
    changes = coalescer.coalesce();
    changes.destroy_entities.push_back({.entity = removed, .logical_detach_components = component_bitset_of<parent_member>()});
    changes.relation_many_end_changes.push_back({component_indexer::get<parent_member>(), owner, {a}, {b}, replace_children});

    executor.execute(changes, lifecycle_batch);

    CHECK_FALSE(storage.entities.contains(removed));
    CHECK_NE(storage.entities.locate(owner).table, before.table);
    CHECK(std::ranges::is_permutation(related<parent_member>(owner), std::array{a, c}));
}

TEST_CASE("change_executor::execute: large many-to-many removals and reinsertion update both ends across rounds")
{
    constexpr testing::scene_text text{"relation enrollment many:student many:course\nentity alice\nentity bob"};
    using enrollment = testing::scene<text>::relation<"enrollment">;
    using student = enrollment::first_role;
    using course = enrollment::second_role;
    using student_member = relation_member<enrollment, student>;
    using course_member = relation_member<enrollment, course>;
    relation_fixture<text> ctx;
    change_coalescer coalescer{ctx.storage.schema, ctx.storage.entities, ctx.storage.catalog};
    const auto execute = [&] {
        coalescer.consume(ctx.accumulator);
        auto changes = coalescer.coalesce();
        ctx.executor.execute(changes, ctx.lifecycle_batch);
    };
    const auto [alice, bob] = ctx.entities;

    std::array<entity, 128> courses;
    for (auto& c : courses)
    {
        c = ctx.storage.entities.create();
        ctx.accumulator.emplace_link<enrollment, student, course>(alice, c);
        ctx.accumulator.emplace_link<enrollment, student, course>(bob, c);
    }
    execute();

    const auto removed = std::span{courses}.first<64>();
    for (entity c : removed)
    {
        ctx.accumulator.emplace_unlink<enrollment, student, course>(alice, c);
    }
    execute();
    CHECK(std::ranges::is_permutation(ctx.related<student_member>(alice), std::span{courses}.last<64>()));
    for (entity c : removed)
    {
        CHECK(std::ranges::equal(ctx.related<course_member>(c), std::array{bob}));
        ctx.accumulator.emplace_link<enrollment, student, course>(alice, c);
    }

    execute();
    CHECK(std::ranges::is_permutation(ctx.related<student_member>(alice), courses));
    for (entity c : courses)
    {
        CHECK(std::ranges::is_permutation(ctx.related<course_member>(c), std::array{alice, bob}));
    }
}

using distinct_relations_fixture = relation_fixture<R"(
    entity original
    entity new_parent
    entity new_mentor
    entity owner

    link parenthood original owner
    link mentorship original owner
)">;

TEST_CASE_FIXTURE(distinct_relations_fixture, "change_executor::execute: distinct relationships on one owner use their own callbacks")
{
    const auto& [original, new_parent, new_mentor, owner] = entities;
    changes.relation_one_end_changes.push_back({component_indexer::get<child_member>(), owner, new_parent, replace_parent});
    changes.relation_one_end_changes.push_back({component_indexer::get<mentee_member>(), owner, new_mentor, storage.schema.meta_of<mentorship>().second.vtable.replace});

    executor.execute(changes, lifecycle_batch);

    CHECK_EQ(related<child_member>(owner), new_parent);
    CHECK_EQ(related<mentee_member>(owner), new_mentor);
}

using partner_destruction_fixture = relation_fixture<R"(
    entity owner
    entity removed
    entity staying

    link parenthood owner removed
    link parenthood owner staying
)">;

TEST_CASE_FIXTURE(partner_destruction_fixture, "change_executor::execute: collection removal applies when the partner is destroyed")
{
    const auto& [owner, removed, staying] = entities;

    changes.destroy_entities.push_back({.entity = removed, .logical_detach_components = component_bitset_of<child_member>()});
    changes.relation_many_end_changes.push_back({component_indexer::get<parent_member>(), owner, {}, {removed}, replace_children});

    executor.execute(changes, lifecycle_batch);

    CHECK_FALSE(storage.entities.contains(removed));
    CHECK(std::ranges::equal(related<parent_member>(owner), std::array{staying}));
    CHECK_EQ(related<child_member>(staying), owner);
}

TEST_CASE_FIXTURE(fixture<"entity e0 0=42">, "change_executor::execute: destroy entities erase entity from catalog")
{
    const entity_location prev_loc = _entity_registry.locate(entities.e0);

    emplace_destroy(entities.e0);

    execute();

    CHECK_FALSE(_entity_registry.contains(entities.e0));
    CHECK_FALSE(_catalog.at(prev_loc.table).contains(entities.e0));
}

TEST_CASE_FIXTURE(fixture<"entity e0">, "change_executor::execute: destroy entities without components")
{
    emplace_destroy(entities.e0);

    execute();

    CHECK_FALSE(_entity_registry.contains(entities.e0));
}

TEST_CASE_FIXTURE(swap_scenario_fixture, "change_executor::execute: destruction relocates the swapped entity")
{
    emplace_destroy(entities.target);
    execute();

    CHECK_FALSE(_entity_registry.contains(entities.target));
    REQUIRE_EQ(_entity_registry.locate(entities.survivor), vacated);
    CHECK_EQ(_catalog.at(vacated.table).row_of(entities.survivor), vacated.row);
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched destruction relocates the survivor using the current row")
{
    const entity_location vacated = _entity_registry.locate(entities.first);

    // Destroying the first entity moves the last one into its row before its own destruction.
    emplace_destroy(entities.first);
    emplace_destroy(entities.last);
    execute();

    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_entity_registry.contains(entities.last));
    REQUIRE(_entity_registry.contains(entities.survivor));
    CHECK_EQ(_catalog.at(vacated.table).row_of(entities.survivor), vacated.row);
    REQUIRE_EQ(_entity_registry.locate(entities.survivor), vacated);
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(swap_scenario_fixture, "change_executor::execute: archetype migration relocates the swapped entity")
{
    emplace_attach<1>(entities.target, 30);
    execute();

    REQUIRE_EQ(_entity_registry.locate(entities.survivor), vacated);
    CHECK_EQ(_catalog.at(vacated.table).row_of(entities.survivor), vacated.row);
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.target, 10, 30);
}

TEST_CASE_FIXTURE(fixture<"component 0 1\nentity e0">, "change_executor::execute: attach insert new entity")
{
    emplace_attach<0, 1>(entities.e0, 42, 24);

    execute();

    check_entity<0, 1>(entities.e0, 42, 24);
}

TEST_CASE_FIXTURE(fixture<"component 1\nentity e0 0=42">, "change_executor::execute: attach move existing entity")
{
    emplace_attach<1>(entities.e0, 24);

    execute();

    check_entity<0, 1>(entities.e0, 42, 24);
}

TEST_CASE_FIXTURE(two_component_conflict_scenario_fixture, "change_executor::execute: replacing a component in place preserves the row without callbacks")
{
    const auto location = _entity_registry.locate(entities.target);
    emplace_attach<0>(entities.target, 42);

    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 0);
    CHECK_EQ(_entity_registry.locate(entities.target), location);
    check_entity<0, 1>(entities.target, 42, 11);
    check_entity<0, 1>(entities.survivor, 20, 21);
}

TEST_CASE_FIXTURE(swap_scenario_fixture, "change_executor::execute: default replacement during migration preserves the swapped entity")
{
    _accumulator.emplace_attach<testing::component<0>>(entities.target);
    emplace_attach<1>(entities.target, 24);

    execute();

    check_entity<0, 1>(entities.target, 0, 24);
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(fixture<"component 0\nentity target">, "change_executor::execute: detaching an absent component leaves a componentless entity without a row")
{
    emplace_detach<0>(entities.target);

    execute();

    REQUIRE(_entity_registry.contains(entities.target));
    CHECK_EQ(_entity_registry.locate(entities.target), entity_location::invalid);
    CHECK(_catalog.empty());
}

TEST_CASE_FIXTURE(fixture<"entity e0 0=42">, "change_executor::execute: detaching the last component leaves the same entity available for attachment")
{
    emplace_detach<0>(entities.e0);
    execute();

    REQUIRE(_entity_registry.contains(entities.e0));
    REQUIRE_EQ(_entity_registry.locate(entities.e0), entity_location::invalid);

    emplace_attach<0>(entities.e0, 24);
    execute();

    check_entity<0>(entities.e0, 24);
}

TEST_CASE_FIXTURE(fixture<"entity e0 0 1">, "change_executor::execute: detach all erase entity from catalog")
{
    const entity_location prev_loc = _entity_registry.locate(entities.e0);

    emplace_detach<0, 1>(entities.e0);

    execute();

    CHECK_EQ(_entity_registry.locate(entities.e0), entity_location::invalid);
    CHECK_FALSE(_catalog.at(prev_loc.table).contains(entities.e0));
}

TEST_CASE_FIXTURE(swap_scenario_fixture, "change_executor::execute: detaching the last component relocates the swapped entity")
{
    emplace_detach<0>(entities.target);
    execute();

    CHECK(_entity_registry.contains(entities.target));
    CHECK_EQ(_entity_registry.locate(entities.target), entity_location::invalid);
    CHECK_FALSE(_catalog.at(vacated.table).contains(entities.target));
    REQUIRE_EQ(_entity_registry.locate(entities.survivor), vacated);
    CHECK_EQ(_catalog.at(vacated.table).row_of(entities.survivor), vacated.row);
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(fixture<"entity e0 0=42 1=24">, "change_executor::execute: detach moves entity to new table")
{
    const entity_location prev_loc = _entity_registry.locate(entities.e0);

    emplace_detach<0>(entities.e0);

    execute();

    check_entity<1>(entities.e0, 24);
    CHECK_FALSE(_catalog.at(prev_loc.table).contains(entities.e0));
}

TEST_CASE_FIXTURE(attachment_scenario_fixture, "change_executor::execute: enqueue attach then destroy on different entities preserves attachment callback values")
{
    emplace_attach<1>(entities.last, 40);
    emplace_destroy(entities.first);
    execute();

    CHECK_EQ(attaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.last, 30, 40);
}

TEST_CASE_FIXTURE(attachment_scenario_fixture, "change_executor::execute: enqueue destroy then attach on different entities preserves attachment callback values")
{
    emplace_destroy(entities.first);
    emplace_attach<1>(entities.last, 40);
    execute();

    CHECK_EQ(attaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.last, 30, 40);
}

TEST_CASE_FIXTURE(detachment_scenario_fixture, "change_executor::execute: enqueue detach one component then destroy on different entities preserves detachment callback values")
{
    emplace_detach<0>(entities.last);
    emplace_destroy(entities.first);
    execute();

    CHECK_EQ(first_detaches, 1);
    CHECK_EQ(last_detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0, 1>(entities.survivor, 20, 21);
    REQUIRE(_entity_registry.contains(entities.last));
    check_entity<1>(entities.last, 31);
}

TEST_CASE_FIXTURE(detachment_scenario_fixture, "change_executor::execute: enqueue detach all components then destroy on different entities preserves detachment callback values")
{
    emplace_detach<0>(entities.last);
    emplace_detach<1>(entities.last);
    emplace_destroy(entities.first);
    execute();

    CHECK_EQ(first_detaches, 1);
    CHECK_EQ(last_detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0, 1>(entities.survivor, 20, 21);
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(detachment_scenario_fixture, "change_executor::execute: enqueue destroy then detach one component on different entities preserves detachment callback values")
{
    emplace_destroy(entities.first);
    emplace_detach<0>(entities.last);
    execute();

    CHECK_EQ(first_detaches, 1);
    CHECK_EQ(last_detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0, 1>(entities.survivor, 20, 21);
    REQUIRE(_entity_registry.contains(entities.last));
    check_entity<1>(entities.last, 31);
}

TEST_CASE_FIXTURE(detachment_scenario_fixture, "change_executor::execute: enqueue destroy then detach all components on different entities preserves detachment callback values")
{
    emplace_destroy(entities.first);
    emplace_detach<0>(entities.last);
    emplace_detach<1>(entities.last);
    execute();

    CHECK_EQ(first_detaches, 1);
    CHECK_EQ(last_detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0, 1>(entities.survivor, 20, 21);
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched attachments preserve all entity locations when executing first row first")
{
    emplace_attach<1>(entities.first, 11);
    emplace_attach<1>(entities.last, 31);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.first, 10, 11);
    check_entity<0, 1>(entities.last, 30, 31);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched attachments preserve all entity locations when executing last row first")
{
    emplace_attach<1>(entities.first, 11);
    emplace_attach<1>(entities.last, 31);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);
    std::ranges::reverse(changes.entities);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.first, 10, 11);
    check_entity<0, 1>(entities.last, 30, 31);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched detachments of all components preserve the survivor when executing first row first")
{
    emplace_detach<0>(entities.first);
    emplace_detach<0>(entities.last);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    CHECK_EQ(_entity_registry.locate(entities.first), entity_location::invalid);
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched detachments of all components preserve the survivor when executing last row first")
{
    emplace_detach<0>(entities.first);
    emplace_detach<0>(entities.last);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);
    std::ranges::reverse(changes.entities);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    CHECK_EQ(_entity_registry.locate(entities.first), entity_location::invalid);
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched attachment and detachment preserve all entity locations when executing first row first")
{
    emplace_attach<1>(entities.first, 11);
    emplace_detach<0>(entities.last);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.first, 10, 11);
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(single_component_scenario_fixture, "change_executor::execute: batched attachment and detachment preserve all entity locations when executing last row first")
{
    emplace_attach<1>(entities.first, 11);
    emplace_detach<0>(entities.last);
    _coalescer.consume(_accumulator);
    auto changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    std::ranges::sort(changes.entities, {}, &coalesced_entity_change::entity);
    std::ranges::reverse(changes.entities);

    _executor.execute(changes, _lifecycle_batch);

    REQUIRE(_entity_registry.contains(entities.first));
    REQUIRE(_entity_registry.contains(entities.last));
    CHECK_FALSE(_catalog.at(source).contains(entities.first));
    CHECK_FALSE(_catalog.at(source).contains(entities.last));
    check_entity<0>(entities.survivor, 20);
    check_entity<0, 1>(entities.first, 10, 11);
    CHECK_EQ(_entity_registry.locate(entities.last), entity_location::invalid);
}

TEST_CASE_FIXTURE(single_component_conflict_scenario_fixture, "change_executor::execute: enqueue detach then destroy on the same entity destroys it once")
{
    emplace_detach<0>(entities.target);
    emplace_destroy(entities.target);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.target));
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(single_component_conflict_scenario_fixture, "change_executor::execute: enqueue attach then destroy on the same entity destroys it once")
{
    emplace_attach<1>(entities.target, 11);
    emplace_destroy(entities.target);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.target));
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(single_component_conflict_scenario_fixture, "change_executor::execute: enqueue destroy then detach on the same entity destroys it once")
{
    emplace_destroy(entities.target);
    emplace_detach<0>(entities.target);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.target));
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(single_component_conflict_scenario_fixture, "change_executor::execute: enqueue destroy then attach on the same entity destroys it once")
{
    emplace_destroy(entities.target);
    emplace_attach<1>(entities.target, 11);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_entity_registry.contains(entities.target));
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<0>(entities.survivor, 20);
}

TEST_CASE_FIXTURE(two_component_conflict_scenario_fixture, "change_executor::execute: enqueue attach then detach on the same component detaches its original value")
{
    emplace_attach<0>(entities.target, 99);
    emplace_detach<0>(entities.target);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<1>(entities.target, 11);
    check_entity<0, 1>(entities.survivor, 20, 21);
}

TEST_CASE_FIXTURE(two_component_conflict_scenario_fixture, "change_executor::execute: enqueue detach then attach on the same component detaches its original value")
{
    emplace_detach<0>(entities.target);
    emplace_attach<0>(entities.target, 99);
    execute();

    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 1);
    CHECK_FALSE(_catalog.at(source).contains(entities.target));
    check_entity<1>(entities.target, 11);
    check_entity<0, 1>(entities.survivor, 20, 21);
}

TEST_CASE_FIXTURE(fixture<"component 0">, "change_executor::execute: set")
{
    emplace_set<0>(42);

    execute();

    const testing::component<0>* c = _env_registry.get<testing::component<0>>();

    REQUIRE_NE(c, nullptr);
    CHECK_EQ(c->value, 42);
}

TEST_CASE_FIXTURE(fixture<"component 0">, "change_executor::execute: unset")
{
    _env_registry.set<testing::component<0>>();

    emplace_unset<0>();

    execute();

    CHECK_FALSE(_env_registry.has<testing::component<0>>());
}

}} // namespace ant::detail
