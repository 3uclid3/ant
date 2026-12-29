#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <memory>
#include <span>

#include <ant.testing/component.hpp>
#include <ant.testing/schema.hpp>
#include <ant/change_accumulator.hpp>
#include <ant/detail/relation/rel_member.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>

#include "../store/entity_creator.hpp"

namespace ant::detail { namespace {

struct driver;
struct vehicle;
struct assignment : rel<one<driver>, one<vehicle>>
{};

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};

using parent_member = rel_member<parenthood, parent>;
using child_member = rel_member<parenthood, child>;

struct fixture
{
    schema _schema{testing::make_indexed_schema<8>()};
    entity_registry _entity_registry;
    catalog _catalog{_schema};
    entity_creator _creator{_schema, _entity_registry, _catalog};
    change_coalescer _coalescer{_schema, _entity_registry, _catalog};
};

struct one_to_one_fixture
{
    auto check_assignment(coalesced_changes& changes) -> void;

    schema _schema{testing::make_schema<assignment>()};
    entity_registry registry;
    catalog tables{_schema};
    change_coalescer coalescer{_schema, registry, tables};
    change_accumulator accumulator{_schema};
    const entity first{registry.create()};
    const entity second{registry.create()};
};

auto one_to_one_fixture::check_assignment(coalesced_changes& changes) -> void
{
    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());

    auto check_member = [&](entity owner, entity partner, auto member) {
        using Member = decltype(member);

        auto it = std::ranges::find(changes.entities, owner, &coalesced_entity_change::entity);
        REQUIRE_NE(it, changes.entities.end());

        CHECK_EQ(it->logical_attach_components, component_bitset_of<Member>());
        REQUIRE_EQ(it->ctors.size(), 1);

        auto& ctor = it->ctors.front();
        REQUIRE_EQ(ctor.meta, &_schema.meta_of<Member>());

        REQUIRE(ctor.fn);
        ctor.fn(&member);
        CHECK_EQ(member.related, partner);
    };

    check_member(first, second, rel_member<assignment, driver>{});
    check_member(second, first, rel_member<assignment, vehicle>{});
}

struct assigned_fixture : one_to_one_fixture
{
    using driver_member = rel_member<assignment, driver>;
    using vehicle_member = rel_member<assignment, vehicle>;

    assigned_fixture();

    entity_creator creator{_schema, registry, tables};
    const entity a{creator.create_entity(driver_member{})};
    const entity b{creator.create_entity(vehicle_member{})};
};

assigned_fixture::assigned_fixture()
{
    creator.link<assignment, driver, vehicle>(a, b);
}

struct relation_fixture
{
    auto add_child() -> entity;

    template<typename Member>
    auto construct_member(coalesced_changes& changes, entity e) -> Member;

    schema _schema{testing::make_schema<parenthood, testing::component<0>>()};
    entity_registry registry;
    catalog tables{_schema};
    entity_creator creator{_schema, registry, tables};
    change_coalescer coalescer{_schema, registry, tables};
    change_accumulator accumulator{_schema};
    const entity owner{creator.create_entity<0>(parent_member{})};
};

auto relation_fixture::add_child() -> entity
{
    const entity e = creator.create_entity<0>(child_member{});
    creator.link<parenthood, parent, child>(owner, e);
    return e;
}

template<typename Member>
auto relation_fixture::construct_member(coalesced_changes& changes, entity e) -> Member
{
    auto it = std::ranges::find(changes.entities, e, &coalesced_entity_change::entity);
    REQUIRE_NE(it, changes.entities.end());
    CHECK_EQ(it->logical_attach_components, component_bitset_of<Member>());
    REQUIRE_EQ(it->ctors.size(), 1);
    auto& ctor = it->ctors.front();
    REQUIRE_EQ(ctor.meta, &_schema.meta_of<Member>());
    REQUIRE(ctor.fn);
    Member member;
    std::destroy_at(&member);
    ctor.fn(&member);
    return member;
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: destroy entities")
{
    const entity e0 = _entity_registry.create();
    const entity e1 = _entity_registry.create();

    change_accumulator accumulator{_schema};
    accumulator.emplace_destroy(e0);
    accumulator.emplace_destroy(e1);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 2);
    CHECK(std::ranges::any_of(changes.destroy_entities, [e0](const auto& change) { return change.entity == e0; }));
    CHECK(std::ranges::any_of(changes.destroy_entities, [e1](const auto& change) { return change.entity == e1; }));
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: destroy prevents any changes on the entity")
{
    const entity e0 = _entity_registry.create();

    change_accumulator accumulator{_schema};
    accumulator.emplace_destroy(e0);
    accumulator.emplace_attach<testing::component<0>>(e0);
    accumulator.emplace_detach<testing::component<0>>(e0);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, e0);
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: attach")
{
    const entity e0 = _entity_registry.create();

    component_bitset expected;
    expected.set_safe(_schema.meta_of<testing::component<0>>().index);
    expected.set_safe(_schema.meta_of<testing::component<1>>().index);

    change_accumulator accumulator{_schema};
    accumulator.emplace_attach<testing::component<0>>(e0);
    accumulator.emplace_attach<testing::component<1>>(e0, 42);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, e0);
    CHECK_EQ(coalesced_e.new_table_index, _catalog.ensure_of(expected));
    CHECK_EQ(coalesced_e.logical_attach_components, expected);
    CHECK(coalesced_e.logical_detach_components.none());

    REQUIRE_EQ(coalesced_e.ctors.size(), 2);
    CHECK_EQ(coalesced_e.ctors[0].meta, &_schema.meta_of<testing::component<0>>());
    CHECK_EQ(coalesced_e.ctors[1].meta, &_schema.meta_of<testing::component<1>>());
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: detach")
{
    const entity e0 = _creator.create_entity<0, 1, 2>();

    change_accumulator accumulator{_schema};
    accumulator.emplace_detach<testing::component<0>>(e0);
    accumulator.emplace_detach<testing::component<1>>(e0);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, e0);
    CHECK_EQ(coalesced_e.new_table_index, _catalog.index_of(component_bitset_of<testing::component<2>>()));
    CHECK(coalesced_e.logical_attach_components.none());
    CHECK_EQ(coalesced_e.logical_detach_components, component_bitset_of<testing::component<0>, testing::component<1>>());
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: reports only effective component changes")
{
    const entity e0 = _creator.create_entity<0>();

    change_accumulator accumulator{_schema};
    accumulator.emplace_attach<testing::component<0>>(e0);
    accumulator.emplace_detach<testing::component<1>>(e0);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK(changes.entities[0].logical_attach_components.none());
    CHECK(changes.entities[0].logical_detach_components.none());
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: destroying an entity detaches all its components")
{
    const entity e0 = _creator.create_entity<0, 2>();

    change_accumulator accumulator{_schema};
    accumulator.emplace_destroy(e0);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, e0);
    CHECK_EQ(changes.destroy_entities[0].logical_detach_components, component_bitset_of<testing::component<0>, testing::component<2>>());
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: detach prevent attach")
{
    const entity e0 = _creator.create_entity<0, 1, 2>();

    change_accumulator accumulator{_schema};
    accumulator.emplace_detach<testing::component<0>>(e0);
    accumulator.emplace_attach<testing::component<0>>(e0);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, e0);
    CHECK_EQ(coalesced_e.new_table_index, _catalog.index_of(component_bitset_of<testing::component<1>, testing::component<2>>()));
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: set env")
{
    change_accumulator accumulator{_schema};
    accumulator.emplace_set<testing::component<0>>();
    accumulator.emplace_set<testing::component<1>>(42);

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    CHECK_EQ(changes.set_envs.size(), 2);
    CHECK(std::ranges::any_of(changes.set_envs, [this](const auto& change) { return change.ctor.meta == &_schema.meta_of<testing::component<0>>(); }));
    CHECK(std::ranges::any_of(changes.set_envs, [this](const auto& change) { return change.ctor.meta == &_schema.meta_of<testing::component<1>>(); }));
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: unset env")
{
    change_accumulator accumulator{_schema};
    accumulator.emplace_unset<testing::component<0>>();
    accumulator.emplace_unset<testing::component<1>>();

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    vector<coalesced_unset_change> expected{{{.meta = &_schema.meta_of<testing::component<0>>()}, {.meta = &_schema.meta_of<testing::component<1>>()}}};
    CHECK(std::ranges::is_permutation(changes.unset_envs, expected, [](const auto& lhs, const auto& rhs) { return lhs.meta == rhs.meta; }));
}

TEST_CASE_FIXTURE(fixture, "change_coalescer::coalesce: unset prevent set env")
{
    change_accumulator accumulator{_schema};
    accumulator.emplace_unset<testing::component<0>>();
    accumulator.emplace_set<testing::component<0>>();

    _coalescer.consume(accumulator);
    coalesced_changes changes = _coalescer.coalesce();

    CHECK(changes.set_envs.empty());

    REQUIRE_EQ(changes.unset_envs.size(), 1);
    CHECK_EQ(changes.unset_envs[0].meta, &_schema.meta_of<testing::component<0>>());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: linking two fresh entities constructs reciprocal one-to-one memberships")
{
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    check_assignment(changes);
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the first endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(first);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, first);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the second endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(second);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, second);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the first endpoint")
{
    const entity competitor = registry.create();
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(first, competitor);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    check_assignment(changes);
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the second endpoint")
{
    const entity competitor = registry.create();
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(competitor, second);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    check_assignment(changes);
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the winner does not revive a rejected one-to-one link")
{
    const entity competitor = registry.create();
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    accumulator.emplace_link<assignment, driver, vehicle>(competitor, second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(first);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    CHECK(changes.entities.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: a one-to-one link is not replayed in the next round")
{
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();
    REQUIRE_EQ(changes.entities.size(), 2);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink detaches both memberships of an existing one-to-one pair")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(a, b);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink overrides a pending link for an existing one-to-one pair")
{
    accumulator.emplace_link<assignment, driver, vehicle>(a, b);
    accumulator.emplace_unlink<assignment, driver, vehicle>(a, b);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink ignores a mismatched one-to-one partner")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(a, second);
    coalescer.consume(accumulator);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when link is consumed first")
{
    change_accumulator unlink{_schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(first, second);
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);

    coalescer.consume(accumulator);
    coalescer.consume(unlink);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when unlink is consumed first")
{
    change_accumulator unlink{_schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(first, second);
    accumulator.emplace_link<assignment, driver, vehicle>(first, second);

    coalescer.consume(unlink);
    coalescer.consume(accumulator);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: fresh one-to-many links construct one collection and reciprocal child memberships")
{
    const entity p = registry.create();
    const entity a = registry.create();
    const entity b = registry.create();
    accumulator.emplace_link<parenthood, parent, child>(p, a);
    coalescer.consume(accumulator);
    accumulator.emplace_link<parenthood, child, parent>(b, p);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 3);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());

    const auto on_parent = construct_member<parent_member>(changes, p);
    CHECK(std::ranges::is_permutation(on_parent.related, std::array{a, b}));
    for (entity e : {a, b})
    {
        const auto on_child = construct_member<child_member>(changes, e);
        CHECK_EQ(on_child.related, p);
    }
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: a fresh one-to-many child is claimed once by the first parent")
{
    const entity p = registry.create();
    const entity other = registry.create();
    const entity c = registry.create();
    accumulator.emplace_link<parenthood, parent, child>(p, c);
    coalescer.consume(accumulator);
    accumulator.emplace_link<parenthood, parent, child>(p, c);
    accumulator.emplace_link<parenthood, parent, child>(other, c);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    const auto on_parent = construct_member<parent_member>(changes, p);
    CHECK(std::ranges::equal(on_parent.related, std::array{c}));
    CHECK_EQ(construct_member<child_member>(changes, c).related, p);
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: destroying the only fresh one-to-many child cancels both attachments")
{
    const entity p = registry.create();
    const entity c = registry.create();
    accumulator.emplace_link<parenthood, parent, child>(p, c);
    coalescer.consume(accumulator);
    accumulator.emplace_destroy(c);
    coalescer.consume(accumulator);

    const auto changes = coalescer.coalesce();
    CHECK(changes.entities.empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: an existing parent receives one update for only the new children")
{
    const entity existing = add_child();
    const entity a = registry.create();
    const entity b = registry.create();
    accumulator.emplace_link<parenthood, parent, child>(owner, a);
    accumulator.emplace_link<parenthood, parent, child>(owner, existing);
    accumulator.emplace_link<parenthood, parent, child>(owner, b);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.removes.empty());
    CHECK(std::ranges::is_permutation(update.inserts, std::array{a, b}));
    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK_EQ(construct_member<child_member>(changes, a).related, owner);
    CHECK_EQ(construct_member<child_member>(changes, b).related, owner);

    const auto loc = registry.locate(owner);
    auto& table = tables.at(loc.table);
    REQUIRE(update.update);
    update.update(table, loc.row, update.inserts, update.removes);
    CHECK(std::ranges::is_permutation(table.at<parent_member>(loc.row).related, std::array{existing, a, b}));
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: repeating an existing parent link produces no changes")
{
    const entity existing = add_child();
    accumulator.emplace_link<parenthood, parent, child>(owner, existing);
    coalescer.consume(accumulator);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: an existing parent retains its collection when its last child is destroyed and another is linked")
{
    const entity removed = add_child();
    const entity added = registry.create();
    accumulator.emplace_destroy(removed);
    accumulator.emplace_link<parenthood, parent, child>(owner, added);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(construct_member<child_member>(changes, added).related, owner);
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, owner);
    CHECK(std::ranges::equal(update.removes, std::array{removed}));
    CHECK(std::ranges::equal(update.inserts, std::array{added}));
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: one-to-many unlink removes only the named child once")
{
    const entity removed = add_child();
    const entity staying = add_child();
    add_child();
    accumulator.emplace_unlink<parenthood, parent, child>(owner, removed);
    accumulator.emplace_unlink<parenthood, child, parent>(removed, owner);
    accumulator.emplace_link<parenthood, parent, child>(owner, staying);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, removed);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<child_member>());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.inserts.empty());
    CHECK(std::ranges::equal(update.removes, std::array{removed}));
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: one-to-many unlink of the last child detaches both memberships")
{
    const entity removed = add_child();
    accumulator.emplace_unlink<parenthood, parent, child>(owner, removed);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    CHECK(changes.relation_many_end_changes.empty());
    REQUIRE_EQ(changes.entities.size(), 2);
    for (const auto& change : changes.entities)
    {
        REQUIRE((change.entity == owner || change.entity == removed));
        CHECK_EQ(change.logical_detach_components, change.entity == owner ? component_bitset_of<parent_member>() : component_bitset_of<child_member>());
    }
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: one-to-many unlink ignores a different parent")
{
    const entity c = add_child();
    const entity other = registry.create();
    accumulator.emplace_unlink<parenthood, parent, child>(other, c);
    coalescer.consume(accumulator);
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: one-to-many unlink suppresses the same pending pair in either order")
{
    const entity p = registry.create();
    const entity c = registry.create();
    SUBCASE("link first")
    {
        accumulator.emplace_link<parenthood, parent, child>(p, c);
        accumulator.emplace_unlink<parenthood, parent, child>(p, c);
    }
    SUBCASE("unlink first")
    {
        accumulator.emplace_unlink<parenthood, parent, child>(p, c);
        accumulator.emplace_link<parenthood, parent, child>(p, c);
    }
    coalescer.consume(accumulator);
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: one-to-many unlink shares a collection update with destruction and linking")
{
    const entity removed = add_child();
    const entity destroyed = add_child();
    const entity added = registry.create();
    accumulator.emplace_unlink<parenthood, parent, child>(owner, removed);
    accumulator.emplace_unlink<parenthood, parent, child>(owner, destroyed);
    accumulator.emplace_destroy(destroyed);
    accumulator.emplace_link<parenthood, parent, child>(owner, added);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, owner);
    CHECK(std::ranges::is_permutation(update.removes, std::array{removed, destroyed}));
    CHECK(std::ranges::equal(update.inserts, std::array{added}));
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: reparenting updates all three retained memberships in place")
{
    const entity moving = add_child();
    add_child();
    const entity destination = creator.create_entity<0>(parent_member{});
    const entity sibling = creator.create_entity<0>(child_member{});
    creator.link<parenthood, parent, child>(destination, sibling);

    accumulator.emplace_link<parenthood, parent, child>(destination, moving);
    coalescer.consume(accumulator);
    accumulator.emplace_unlink<parenthood, parent, child>(owner, moving);
    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, moving);
    CHECK_EQ(update.rel_member, component_index_of<child_member>());
    CHECK_EQ(update.partner, destination);
    REQUIRE(update.update);
    const auto loc = registry.locate(moving);
    update.update(tables.at(loc.table), loc.row, std::span{&update.partner, 1}, {});
    CHECK_EQ(tables.at(loc.table).at<child_member>(loc.row).related, destination);

    const auto& collections = changes.relation_many_end_changes;
    REQUIRE_EQ(collections.size(), 2);
    const auto from = std::ranges::find(collections, owner, &coalesced_relation_many_end_change::owner);
    const auto to = std::ranges::find(collections, destination, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(from, collections.end());
    REQUIRE_NE(to, collections.end());
    CHECK(std::ranges::equal(from->removes, std::array{moving}));
    CHECK(from->inserts.empty());
    CHECK(std::ranges::equal(to->inserts, std::array{moving}));
    CHECK(to->removes.empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: reparenting the last child to a fresh parent moves only the parent memberships")
{
    const entity moving = add_child();
    const entity destination = registry.create();
    accumulator.emplace_unlink<parenthood, parent, child>(owner, moving);
    accumulator.emplace_link<parenthood, parent, child>(destination, moving);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    CHECK(changes.relation_many_end_changes.empty());
    REQUIRE_EQ(changes.entities.size(), 2);
    const auto from = std::ranges::find(changes.entities, owner, &coalesced_entity_change::entity);
    REQUIRE_NE(from, changes.entities.end());
    CHECK_EQ(from->logical_detach_components, component_bitset_of<parent_member>());
    const auto member = construct_member<parent_member>(changes, destination);
    CHECK(std::ranges::equal(member.related, std::array{moving}));
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    CHECK_EQ(changes.relation_one_end_changes.front().owner, moving);
    CHECK_EQ(changes.relation_one_end_changes.front().partner, destination);
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: reparenting after destroying the old parent retains the child membership")
{
    const entity moving = add_child();
    const entity destination = registry.create();
    accumulator.emplace_destroy(owner);
    accumulator.emplace_link<parenthood, parent, child>(destination, moving);
    coalescer.consume(accumulator);
    auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const auto member = construct_member<parent_member>(changes, destination);
    CHECK(std::ranges::equal(member.related, std::array{moving}));
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    CHECK_EQ(changes.relation_one_end_changes.front().owner, moving);
    CHECK_EQ(changes.relation_one_end_changes.front().partner, destination);
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: destroying a parent detaches the surviving child's membership")
{
    const entity survivor = add_child();
    accumulator.emplace_destroy(owner);

    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, survivor);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<child_member>());
    CHECK_EQ(changes.entities.front().new_table_index, tables.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: destroyed siblings share one removal plan while another child survives")
{
    const entity a = add_child();
    const entity b = add_child();
    add_child();
    accumulator.emplace_destroy(a);
    accumulator.emplace_destroy(b);

    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.inserts.empty());
    REQUIRE_EQ(update.removes.size(), 2);
    CHECK(std::ranges::contains(update.removes, a));
    CHECK(std::ranges::contains(update.removes, b));
    CHECK(update.update != nullptr);
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: destroying the last child detaches the surviving parent's membership")
{
    accumulator.emplace_destroy(add_child());

    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, owner);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<parent_member>());
    CHECK_EQ(changes.entities.front().new_table_index, tables.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(relation_fixture, "change_coalescer::coalesce: destroying both endpoints skips relationship updates")
{
    const entity e = add_child();
    accumulator.emplace_destroy(owner);
    accumulator.emplace_destroy(e);

    coalescer.consume(accumulator);
    const auto changes = coalescer.coalesce();

    CHECK_EQ(changes.destroy_entities.size(), 2);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

}} // namespace ant::detail
