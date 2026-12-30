#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <span>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>
#include <ant/detail/store/entity_traits.hpp>

namespace ant { namespace {

using scene = testing::scene<R"(
    component 1
    relation parenthood one:parent many:child
    entity owner 0
    entity first 0
    entity second
    entity other
    entity newcomer 0=1
    link parenthood owner first
)">;
using original = testing::component<0>;
using added = testing::component<1>;
using parenthood = scene::relation<"parenthood">;
using parent = parenthood::first_role;
using child = parenthood::second_role;
using parents = query_of<join<parenthood, child>>;
using children = query_of<join<parenthood, parent>>;

struct lifecycle_fixture
{
    database db{scene::make_schema()};
    batch changes = db.make_batch();
    const scene::entities entities = scene::setup(testing::database_scene_backend{db});

    auto flush() -> void;
};

auto lifecycle_fixture::flush() -> void
{
    db.flush(std::span{&changes, 1});
}

auto check_link(parents& families, children& members, entity p, entity c) -> void;

auto check_link(parents& families, children& members, entity p, entity c) -> void
{
    auto family = families.row(p);
    auto member = members.row(c);
    CHECK((family && family->join<parenthood, child>().row(c).has_value()));
    CHECK((member && member->join<parenthood, parent>().entity() == p));
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: a surviving child's detach callback still sees its destroyed parent")
{
    std::vector<entity> detached;
    db.on_detach<original>([&](entity e, const original&, parents families, children members) {
        detached.push_back(e);
        if (e == entities.first)
        {
            check_link(families, members, entities.owner, entities.first);
        }
    });

    db.execute([&](changeset_of<destroy, detach<original>> cs) {
        cs.destroy(entities.owner);
        cs.detach<original>(entities.first);
    },
               changes);
    flush();

    CHECK(std::ranges::is_permutation(detached, std::array{entities.owner, entities.first}));
    CHECK_FALSE(db.inspect().contains(entities.owner));
    CHECK(db.inspect().contains(entities.first));
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: both destruction callbacks see the original link")
{
    std::vector<entity> detached;
    db.on_detach<original>([&](entity e, const original&, parents families, children members) {
        detached.push_back(e);
        check_link(families, members, entities.owner, entities.first);
    });

    db.execute([&](changeset_of<destroy> cs) {
        cs.destroy(entities.owner);
        cs.destroy(entities.first);
    },
               changes);
    flush();

    CHECK(std::ranges::is_permutation(detached, std::array{entities.owner, entities.first}));
    CHECK_FALSE(db.inspect().contains(entities.owner));
    CHECK_FALSE(db.inspect().contains(entities.first));
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: parent query rejects a stale handle after entity index reuse")
{
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.owner); }, changes);
    flush();

    entity replacement{};
    db.execute(
        [&](changeset_of<create, link<parenthood>> cs) {
            replacement = cs.create();
            cs.link<parenthood, parent, child>(replacement, entities.second);
        },
        changes);
    flush();

    REQUIRE_EQ(detail::entity_traits::to_index(replacement), detail::entity_traits::to_index(entities.owner));
    REQUIRE_NE(replacement, entities.owner);
    REQUIRE_FALSE(db.inspect().contains(entities.owner));
    db.execute([&](parents families) {
        auto family = families.row(replacement);
        REQUIRE(family.has_value());
        REQUIRE_EQ(family->entity(), replacement);
        REQUIRE((family->join<parenthood, child>().row(entities.second).has_value()));

        CHECK_FALSE(families.row(entities.owner).has_value());
    });
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: linking a child preserves its component replacement without callbacks")
{
    int attaches = 0;
    int detaches = 0;
    db.on_attach<original>([&](entity, original&) { ++attaches; });
    db.on_detach<original>([&](entity, const original&) { ++detaches; });

    db.execute(
        [&](changeset_of<attach<original>, link<parenthood>> cs) {
            cs.attach<original>(entities.newcomer, 2);
            cs.link<parenthood, parent, child>(entities.owner, entities.newcomer);
        },
        changes);
    flush();

    db.execute([&](parents families, children members) {
        check_link(families, members, entities.owner, entities.newcomer);
    });
    CHECK_EQ(attaches, 0);
    CHECK_EQ(detaches, 0);
    const auto* component = db.inspect().get<original>(entities.newcomer);
    REQUIRE_NE(component, nullptr);
    CHECK_EQ(component->value, 2);
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: detaching an absent component preserves the parent's collection update")
{
    int detaches = 0;
    db.on_detach<added>([&](entity, const added&) { ++detaches; });

    db.execute(
        [&](changeset_of<detach<added>, link<parenthood>> cs) {
            cs.detach<added>(entities.owner);
            cs.link<parenthood, parent, child>(entities.owner, entities.second);
        },
        changes);
    flush();

    CHECK_EQ(detaches, 0);
    CHECK_FALSE(db.inspect().has<added>(entities.owner));
    db.execute([&](parents families, children members) {
        check_link(families, members, entities.owner, entities.first);
        check_link(families, members, entities.owner, entities.second);
    });
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: detaching an absent component preserves removal from a retained collection")
{
    db.execute(
        [&](changeset_of<link<parenthood>> cs) {
            cs.link<parenthood, parent, child>(entities.owner, entities.second);
        },
        changes);
    flush();

    db.on_detach<added>([](entity, const added&) { FAIL("unexpected detach"); });
    db.execute(
        [&](changeset_of<detach<added>, unlink<parenthood>> cs) {
            cs.detach<added>(entities.owner);
            cs.unlink<parenthood, parent, child>(entities.owner, entities.first);
        },
        changes);
    flush();

    db.execute([&](parents families, children members) {
        check_link(families, members, entities.owner, entities.second);
        auto family = families.row(entities.owner);
        REQUIRE(family.has_value());
        CHECK_EQ(std::ranges::distance(family->join<parenthood, child>()), 1);
        CHECK_FALSE(members.row(entities.first).has_value());
    });
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: attach sees the new child in the parent's retained collection")
{
    int calls = 0;
    db.on_attach<added>([&](entity e, added&, parents families, children members) {
        ++calls;
        CHECK_EQ(e, entities.second);
        check_link(families, members, entities.owner, entities.first);
        check_link(families, members, entities.owner, entities.second);
    });

    db.execute([&](changeset_of<link<parenthood>, attach<added>> cs) {
        cs.link<parenthood, parent, child>(entities.owner, entities.second);
        cs.attach<added>(entities.second);
    },
               changes);
    flush();

    CHECK_EQ(calls, 1);
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: reparenting exposes the old parent at detach and the new parent at attach")
{
    int detaches = 0;
    int attaches = 0;
    db.on_detach<original>([&](entity e, const original&, parents families, children members) {
        ++detaches;
        CHECK_EQ(e, entities.first);
        check_link(families, members, entities.owner, entities.first);
        CHECK_FALSE(families.row(entities.other).has_value());
    });
    db.on_attach<added>([&](entity e, added&, parents families, children members) {
        ++attaches;
        CHECK_EQ(e, entities.first);
        check_link(families, members, entities.other, entities.first);
        CHECK_FALSE(families.row(entities.owner).has_value());
    });

    db.execute([&](changeset_of<unlink<parenthood>, link<parenthood>, detach<original>, attach<added>> cs) {
        cs.unlink<parenthood, parent, child>(entities.owner, entities.first);
        cs.link<parenthood, parent, child>(entities.other, entities.first);
        cs.detach<original>(entities.first);
        cs.attach<added>(entities.first);
    },
               changes);
    flush();

    CHECK_EQ(detaches, 1);
    CHECK_EQ(attaches, 1);
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: callback links become visible in the next round of the same flush")
{
    int calls = 0;
    db.on_attach<added>([&](entity e, added&, changeset_of<link<parenthood>> cs) {
        cs.link<parenthood, parent, child>(entities.owner, e);
    });
    db.on_attach<added>([&](entity e, added&, parents families, children members) {
        ++calls;
        CHECK_FALSE(members.row(e).has_value());
        check_link(families, members, entities.owner, entities.first);
    });

    db.execute([&](changeset_of<attach<added>> cs) { cs.attach<added>(entities.second); }, changes);
    flush();
    CHECK_EQ(calls, 1);
    db.execute([&](parents families, children members) {
        check_link(families, members, entities.owner, entities.first);
        check_link(families, members, entities.owner, entities.second);
    });
}

TEST_CASE_FIXTURE(lifecycle_fixture, "relationship lifecycle: a collection survives repeated migrations and releases its children on destruction")
{
    db.execute(
        [&](changeset_of<link<parenthood>> cs) {
            cs.link<parenthood, parent, child>(entities.owner, entities.second);
        },
        changes);
    flush();
    for (int i = 0; i < 8; ++i)
    {
        if (i % 2 == 0)
        {
            db.execute([&](changeset_of<attach<added>> cs) { cs.attach<added>(entities.owner); }, changes);
        }
        else
        {
            db.execute([&](changeset_of<detach<added>> cs) { cs.detach<added>(entities.owner); }, changes);
        }
        flush();
        CHECK_EQ(db.inspect().has<added>(entities.owner), i % 2 == 0);
        db.execute([&](parents families, children members) {
            check_link(families, members, entities.owner, entities.first);
            check_link(families, members, entities.owner, entities.second);
        });
    }
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.owner); }, changes);
    flush();
    db.execute([&](children members) {
        CHECK_FALSE(members.row(entities.first).has_value());
        CHECK_FALSE(members.row(entities.second).has_value());
    });
}

}} // namespace ant
