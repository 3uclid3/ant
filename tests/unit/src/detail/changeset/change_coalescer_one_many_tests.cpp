#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <span>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "coalescer_fixture.hpp"
#include "testing/expect_assert.hpp"

namespace ant::detail { namespace {

constexpr testing::scene_text employment_schema{"relation employment many:worker one:company\n"};
using employment = testing::scene<employment_schema>::relation<"employment">;
using worker = employment::first_role;
using company = employment::second_role;
using worker_member = relation_member<employment, worker>;
using company_member = relation_member<employment, company>;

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
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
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
    CHECK_EQ(update.relation_member, component_indexer::get<parent_member>());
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
    CHECK_EQ(update.relation_member, component_indexer::get<parent_member>());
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
    CHECK_EQ(update.relation_member, component_indexer::get<child_member>());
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
    CHECK_EQ(update.relation_member, component_indexer::get<company_member>());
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
    CHECK_EQ(employer.relation_member, component_indexer::get<worker_member>());
    CHECK_EQ(employer.partner, entities.other);

    const auto& collections = changes.relation_many_end_changes;
    REQUIRE_EQ(collections.size(), 2);
    const auto from = std::ranges::find(collections, entities.office, &coalesced_relation_many_end_change::owner);
    const auto to = std::ranges::find(collections, entities.other, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(from, collections.end());
    REQUIRE_NE(to, collections.end());
    CHECK_EQ(from->relation_member, component_indexer::get<company_member>());
    CHECK_EQ(to->relation_member, component_indexer::get<company_member>());
    CHECK(std::ranges::equal(from->removes, std::array{entities.alice}));
    CHECK(from->inserts.empty());
    CHECK(std::ranges::equal(to->inserts, std::array{entities.alice}));
    CHECK(to->removes.empty());
}

#if ANT_ASSERT_ENABLED
TEST_CASE_FIXTURE(staffed_fixture, "change_coalescer::coalesce: changing an existing employer requires unlinking")
{
    accumulator.emplace_link<employment, worker, company>(entities.alice, entities.other);
    testing::expect_assert([&] { coalesce(); }, "Child already linked to a different parent");
}
#endif

}} // namespace ant::detail
