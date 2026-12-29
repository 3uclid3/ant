#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <memory>
#include <span>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/change_accumulator.hpp>
#include <ant/detail/relation/rel_member.hpp>

#include "coalescer_fixture.hpp"
#include "testing/expect_assert.hpp"

namespace ant::detail { namespace {

constexpr testing::scene_text assignment_schema{"relation assignment one:driver one:vehicle\n"};
using assignment = testing::scene<assignment_schema>::relation<"assignment">;
using driver = assignment::first_role;
using vehicle = assignment::second_role;

constexpr testing::scene_text employment_schema{"relation employment many:worker one:company\n"};
using employment = testing::scene<employment_schema>::relation<"employment">;
using worker = employment::first_role;
using company = employment::second_role;
using worker_member = rel_member<employment, worker>;
using company_member = rel_member<employment, company>;

template<testing::scene_text Text>
using employment_fixture = coalescer_fixture<testing::scene<employment_schema + Text>>;

using fresh_employment_fixture = employment_fixture<R"(
    entity alice
    entity bob
    entity office
    entity other
)">;

using staffed_fixture = employment_fixture<R"(
    entity alice
    entity bob
    entity carol
    entity office
    entity other
    link employment alice office
    link employment bob office
    link employment carol other
)">;

constexpr testing::scene_text enrollment_schema{"relation enrollment many:student many:course\n"};
using enrollment = testing::scene<enrollment_schema>::relation<"enrollment">;
using student = enrollment::first_role;
using course = enrollment::second_role;
using student_member = rel_member<enrollment, student>;
using course_member = rel_member<enrollment, course>;

template<testing::scene_text Text>
using enrollment_fixture = coalescer_fixture<testing::scene<enrollment_schema + Text>>;

using fresh_enrollment_fixture = enrollment_fixture<R"(
    entity alice
    entity bob
    entity math
    entity art
)">;

using enrolled_fixture = enrollment_fixture<R"(
    entity alice
    entity bob
    entity carol
    entity math
    entity art
    entity music
    link enrollment alice math
    link enrollment alice art
    link enrollment bob math
    link enrollment carol music
)">;

constexpr testing::scene_text parenthood_schema{"relation parenthood one:parent many:child\n"};
using parenthood = testing::scene<parenthood_schema>::relation<"parenthood">;
using parent = testing::scene<parenthood_schema>::role<"parent">;
using child = testing::scene<parenthood_schema>::role<"child">;
using parent_member = rel_member<parenthood, parent>;
using child_member = rel_member<parenthood, child>;

template<testing::scene_text Text>
using parenthood_fixture = coalescer_fixture<testing::scene<parenthood_schema + Text>>;

template<testing::scene_text Text>
using assignment_fixture = coalescer_fixture<testing::scene<assignment_schema + Text>>;

using one_to_one_fixture = assignment_fixture<R"(
    entity first
    entity second
)">;

using competing_fixture = assignment_fixture<R"(
    entity first
    entity second
    entity competitor
)">;

using assigned_fixture = assignment_fixture<R"(
    entity a
    entity b
    entity second
    link assignment a b
)">;

using driver_member = rel_member<assignment, driver>;
using vehicle_member = rel_member<assignment, vehicle>;

template<typename Member>
auto check_collection_update(const coalesced_changes& changes, entity owner, std::initializer_list<entity> inserts, std::initializer_list<entity> removes) -> void;

auto check_assignment(const auto& ctx, coalesced_changes& changes) -> void;

template<typename Member>
auto construct_member(const schema& types, coalesced_changes& changes, entity e) -> Member;

template<typename Member>
auto check_collection_update(const coalesced_changes& changes, entity owner, std::initializer_list<entity> inserts, std::initializer_list<entity> removes) -> void
{
    const auto& updates = changes.relation_many_end_changes;
    const auto it = std::ranges::find(updates, owner, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(it, updates.end());
    CHECK_EQ(it->rel_member, component_index_of<Member>());
    CHECK(std::ranges::is_permutation(it->inserts, inserts));
    CHECK(std::ranges::is_permutation(it->removes, removes));
    CHECK(it->update != nullptr);
}

auto check_assignment(const auto& ctx, coalesced_changes& changes) -> void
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
        REQUIRE_EQ(ctor.meta, &ctx.storage.schema.template meta_of<Member>());

        REQUIRE(ctor.fn);
        ctor.fn(&member);
        CHECK_EQ(member.related, partner);
    };

    check_member(ctx.entities.first, ctx.entities.second, rel_member<assignment, driver>{});
    check_member(ctx.entities.second, ctx.entities.first, rel_member<assignment, vehicle>{});
}

template<typename Member>
auto construct_member(const schema& types, coalesced_changes& changes, entity e) -> Member
{
    auto it = std::ranges::find(changes.entities, e, &coalesced_entity_change::entity);
    REQUIRE_NE(it, changes.entities.end());
    CHECK_EQ(it->logical_attach_components, component_bitset_of<Member>());
    REQUIRE_EQ(it->ctors.size(), 1);
    auto& ctor = it->ctors.front();
    REQUIRE_EQ(ctor.meta, &types.meta_of<Member>());
    REQUIRE(ctor.fn);
    Member member;
    std::destroy_at(&member);
    ctor.fn(&member);
    return member;
}

#if ANT_ASSERT_ENABLED
TEST_CASE("change_coalescer::consume: rejects an accumulator from another schema before clearing it")
{
    using scene = testing::scene<"component 0">;
    coalescer_fixture<scene> ctx;
    const auto other = scene::make_schema();
    change_accumulator foreign{other};
    foreign.emplace_set<testing::component<0>>(42);
    testing::expect_assert([&] { ctx.coalescer.consume(foreign); }, "accumulator belongs to another database");
    CHECK_EQ(foreign.size(), 1);
    CHECK(ctx.coalescer.coalesce().empty());
}
#endif

TEST_CASE("change_coalescer::coalesce: destroy entities")
{
    coalescer_fixture<testing::scene<"entity e0\nentity e1">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);
    ctx.accumulator.emplace_destroy(ctx.entities.e1);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 2);
    CHECK(std::ranges::any_of(changes.destroy_entities, [&ctx](const auto& change) { return change.entity == ctx.entities.e0; }));
    CHECK(std::ranges::any_of(changes.destroy_entities, [&ctx](const auto& change) { return change.entity == ctx.entities.e1; }));
}

TEST_CASE("change_coalescer::coalesce: destroy prevents any changes on the entity")
{
    coalescer_fixture<testing::scene<"component 0\nentity e0">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, ctx.entities.e0);
}

TEST_CASE("change_coalescer::coalesce: attach")
{
    coalescer_fixture<testing::scene<"component 0 1\nentity e0">> ctx;

    component_bitset expected;
    expected.set_safe(ctx.storage.schema.meta_of<testing::component<0>>().index);
    expected.set_safe(ctx.storage.schema.meta_of<testing::component<1>>().index);

    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<1>>(ctx.entities.e0, 42);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.ensure_of(expected));
    CHECK_EQ(coalesced_e.logical_attach_components, expected);
    CHECK(coalesced_e.logical_detach_components.none());

    REQUIRE_EQ(coalesced_e.ctors.size(), 2);
    CHECK_EQ(coalesced_e.ctors[0].meta, &ctx.storage.schema.meta_of<testing::component<0>>());
    CHECK_EQ(coalesced_e.ctors[1].meta, &ctx.storage.schema.meta_of<testing::component<1>>());
}

TEST_CASE("change_coalescer::coalesce: detach")
{
    coalescer_fixture<testing::scene<"entity e0 0 1 2">> ctx;

    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<1>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.index_of(component_bitset_of<testing::component<2>>()));
    CHECK(coalesced_e.logical_attach_components.none());
    CHECK_EQ(coalesced_e.logical_detach_components, component_bitset_of<testing::component<0>, testing::component<1>>());
}

TEST_CASE("change_coalescer::coalesce: reports only effective component changes")
{
    coalescer_fixture<testing::scene<"component 1\nentity e0 0">> ctx;

    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<1>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK(changes.entities[0].logical_attach_components.none());
    CHECK(changes.entities[0].logical_detach_components.none());
}

TEST_CASE("change_coalescer::coalesce: destroying an entity detaches all its components")
{
    coalescer_fixture<testing::scene<"entity e0 0 2">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, ctx.entities.e0);
    CHECK_EQ(changes.destroy_entities[0].logical_detach_components, component_bitset_of<testing::component<0>, testing::component<2>>());
}

TEST_CASE("change_coalescer::coalesce: detach prevent attach")
{
    coalescer_fixture<testing::scene<"entity e0 0 1 2">> ctx;

    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.index_of(component_bitset_of<testing::component<1>, testing::component<2>>()));
}

TEST_CASE("change_coalescer::coalesce: set env")
{
    coalescer_fixture<testing::scene<"component 0 1">> ctx;

    ctx.accumulator.emplace_set<testing::component<0>>();
    ctx.accumulator.emplace_set<testing::component<1>>(42);

    coalesced_changes changes = ctx.coalesce();

    CHECK_EQ(changes.set_envs.size(), 2);
    CHECK(std::ranges::any_of(changes.set_envs, [&ctx](const auto& change) { return change.ctor.meta == &ctx.storage.schema.meta_of<testing::component<0>>(); }));
    CHECK(std::ranges::any_of(changes.set_envs, [&ctx](const auto& change) { return change.ctor.meta == &ctx.storage.schema.meta_of<testing::component<1>>(); }));
}

TEST_CASE("change_coalescer::coalesce: unset env")
{
    coalescer_fixture<testing::scene<"component 0 1">> ctx;

    ctx.accumulator.emplace_unset<testing::component<0>>();
    ctx.accumulator.emplace_unset<testing::component<1>>();

    coalesced_changes changes = ctx.coalesce();

    vector<coalesced_unset_change> expected{{{.meta = &ctx.storage.schema.meta_of<testing::component<0>>()}, {.meta = &ctx.storage.schema.meta_of<testing::component<1>>()}}};
    CHECK(std::ranges::is_permutation(changes.unset_envs, expected, [](const auto& lhs, const auto& rhs) { return lhs.meta == rhs.meta; }));
}

TEST_CASE("change_coalescer::coalesce: unset prevent set env")
{
    coalescer_fixture<testing::scene<"component 0">> ctx;

    ctx.accumulator.emplace_unset<testing::component<0>>();
    ctx.accumulator.emplace_set<testing::component<0>>();

    coalesced_changes changes = ctx.coalesce();

    CHECK(changes.set_envs.empty());

    REQUIRE_EQ(changes.unset_envs.size(), 1);
    CHECK_EQ(changes.unset_envs[0].meta, &ctx.storage.schema.meta_of<testing::component<0>>());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: linking two fresh entities constructs reciprocal one-to-one memberships")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the first endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.first);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.first);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the second endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.second);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.second);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the first endpoint")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.competitor);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the second endpoint")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: unlinking the winner does not revive a competing vehicle")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.competitor);
    coalescer.consume(accumulator);

    accumulator.emplace_unlink<assignment, vehicle, driver>(entities.second, entities.first);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: unlinking the winner does not release its vehicle to a later driver")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);

    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: destroying the winner does not revive a rejected one-to-one link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.first);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: a one-to-one link is not replayed in the next round")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    const auto changes = coalesce();
    REQUIRE_EQ(changes.entities.size(), 2);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: repeating an existing one-to-one link produces no changes")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: one-to-one replacement retains the driver in place")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.second);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    auto changes = coalesce();

    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, entities.a);
    CHECK_EQ(update.partner, entities.second);
    CHECK_EQ(update.rel_member, component_index_of<driver_member>());
    REQUIRE_EQ(changes.entities.size(), 2);
    const auto old = std::ranges::find(changes.entities, entities.b, &coalesced_entity_change::entity);
    REQUIRE_NE(old, changes.entities.end());
    CHECK_EQ(old->logical_detach_components, component_bitset_of<vehicle_member>());
    CHECK_EQ(construct_member<vehicle_member>(storage.schema, changes, entities.second).related, entities.a);
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: one-to-one replacement retains the vehicle after driver destruction")
{
    accumulator.emplace_destroy(entities.a);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.second, entities.b);
    auto changes = coalesce();

    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, entities.b);
    CHECK_EQ(update.partner, entities.second);
    CHECK_EQ(update.rel_member, component_index_of<vehicle_member>());
    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(construct_member<driver_member>(storage.schema, changes, entities.second).related, entities.b);
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink detaches both memberships of an existing one-to-one pair")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink overrides a pending link for an existing one-to-one pair")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlinking the winner detaches a repeated stored pair without reassignment")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.second);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(std::ranges::is_permutation(changes.entities, std::array{entities.a, entities.b}, {}, &coalesced_entity_change::entity));
    for (const auto& change : changes.entities)
    {
        CHECK(change.logical_attach_components.none());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink ignores a mismatched one-to-one partner")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.second);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when link is consumed first")
{
    change_accumulator unlink{storage.schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);

    coalescer.consume(accumulator);
    coalescer.consume(unlink);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when unlink is consumed first")
{
    change_accumulator unlink{storage.schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);

    coalescer.consume(unlink);
    CHECK(coalesce().empty());
}

TEST_CASE("change_coalescer::coalesce: fresh one-to-many links construct one collection and reciprocal child memberships")
{
    parenthood_fixture<R"(
        entity p
        entity a
        entity b
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.a);
    ctx.coalescer.consume(ctx.accumulator);
    ctx.accumulator.emplace_link<parenthood, child, parent>(ctx.entities.b, ctx.entities.p);
    auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 3);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());

    const auto on_parent = construct_member<parent_member>(ctx.storage.schema, changes, ctx.entities.p);
    CHECK(std::ranges::is_permutation(on_parent.related, std::array{ctx.entities.a, ctx.entities.b}));
    for (entity e : {ctx.entities.a, ctx.entities.b})
    {
        const auto on_child = construct_member<child_member>(ctx.storage.schema, changes, e);
        CHECK_EQ(on_child.related, ctx.entities.p);
    }
}

TEST_CASE("change_coalescer::coalesce: a fresh one-to-many child is claimed once by the first parent")
{
    parenthood_fixture<R"(
        entity p
        entity other
        entity c
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    ctx.coalescer.consume(ctx.accumulator);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.other, ctx.entities.c);
    auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    const auto on_parent = construct_member<parent_member>(ctx.storage.schema, changes, ctx.entities.p);
    CHECK(std::ranges::equal(on_parent.related, std::array{ctx.entities.c}));
    CHECK_EQ(construct_member<child_member>(ctx.storage.schema, changes, ctx.entities.c).related, ctx.entities.p);
}

TEST_CASE("change_coalescer::coalesce: unlinking the winner does not revive a competing parent")
{
    parenthood_fixture<R"(
        entity p
        entity other
        entity c
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.other, ctx.entities.c);
    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);

    CHECK(ctx.coalesce().empty());
}

TEST_CASE("change_coalescer::coalesce: destroying the only fresh one-to-many child cancels both attachments")
{
    parenthood_fixture<R"(
        entity p
        entity c
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    ctx.coalescer.consume(ctx.accumulator);
    ctx.accumulator.emplace_destroy(ctx.entities.c);
    const auto changes = ctx.coalesce();
    CHECK(changes.entities.empty());
}

TEST_CASE("change_coalescer::coalesce: an existing parent receives one update for only the new children")
{
    parenthood_fixture<R"(
        entity owner 0
        entity existing 0
        entity a
        entity b
        link parenthood owner existing
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.a);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.existing);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.b);
    auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.removes.empty());
    CHECK(std::ranges::is_permutation(update.inserts, std::array{ctx.entities.a, ctx.entities.b}));
    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK_EQ(construct_member<child_member>(ctx.storage.schema, changes, ctx.entities.a).related, ctx.entities.owner);
    CHECK_EQ(construct_member<child_member>(ctx.storage.schema, changes, ctx.entities.b).related, ctx.entities.owner);

    const auto loc = ctx.storage.entities.locate(ctx.entities.owner);
    auto& table = ctx.storage.catalog.at(loc.table);
    REQUIRE(update.update);
    update.update(table, loc.row, update.inserts, update.removes);
    CHECK(std::ranges::is_permutation(table.at<parent_member>(loc.row).related, std::array{ctx.entities.existing, ctx.entities.a, ctx.entities.b}));
}

TEST_CASE("change_coalescer::coalesce: repeating an existing parent link produces no changes")
{
    parenthood_fixture<R"(
        entity owner 0
        entity existing 0
        link parenthood owner existing
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.existing);
    CHECK(ctx.coalesce().empty());
}

TEST_CASE("change_coalescer::coalesce: an existing parent retains its collection when its last child is destroyed and another is linked")
{
    parenthood_fixture<R"(
        entity owner 0
        entity removed 0
        entity added
        link parenthood owner removed
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.removed);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.added);
    auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(construct_member<child_member>(ctx.storage.schema, changes, ctx.entities.added).related, ctx.entities.owner);
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK(std::ranges::equal(update.removes, std::array{ctx.entities.removed}));
    CHECK(std::ranges::equal(update.inserts, std::array{ctx.entities.added}));
}

TEST_CASE("change_coalescer::coalesce: one-to-many unlink removes only the named child once")
{
    parenthood_fixture<R"(
        entity owner 0
        entity removed 0
        entity staying 0
        entity remaining 0
        link parenthood owner removed
        link parenthood owner staying
        link parenthood owner remaining
    )">
        ctx;

    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.removed);
    ctx.accumulator.emplace_unlink<parenthood, child, parent>(ctx.entities.removed, ctx.entities.owner);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.staying);
    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, ctx.entities.removed);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<child_member>());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.inserts.empty());
    CHECK(std::ranges::equal(update.removes, std::array{ctx.entities.removed}));
}

TEST_CASE("change_coalescer::coalesce: one-to-many unlink of the last child detaches both memberships")
{
    parenthood_fixture<R"(
        entity owner 0
        entity removed 0
        link parenthood owner removed
    )">
        ctx;

    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.removed);
    const auto changes = ctx.coalesce();

    CHECK(changes.relation_many_end_changes.empty());
    REQUIRE_EQ(changes.entities.size(), 2);
    for (const auto& change : changes.entities)
    {
        REQUIRE((change.entity == ctx.entities.owner || change.entity == ctx.entities.removed));
        CHECK_EQ(change.logical_detach_components, change.entity == ctx.entities.owner ? component_bitset_of<parent_member>() : component_bitset_of<child_member>());
    }
}

TEST_CASE("change_coalescer::coalesce: one-to-many unlink ignores a different parent")
{
    parenthood_fixture<R"(
        entity owner 0
        entity c 0
        entity other
        link parenthood owner c
    )">
        ctx;

    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.other, ctx.entities.c);
    CHECK(ctx.coalesce().empty());
}

TEST_CASE("change_coalescer::coalesce: one-to-many unlink suppresses the same pending pair in either order")
{
    parenthood_fixture<R"(
        entity p
        entity c
    )">
        ctx;

    SUBCASE("link first")
    {
        ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
        ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    }
    SUBCASE("unlink first")
    {
        ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
        ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.p, ctx.entities.c);
    }
    CHECK(ctx.coalesce().empty());
}

TEST_CASE("change_coalescer::coalesce: one-to-many unlink shares a collection update with destruction and linking")
{
    parenthood_fixture<R"(
        entity owner 0
        entity removed 0
        entity destroyed 0
        entity added
        link parenthood owner removed
        link parenthood owner destroyed
    )">
        ctx;

    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.removed);
    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.destroyed);
    ctx.accumulator.emplace_destroy(ctx.entities.destroyed);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.owner, ctx.entities.added);
    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK(std::ranges::is_permutation(update.removes, std::array{ctx.entities.removed, ctx.entities.destroyed}));
    CHECK(std::ranges::equal(update.inserts, std::array{ctx.entities.added}));
}

TEST_CASE("change_coalescer::coalesce: reparenting updates all three retained memberships in place")
{
    parenthood_fixture<R"(
        entity owner 0
        entity moving 0
        entity remaining 0
        entity destination 0
        entity sibling 0
        link parenthood owner moving
        link parenthood owner remaining
        link parenthood destination sibling
    )">
        ctx;

    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.destination, ctx.entities.moving);
    ctx.coalescer.consume(ctx.accumulator);
    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.moving);
    const auto changes = ctx.coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.moving);
    CHECK_EQ(update.rel_member, component_index_of<child_member>());
    CHECK_EQ(update.partner, ctx.entities.destination);
    REQUIRE(update.update);
    const auto loc = ctx.storage.entities.locate(ctx.entities.moving);
    update.update(ctx.storage.catalog.at(loc.table), loc.row, std::span{&update.partner, 1}, {});
    CHECK_EQ(ctx.storage.catalog.at(loc.table).at<child_member>(loc.row).related, ctx.entities.destination);

    const auto& collections = changes.relation_many_end_changes;
    REQUIRE_EQ(collections.size(), 2);
    const auto from = std::ranges::find(collections, ctx.entities.owner, &coalesced_relation_many_end_change::owner);
    const auto to = std::ranges::find(collections, ctx.entities.destination, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(from, collections.end());
    REQUIRE_NE(to, collections.end());
    CHECK(std::ranges::equal(from->removes, std::array{ctx.entities.moving}));
    CHECK(from->inserts.empty());
    CHECK(std::ranges::equal(to->inserts, std::array{ctx.entities.moving}));
    CHECK(to->removes.empty());
}

TEST_CASE("change_coalescer::coalesce: reparenting the last child to a fresh parent moves only the parent memberships")
{
    parenthood_fixture<R"(
        entity owner 0
        entity moving 0
        entity destination
        link parenthood owner moving
    )">
        ctx;

    ctx.accumulator.emplace_unlink<parenthood, parent, child>(ctx.entities.owner, ctx.entities.moving);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.destination, ctx.entities.moving);
    auto changes = ctx.coalesce();

    CHECK(changes.relation_many_end_changes.empty());
    REQUIRE_EQ(changes.entities.size(), 2);
    const auto from = std::ranges::find(changes.entities, ctx.entities.owner, &coalesced_entity_change::entity);
    REQUIRE_NE(from, changes.entities.end());
    CHECK_EQ(from->logical_detach_components, component_bitset_of<parent_member>());
    const auto member = construct_member<parent_member>(ctx.storage.schema, changes, ctx.entities.destination);
    CHECK(std::ranges::equal(member.related, std::array{ctx.entities.moving}));
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    CHECK_EQ(changes.relation_one_end_changes.front().owner, ctx.entities.moving);
    CHECK_EQ(changes.relation_one_end_changes.front().partner, ctx.entities.destination);
}

TEST_CASE("change_coalescer::coalesce: reparenting after destroying the old parent retains the child membership")
{
    parenthood_fixture<R"(
        entity owner 0
        entity moving 0
        entity destination
        link parenthood owner moving
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.owner);
    ctx.accumulator.emplace_link<parenthood, parent, child>(ctx.entities.destination, ctx.entities.moving);
    auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const auto member = construct_member<parent_member>(ctx.storage.schema, changes, ctx.entities.destination);
    CHECK(std::ranges::equal(member.related, std::array{ctx.entities.moving}));
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    CHECK_EQ(changes.relation_one_end_changes.front().owner, ctx.entities.moving);
    CHECK_EQ(changes.relation_one_end_changes.front().partner, ctx.entities.destination);
}

TEST_CASE("change_coalescer::coalesce: destroying a parent detaches the surviving child's membership")
{
    parenthood_fixture<R"(
        entity owner 0
        entity survivor 0
        link parenthood owner survivor
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.owner);

    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, ctx.entities.survivor);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<child_member>());
    CHECK_EQ(changes.entities.front().new_table_index, ctx.storage.catalog.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE("change_coalescer::coalesce: destroyed siblings share one removal plan while another child survives")
{
    parenthood_fixture<R"(
        entity owner 0
        entity a 0
        entity b 0
        entity remaining 0
        link parenthood owner a
        link parenthood owner b
        link parenthood owner remaining
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.a);
    ctx.accumulator.emplace_destroy(ctx.entities.b);

    const auto changes = ctx.coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK_EQ(update.rel_member, component_index_of<parent_member>());
    CHECK(update.inserts.empty());
    REQUIRE_EQ(update.removes.size(), 2);
    CHECK(std::ranges::contains(update.removes, ctx.entities.a));
    CHECK(std::ranges::contains(update.removes, ctx.entities.b));
    CHECK(update.update != nullptr);
}

TEST_CASE("change_coalescer::coalesce: destroying the last child detaches the surviving parent's membership")
{
    parenthood_fixture<R"(
        entity owner 0
        entity last 0
        link parenthood owner last
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.last);

    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, ctx.entities.owner);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<parent_member>());
    CHECK_EQ(changes.entities.front().new_table_index, ctx.storage.catalog.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE("change_coalescer::coalesce: destroying both endpoints skips relationship updates")
{
    parenthood_fixture<R"(
        entity owner 0
        entity e 0
        link parenthood owner e
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.owner);
    ctx.accumulator.emplace_destroy(ctx.entities.e);

    const auto changes = ctx.coalesce();

    CHECK_EQ(changes.destroy_entities.size(), 2);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(fresh_employment_fixture, "change_coalescer::coalesce: many-to-one links collect workers and attach reciprocal employers")
{
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.office);
    coalescer.consume(accumulator);
    accumulator.emplace_link<employment, company, worker>(entities.office, entities.bob);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 3);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    const auto workers = construct_member<company_member>(storage.schema, changes, entities.office);
    CHECK(std::ranges::is_permutation(workers.related, std::array{entities.alice, entities.bob}));
    for (entity e : {entities.alice, entities.bob})
    {
        CHECK_EQ(construct_member<worker_member>(storage.schema, changes, e).related, entities.office);
    }
}

TEST_CASE_FIXTURE(fresh_employment_fixture, "change_coalescer::coalesce: many-to-one duplicate and competing links retain only the first company")
{
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.office);
    accumulator.emplace_link<employment, company, worker>(entities.office, entities.alice);
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.other);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK_EQ(construct_member<worker_member>(storage.schema, changes, entities.alice).related, entities.office);
    const auto workers = construct_member<company_member>(storage.schema, changes, entities.office);
    CHECK(std::ranges::equal(workers.related, std::array{entities.alice}));
}

TEST_CASE_FIXTURE(fresh_employment_fixture, "change_coalescer::coalesce: unlinking the winner does not revive a competing company")
{
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.office);
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.other);
    accumulator.emplace_unlink<employment, company, worker>(entities.office, entities.alice);

    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(fresh_employment_fixture, "change_coalescer::coalesce: many-to-one unlink suppresses only the matching pending pair")
{
    accumulator.emplace_unlink<employment, worker, company>(entities.alice, entities.office);
    accumulator.emplace_link<employment, company, worker>(entities.office, entities.alice);
    accumulator.emplace_link<employment, worker, company>(entities.bob, entities.office);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK_EQ(construct_member<worker_member>(storage.schema, changes, entities.bob).related, entities.office);
    const auto workers = construct_member<company_member>(storage.schema, changes, entities.office);
    CHECK(std::ranges::equal(workers.related, std::array{entities.bob}));
}

TEST_CASE_FIXTURE(staffed_fixture, "change_coalescer::coalesce: many-to-one unlink removes one worker once and preserves the collection")
{
    accumulator.emplace_unlink<employment, worker, company>(entities.alice, entities.office);
    accumulator.emplace_unlink<employment, company, worker>(entities.office, entities.alice);
    accumulator.emplace_link<employment, worker, company>(entities.bob, entities.office);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, entities.alice);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<worker_member>());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, entities.office);
    CHECK_EQ(update.rel_member, component_index_of<company_member>());
    CHECK(std::ranges::equal(update.removes, std::array{entities.alice}));
    CHECK(update.inserts.empty());
}

TEST_CASE_FIXTURE(staffed_fixture, "change_coalescer::coalesce: many-to-one unlink of the last worker detaches both memberships")
{
    accumulator.emplace_unlink<employment, company, worker>(entities.other, entities.carol);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    CHECK(std::ranges::is_permutation(changes.entities, std::array{entities.carol, entities.other}, {}, &coalesced_entity_change::entity));
    for (const auto& change : changes.entities)
    {
        CHECK_EQ(change.logical_detach_components, change.entity == entities.carol ? component_bitset_of<worker_member>() : component_bitset_of<company_member>());
    }
}

TEST_CASE_FIXTURE(staffed_fixture, "change_coalescer::coalesce: many-to-one reassignment updates the worker and both retained collections")
{
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.other);
    coalescer.consume(accumulator);
    accumulator.emplace_unlink<employment, worker, company>(entities.alice, entities.office);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& employer = changes.relation_one_end_changes.front();
    CHECK_EQ(employer.owner, entities.alice);
    CHECK_EQ(employer.rel_member, component_index_of<worker_member>());
    CHECK_EQ(employer.partner, entities.other);

    const auto& collections = changes.relation_many_end_changes;
    REQUIRE_EQ(collections.size(), 2);
    const auto from = std::ranges::find(collections, entities.office, &coalesced_relation_many_end_change::owner);
    const auto to = std::ranges::find(collections, entities.other, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(from, collections.end());
    REQUIRE_NE(to, collections.end());
    CHECK_EQ(from->rel_member, component_index_of<company_member>());
    CHECK_EQ(to->rel_member, component_index_of<company_member>());
    CHECK(std::ranges::equal(from->removes, std::array{entities.alice}));
    CHECK(from->inserts.empty());
    CHECK(std::ranges::equal(to->inserts, std::array{entities.alice}));
    CHECK(to->removes.empty());
}

TEST_CASE_FIXTURE(fresh_enrollment_fixture, "change_coalescer::coalesce: many-to-many links construct reciprocal collections without duplicate pairs")
{
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.art);
    coalescer.consume(accumulator);
    accumulator.emplace_link<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_link<enrollment, course, student>(entities.math, entities.bob);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 4);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    const auto alice = construct_member<student_member>(storage.schema, changes, entities.alice);
    const auto bob = construct_member<student_member>(storage.schema, changes, entities.bob);
    const auto math = construct_member<course_member>(storage.schema, changes, entities.math);
    const auto art = construct_member<course_member>(storage.schema, changes, entities.art);
    CHECK(std::ranges::is_permutation(alice.related, std::array{entities.math, entities.art}));
    CHECK(std::ranges::equal(bob.related, std::array{entities.math}));
    CHECK(std::ranges::is_permutation(math.related, std::array{entities.alice, entities.bob}));
    CHECK(std::ranges::equal(art.related, std::array{entities.alice}));
}

TEST_CASE_FIXTURE(fresh_enrollment_fixture, "change_coalescer::coalesce: many-to-many unlink suppresses only matching pending pairs in either order")
{
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.art);
    coalescer.consume(accumulator);
    accumulator.emplace_unlink<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_link<enrollment, course, student>(entities.art, entities.bob);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_many_end_changes.empty());
    const auto alice = construct_member<student_member>(storage.schema, changes, entities.alice);
    const auto art = construct_member<course_member>(storage.schema, changes, entities.art);
    CHECK(std::ranges::equal(alice.related, std::array{entities.art}));
    CHECK(std::ranges::equal(art.related, std::array{entities.alice}));
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many links insert only new pairs into existing collections")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, course, student>(entities.art, entities.bob);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 2);
    check_collection_update<student_member>(changes, entities.bob, {entities.art}, {});
    check_collection_update<course_member>(changes, entities.art, {entities.bob}, {});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink removes a shared pair once and retains both collections")
{
    accumulator.emplace_unlink<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_unlink<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 2);
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.math});
    check_collection_update<course_member>(changes, entities.math, {}, {entities.alice});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink detaches only the emptied collection")
{
    accumulator.emplace_unlink<enrollment, course, student>(entities.art, entities.alice);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, entities.art);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<course_member>());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.art});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink of an isolated pair detaches both memberships")
{
    accumulator.emplace_unlink<enrollment, student, course>(entities.carol, entities.music);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    CHECK(std::ranges::is_permutation(changes.entities, std::array{entities.carol, entities.music}, {}, &coalesced_entity_change::entity));
    for (const auto& change : changes.entities)
    {
        CHECK_EQ(change.logical_detach_components, change.entity == entities.carol ? component_bitset_of<student_member>() : component_bitset_of<course_member>());
    }
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many replacement of the last link keeps the collection in place")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.math);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 3);
    check_collection_update<student_member>(changes, entities.bob, {entities.art}, {entities.math});
    check_collection_update<course_member>(changes, entities.math, {}, {entities.bob});
    check_collection_update<course_member>(changes, entities.art, {entities.bob}, {});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many destruction and explicit changes share one collection update")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.music);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.math);
    accumulator.emplace_destroy(entities.bob);
    accumulator.emplace_unlink<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.carol, entities.math);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.bob);
    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 3);
    check_collection_update<course_member>(changes, entities.math, {entities.carol}, {entities.alice, entities.bob});
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.math});
    check_collection_update<student_member>(changes, entities.carol, {entities.math}, {});
}

}} // namespace ant::detail
