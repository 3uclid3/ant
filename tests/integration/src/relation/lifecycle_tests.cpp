#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <span>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

using scene = testing::scene<R"(
    component 1
    relation parenthood one:parent many:child
    entity owner 0
    entity first 0
    entity second
    entity other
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
    change_accumulator changes{db.schema()};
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

}} // namespace ant
