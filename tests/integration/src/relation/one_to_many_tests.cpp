#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <span>
#include <vector>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

using scene = testing::scene<R"(
    relation parenthood one:parent many:child
    entity owner
    entity first
    entity second
    entity other
)">;
using parenthood = scene::relation<"parenthood">;
using parent = parenthood::first_role;
using child = parenthood::second_role;
using parents = query_of<join<parenthood, child>>;
using children = query_of<join<parenthood, parent>>;

struct parenthood_fixture
{
    database db{scene::make_schema()};
    batch changes = db.make_batch();
    const scene::entities entities = scene::setup(testing::database_scene_backend{db});

    auto flush() -> void;
    auto add_child(entity p, entity c) -> void;
    auto remove_child(entity p, entity c) -> void;
    auto check_family(entity p, std::initializer_list<entity> expected) -> void;
    auto check_parentless(entity c) -> void;
};

auto parenthood_fixture::flush() -> void
{
    db.flush(std::span{&changes, 1});
}

auto parenthood_fixture::add_child(entity p, entity c) -> void
{
    db.execute(
        [&](changeset_of<link<parenthood>> cs) {
            cs.link<parenthood, parent, child>(p, c);
        },
        changes);
}

auto parenthood_fixture::remove_child(entity p, entity c) -> void
{
    db.execute(
        [&](changeset_of<unlink<parenthood>> cs) {
            cs.unlink<parenthood, parent, child>(p, c);
        },
        changes);
}

auto parenthood_fixture::check_family(entity p, std::initializer_list<entity> expected) -> void
{
    REQUIRE(db.inspect().contains(p));
    db.execute([&](parents families, children members) {
        auto family = families.row(p);
        if (expected.size() == 0)
        {
            CHECK_FALSE(family.has_value());
            return;
        }

        REQUIRE(family.has_value());
        std::vector<entity> actual;
        for (auto row : family->join<parenthood, child>())
        {
            actual.push_back(row.entity());
        }
        CHECK(std::ranges::is_permutation(actual, expected));

        for (entity c : expected)
        {
            auto member = members.row(c);
            REQUIRE(member.has_value());
            CHECK_EQ((member->join<parenthood, parent>().entity()), p);
        }
    });
}

auto parenthood_fixture::check_parentless(entity c) -> void
{
    REQUIRE(db.inspect().contains(c));
    db.execute([&](children members) {
        CHECK_FALSE(members.row(c).has_value());
    });
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: linking siblings becomes visible in both directions at flush")
{
    add_child(entities.owner, entities.first);
    add_child(entities.owner, entities.second);
    check_family(entities.owner, {});
    check_parentless(entities.first);
    check_parentless(entities.second);

    flush();
    check_family(entities.owner, {entities.first, entities.second});
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: adding a sibling preserves the existing child")
{
    add_child(entities.owner, entities.first);
    flush();

    add_child(entities.owner, entities.second);
    check_family(entities.owner, {entities.first});
    check_parentless(entities.second);
    flush();
    check_family(entities.owner, {entities.first, entities.second});
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: unlinking one child preserves its sibling")
{
    add_child(entities.owner, entities.first);
    add_child(entities.owner, entities.second);
    flush();

    remove_child(entities.owner, entities.first);
    check_family(entities.owner, {entities.first, entities.second});
    flush();
    check_family(entities.owner, {entities.second});
    check_parentless(entities.first);
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: unlinking the last child leaves both entities alive")
{
    add_child(entities.owner, entities.first);
    flush();
    check_family(entities.owner, {entities.first});

    remove_child(entities.owner, entities.first);
    flush();
    check_family(entities.owner, {});
    check_parentless(entities.first);
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: reparenting updates both families in the same flush")
{
    add_child(entities.owner, entities.first);
    add_child(entities.owner, entities.second);
    flush();

    remove_child(entities.owner, entities.first);
    add_child(entities.other, entities.first);
    check_family(entities.owner, {entities.first, entities.second});
    check_family(entities.other, {});
    flush();
    check_family(entities.owner, {entities.second});
    check_family(entities.other, {entities.first});
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: destroying a child preserves its sibling")
{
    add_child(entities.owner, entities.first);
    add_child(entities.owner, entities.second);
    flush();
    check_family(entities.owner, {entities.first, entities.second});

    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.first); }, changes);
    flush();
    CHECK_FALSE(db.inspect().contains(entities.first));
    check_family(entities.owner, {entities.second});
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: destroying a parent releases all surviving children")
{
    add_child(entities.owner, entities.first);
    add_child(entities.owner, entities.second);
    flush();
    check_family(entities.owner, {entities.first, entities.second});

    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.owner); }, changes);
    flush();
    CHECK_FALSE(db.inspect().contains(entities.owner));
    check_parentless(entities.first);
    check_parentless(entities.second);
}

TEST_CASE_FIXTURE(parenthood_fixture, "one-to-many: destroying the middle of a chain releases both surviving endpoints")
{
    add_child(entities.owner, entities.first);
    add_child(entities.first, entities.second);
    flush();
    check_family(entities.owner, {entities.first});
    check_family(entities.first, {entities.second});

    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.first); }, changes);
    flush();
    CHECK_FALSE(db.inspect().contains(entities.first));
    check_family(entities.owner, {});
    check_parentless(entities.second);
}

TEST_CASE_FIXTURE(parenthood_fixture, "binding::invoke: cached nested joins follow link changes between invocations")
{
    using families = query_of<join<parenthood, child, join<parenthood, child>>>;
    std::size_t root_count = 0;
    std::vector<entity> leaves;
    auto collect = db.bind([&](families roots) {
        root_count = 0;
        leaves.clear();
        for (auto root : roots)
        {
            ++root_count;
            CHECK_EQ(root.entity(), entities.owner);
            for (auto branch : root.join<parenthood, child>())
            {
                CHECK_EQ(branch.entity(), entities.other);
                for (auto leaf : branch.join<parenthood, child>())
                {
                    leaves.push_back(leaf.entity());
                }
            }
        }
    });
    collect.invoke(changes);
    CHECK_EQ(root_count, 0u);
    CHECK(leaves.empty());

    add_child(entities.owner, entities.other);
    add_child(entities.other, entities.first);
    flush();
    collect.invoke(changes);
    CHECK_EQ(root_count, 1u);
    CHECK_EQ(leaves, std::vector{entities.first});

    add_child(entities.other, entities.second);
    flush();
    collect.invoke(changes);
    CHECK_EQ(root_count, 1u);
    CHECK(std::ranges::is_permutation(leaves, std::array{entities.first, entities.second}));

    remove_child(entities.other, entities.first);
    remove_child(entities.other, entities.second);
    flush();
    collect.invoke(changes);
    CHECK_EQ(root_count, 0u);
    CHECK(leaves.empty());
}

}} // namespace ant
